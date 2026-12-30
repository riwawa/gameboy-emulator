#include <stdbool.h>
#include <stdint.h>
#include "emu.h"
#include "cartridge.h"
#include "bus.h"
#include "cpu.h"
#include "ppu.h"
#include "joypad.h"
#include "timer.h"
#include "apu.h"
#include "gbprof.h"
#include "hal.h"
#include "gblog.h"
#ifdef GB_PROFILE
uint32_t gb_prof[16];  // 0 timer_run 3 ppu_advance 4 apu catch_up 5 render_line 6 cpu_step 7 emit_sample 8 bus_read 9 bus_write 10 fetch_instr 11 fetch_data 12 execute 13 service_irq 14 sonda vazia
uint32_t gb_cnt[16];
uint32_t gb_child;
uint32_t gb_over;     // custo TOTAL de 1 sonda (2 rsr + contas), medido num laco de sondas vazias
#endif

#define FRAME_CYCLES 17556   // ciclos-M por quadro (70224 pontos / 4)

static emu_context ctx = {0};
static Cartridge   cart;
static Bus         bus;

// Save de bateria: a RAM do cartucho (e o RTC) vivem em cart.save, buffer estatico de
// cartridge.c; cart.ram aponta para dentro dele, entao cada escrita em A000-BFFF ja o altera.
// Gravar e o hal_save_store (HAL); aqui so se decide QUANDO. Um jogo escreve a RAM varias
// vezes seguidas ao salvar: espera-se SAVE_DEBOUNCE quadros (~1 s) desde a 1a escrita, para
// gravar uma vez so, e o emu_shutdown grava o que sobrar.
#define SAVE_DEBOUNCE 60
static uint32_t save_wait;

static void save_store(void) {
    size_t n = cartridge_save_export(&cart, hal_time_unix());   // empacota o RTC no fim do buffer
    if (n && !hal_save_store(cart.save, n)) {
        GB_LOG("emu: hal_save_store falhou (%zu bytes): tentara de novo\n", n);
        cart.save_dirty = true;                                 // nao perde o aviso de "sujo"
    }
}

const emu_context *emu_get_context(void) {
    return &ctx;
}

// A CPU so diz quanto tempo passou. Timer, RTC, APU e PPU guardam o instante ate onde ja
// rodaram (last) e so se poem em dia (xxx_sync) quando alguem os observa ou muda: um acesso
// a registrador deles, a leitura de IF, o fim da instrucao (PPU) e o fim do quadro.
void emu_cycles(uint32_t cpu_cycles) { ctx.cycles += cpu_cycles; }

uint32_t emu_clock(void) { return (uint32_t)ctx.cycles; }

bool emu_init(const uint8_t *rom, size_t size) {
    ctx = (emu_context){0};                // o relogio volta a 0 ANTES dos componentes guardarem last
    if (!cartridge_init(&cart, rom, size)) return false;

    bus = (Bus){0};
    bus_init(&bus, &cart);
    ppu_init(&bus);
    cpu_init(&bus);
    joypad_init(&bus);
    timer_init(&bus);
    apu_init();

    if (cart.save_size) {                  // cartucho com bateria: le o save da plataforma
        size_t got = hal_save_load(cart.save, cart.save_size);
        cartridge_save_import(&cart, got, hal_time_unix());     // valida o tamanho e poe o RTC em dia
    }
    save_wait = 0;
    ctx.running = true;
    return true;
}

bool emu_run_frame(void) {
    uint32_t start = ppu_frames();
    uint32_t start_cycles = (uint32_t)ctx.cycles;

    while (ppu_frames() == start && (uint32_t)ctx.cycles - start_cycles < 2 * FRAME_CYCLES) {
        bool ok;
        PROF(6, ok = cpu_step());
        if (__builtin_expect(!ok, 0)) {
            ctx.running = false;
            return false;
        }
        ppu_sync_irq();                  // fim da instrucao: o quadro pode ter acabado
        ctx.ticks++;
    }
#ifdef GB_PROFILE
    { uint32_t t0 = gb_now(); for (int k = 0; k < 2000; k++) PROF(14, (void)0); gb_over = (gb_now() - t0) / 2000; gb_prof[14] = 0; gb_cnt[14] = 0; gb_child = 0; }   // calibracao
#endif
    timer_sync();
    cartridge_sync(&cart);
    apu_flush();
    if (cart.save_dirty && ++save_wait >= SAVE_DEBOUNCE) { save_wait = 0; save_store(); }
    return true;
}

void emu_shutdown(void) {
    ctx.running = false;
    if (cart.save_size && (cart.save_dirty || cart.has_rtc)) save_store();   // RTC: grava o instante da saida
    cartridge_free(&cart);
}

const char *emu_title(void) {
    return cart.header.title;
}
