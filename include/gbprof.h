#ifndef GBPROF_H
#define GBPROF_H
#ifdef GB_PROFILE
#include <stdint.h>
extern uint32_t gb_prof[16];   // ticks de ccount EXCLUSIVOS por sonda (sem o tempo das sondas filhas)
extern uint32_t gb_cnt[16];    // numero de execucoes da sonda
extern uint32_t gb_child;      // soma dos tempos das sondas filhas da sonda aberta
static inline uint32_t gb_now(void) {
    uint32_t c;
    __asm__ __volatile__("rsr %0, ccount" : "=a"(c));
    return c;
}
// Tempo exclusivo: ao fechar, tira do total da sonda o que as filhas gastaram. Sondas
// aninhadas (ex.: timer_run -> apu_div_tick -> catch_up) deixam de contar duas vezes.
#define PROF(i, call) do { uint32_t _a = gb_now(), _p = gb_child; gb_child = 0; call; \
    uint32_t _t = gb_now() - _a; gb_prof[i] += _t - gb_child; gb_child = _p + _t; gb_cnt[i]++; } while (0)
#else
#define PROF(i, call) call
#endif
#endif
