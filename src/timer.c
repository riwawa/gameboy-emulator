#include "timer.h"
#include "apu.h"
#include "emu.h"
#include "gbprof.h"

// Contador de sistema de 16 bits: sobe 4 por ciclo-M (1 por ciclo-T).
// DIV é só o byte alto dele. O TIMA sobe quando o bit escolhido pelo TAC
// CAI de 1 para 0 (e o timer está ligado).
static struct {
    Bus     *bus;
    uint16_t counter;
    uint8_t  tima, tma, tac;
    uint8_t  state;          // 0 = normal, 1 = ciclo A (TIMA=0, recarga pendente), 2 = ciclo B
    uint32_t last;           // instante (em ciclos-M, relogio de emu_clock) ate onde o timer ja foi executado
} t;

enum { ST_NORMAL = 0, ST_A = 1, ST_B = 2 };

// qual bit do contador cada frequência do TAC observa:
// 00 -> bit 9 (4096 Hz), 01 -> bit 3 (262144 Hz), 10 -> bit 5 (65536 Hz), 11 -> bit 7 (16384 Hz)
static const uint8_t tac_bit[4] = {9, 3, 5, 7};

// "Sinal" que o detector de borda de queda enxerga: (bit escolhido) AND (enable)
static bool signal_now(void) {
    return (t.tac & 0x04) && ((t.counter >> tac_bit[t.tac & 3]) & 1);
}

static void inc_tima(void) {
    if (++t.tima == 0) {        // estourou: fica 0 por um ciclo-M, depois recarrega
        t.state = ST_A;
    }
}

void timer_init(Bus *bus) {
    t.bus = bus;
    t.counter = 0xABCC;         // valor após a boot ROM do DMG (DIV = 0xAB)
    t.tima = t.tma = 0;
    t.tac = 0;
    t.state = ST_NORMAL;
    t.last = emu_clock();
}

// Um ciclo-M exato, o mesmo corpo do antigo timer_tick. t.last = ciclos ja completos, que e
// o instante que a APU precisa ter alcancado antes do evento do sequenciador.
static void step1(void) {
    // 1) resolve a recarga pendente do ciclo anterior
    if (t.state == ST_A) {
        t.tima = t.tma;
        t.bus->if_reg |= 0x04;  // interrupção do timer (bit 2)
        t.state = ST_B;
    } else if (t.state == ST_B) {
        t.state = ST_NORMAL;
    }
    // 2) avança o contador e procura a borda de queda
    bool before = signal_now();
    bool apu_before = (t.counter >> 12) & 1;
    t.counter += 4;
    if (before && !signal_now()) inc_tima();
    if (apu_before && !((t.counter >> 12) & 1)) apu_div_tick(t.last);   // 512 Hz: relógio do sequenciador da APU
    t.last++;
}

// Ciclos-M ate o contador de 16 bits cruzar o proximo multiplo de period (potencia de 2).
// O contador sobe 4 por ciclo e e sempre multiplo de 4, entao a divisao e exata. Cruzar um
// multiplo de 2^(b+1) e exatamente o bit b cair de 1 para 0 (o vai-um sai do bit b).
static uint32_t cycles_to_cross(uint32_t period) {
    return (period - (t.counter & (period - 1))) >> 2;
}

// TIMA: periodo do bit observado pelo TAC, em unidades do contador: 2^(bit+1).
static const uint16_t tac_period[4] = {1024, 16, 64, 256};

// Executa n ciclos-M. No estado normal nada acontece entre dois eventos (borda do bit do
// TAC, borda do bit 12 do DIV), entao soma-se 4*e ao contador de uma vez e trata-se so o
// evento do ultimo ciclo do trecho, na mesma ordem do step1: TIMA primeiro, depois a APU.
// Nos estados A/B (recarga do TIMA) usa-se o passo exato, no maximo 2 ciclos seguidos.
static void timer_run(uint32_t n) {
    while (n) {
        if (t.state != ST_NORMAL) { step1(); n--; continue; }

        uint32_t e_apu = cycles_to_cross(8192);
        uint32_t e_tim = (t.tac & 4) ? cycles_to_cross(tac_period[t.tac & 3]) : 0xFFFFFFFFu;
        uint32_t e = e_apu < e_tim ? e_apu : e_tim;

        if (n < e) {                       // nenhum evento neste trecho
            t.counter = (uint16_t)(t.counter + 4 * n);
            t.last += n;
            return;
        }
        t.counter = (uint16_t)(t.counter + 4 * e);
        if (e_tim == e) inc_tima();
        if (e_apu == e) apu_div_tick(t.last + e - 1);   // APU precisa estar em "ciclos completos antes deste"
        t.last += e;
        n -= e;
    }
}

void timer_sync(void) {
    uint32_t n = emu_clock() - t.last;
    if (n) PROF(0, timer_run(n));
}

uint8_t timer_read(uint16_t a) {
    timer_sync();
    switch (a) {
    case 0xFF04: return (uint8_t)(t.counter >> 8);
    case 0xFF05: return t.tima;
    case 0xFF06: return t.tma;
    default:     return t.tac | 0xF8;           // bits 3-7 leem 1
    }
}

void timer_write(uint16_t a, uint8_t v) {
    timer_sync();
    bool before = signal_now();
    switch (a) {
    case 0xFF04:                                // qualquer escrita zera o contador todo
        if ((t.counter >> 12) & 1) apu_div_tick(emu_clock());   // zerar derruba o bit 12: gera o evento da APU
        t.counter = 0;
        break;
    case 0xFF05:
        if (t.state == ST_B) break;             // ciclo B: escrita ignorada
        t.tima = v;
        if (t.state == ST_A) t.state = ST_NORMAL;   // ciclo A: cancela a recarga e o IF
        break;
    case 0xFF06:
        t.tma = v;
        if (t.state == ST_B) t.tima = v;        // ciclo B: TIMA copia o TMA novo
        break;
    default:
        t.tac = v & 7;
        break;
    }
    if (before && !signal_now()) inc_tima();    // escrever em DIV/TAC pode gerar um "tick" extra
}


// Observadores de IF (leitura/escrita de FF0F) so precisam do timer em dia se o TIMA pode ter
// estourado: so o estouro (e a recarga 1 ciclo depois) levanta o bit 2. Com o timer parado
// (TAC bit 2 = 0) nada levanta o IF; no estado normal, o estouro mais proximo esta a
// cycles_to_cross() ciclos. Antes disso nao ha o que sincronizar; o resto fica para depois.
void timer_sync_irq(void) {
    uint32_t n = emu_clock() - t.last;
    if (!n) return;
    if (t.state == ST_NORMAL) {
        if (!(t.tac & 4)) return;
        if (n < cycles_to_cross(tac_period[t.tac & 3])) return;
    }
    timer_sync();
}
