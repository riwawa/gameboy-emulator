// Harness de regressao sem janela nem som. Compila o core de src/ com uma HAL falsa.
//
//   uso: harness ROM.gb QUADROS [-k roteiro.txt] [-a audio.raw] [-p quadro.pgm]
//
// Imprime uma linha por quesito. Duas execucoes do mesmo ROM em duas versoes do core
// devem imprimir EXATAMENTE as mesmas linhas, salvo as que mudam de proposito.
//
//   fb_frames  hash de cada quadro completo (160x144) no fim do quadro
//   fb_lines   hash de cada chamada hal_draw_line (y + 160 bytes), na ordem
//   audio      hash dos amostras de hal_audio_push
//   serial     texto enviado pela porta serial (Blargg escreve o resultado aqui)
//   regs       registradores da CPU no fim (Mooneye: B C D E H L = 3 5 8 13 21 34 = passou)
//
// Este arquivo inclui src/cpu.c para ler o contexto estatico da CPU. Por isso o Makefile
// de teste NAO compila src/cpu.c a parte.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hal.h"
#include "emu.h"
#include "ppu.h"
#include "apu.h"
#include "joypad.h"
#include "../../src/cpu.c"

static uint64_t h_lines = 1469598103934665603ull;
static uint64_t h_audio = 1469598103934665603ull;
static uint64_t h_frames = 1469598103934665603ull;
static uint8_t  fb[144 * 160];
static char     serial[4096];
static size_t   serial_n;
static FILE    *audio_out;
static uint64_t audio_samples;
static uint64_t line_calls;

static void fnv(uint64_t *h, const void *p, size_t n) {
    const uint8_t *b = p;
    for (size_t i = 0; i < n; i++) { *h ^= b[i]; *h *= 1099511628211ull; }
}

void hal_draw_line(uint8_t y, const uint8_t *s) {
    fnv(&h_lines, &y, 1);
    fnv(&h_lines, s, 160);
    line_calls++;
    if (y < 144) memcpy(&fb[y * 160], s, 160);
}
void hal_debug_putc(char c) { if (serial_n < sizeof serial - 1) serial[serial_n++] = c; }
void hal_audio_push(const int16_t *st, unsigned frames) {
    fnv(&h_audio, st, frames * 4);
    audio_samples += frames;
    if (audio_out) fwrite(st, 4, frames, audio_out);
}
size_t hal_save_load(uint8_t *b, size_t c) { (void)b; (void)c; return 0; }
bool hal_save_store(const uint8_t *b, size_t n) { (void)b; (void)n; return true; }
uint64_t hal_time_unix(void) { return 0; }

static uint8_t *slurp(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *p = malloc((size_t)len);
    if (!p || fread(p, 1, (size_t)len, f) != (size_t)len) { fclose(f); free(p); return NULL; }
    fclose(f);
    *n = (size_t)len;
    return p;
}

typedef struct { int frame; int btn; int down; } Key;
static Key keys[256];
static int nkeys;

static void load_keys(const char *path) {      // linhas: "quadro botao 1|0"  (botao 0..7 = A B SEL START R L U D)
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "harness: %s: nao abriu\n", path); exit(2); }
    while (nkeys < 256 && fscanf(f, "%d %d %d", &keys[nkeys].frame, &keys[nkeys].btn, &keys[nkeys].down) == 3) nkeys++;
    fclose(f);
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "uso: %s ROM QUADROS [-k roteiro] [-a audio.raw] [-p quadro.pgm]\n", argv[0]); return 2; }
    const char *pgm = NULL;
    for (int i = 3; i + 1 < argc; i += 2) {
        if (!strcmp(argv[i], "-k")) load_keys(argv[i + 1]);
        else if (!strcmp(argv[i], "-a")) audio_out = fopen(argv[i + 1], "wb");
        else if (!strcmp(argv[i], "-p")) pgm = argv[i + 1];
    }
    size_t size;
    uint8_t *rom = slurp(argv[1], &size);
    if (!rom) { fprintf(stderr, "harness: %s: nao abriu\n", argv[1]); return 2; }
    if (!emu_init(rom, size)) { fprintf(stderr, "harness: emu_init falhou\n"); return 2; }

    int frames = atoi(argv[2]), k = 0;
    for (int q = 0; q < frames; q++) {
        while (k < nkeys && keys[k].frame <= q) { joypad_set((joypad_button)keys[k].btn, keys[k].down); k++; }
        if (!emu_run_frame()) { printf("cpu_parou quadro=%d\n", q); break; }
        fnv(&h_frames, fb, sizeof fb);
    }
    apu_flush();

    printf("frames     %d  ciclos %llu  instrucoes %llu\n", frames,
           (unsigned long long)emu_get_context()->cycles, (unsigned long long)emu_get_context()->ticks);
    printf("fb_frames  %016llx\n", (unsigned long long)h_frames);
    printf("fb_lines   %016llx  (%llu linhas)\n", (unsigned long long)h_lines, (unsigned long long)line_calls);
    uint64_t last = 1469598103934665603ull; fnv(&last, fb, sizeof fb);
    printf("fb_last    %016llx\n", (unsigned long long)last);
    printf("audio      %016llx  (%llu amostras)\n", (unsigned long long)h_audio, (unsigned long long)audio_samples);
    serial[serial_n] = 0;
    printf("serial     %s\n", serial_n ? serial : "(vazio)");
    cpu_registers *r = &ctx.regs;
    printf("regs       A=%02X F=%02X B=%02X C=%02X D=%02X E=%02X H=%02X L=%02X SP=%04X PC=%04X\n",
           r->a, r->f, r->b, r->c, r->d, r->e, r->h, r->l, r->sp, r->pc);
    if (pgm) {
        FILE *f = fopen(pgm, "wb");
        fprintf(f, "P5\n160 144\n3\n");
        for (int i = 0; i < 144 * 160; i++) fputc(3 - fb[i], f);
        fclose(f);
    }
    if (audio_out) fclose(audio_out);
    return 0;
}
