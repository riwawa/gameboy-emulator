// Teste do caminho de save de bateria com o codigo REAL de platform/sdl/save.c.
//   savetest ROM.gb escrever   -> roda, escreve um padrao na RAM do cartucho, espera o
//                                 salvamento periodico (60 quadros), escreve mais e sai (emu_shutdown)
//   savetest ROM.gb ler        -> reabre e imprime a RAM carregada
// Acessa a RAM como o jogo: bus_write em 0000 (habilita RAM), 4000 (banco) e A000-BFFF.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "hal.h"
#include "emu.h"
#include "bus.h"
#include "../../platform/sdl/save_sdl.h"
#include "../../src/cpu.c"

void hal_draw_line(uint8_t y, const uint8_t *s) { (void)y; (void)s; }
void hal_debug_putc(char c) { (void)c; }
void hal_audio_push(const int16_t *st, unsigned n) { (void)st; (void)n; }

static long file_size(const char *p) { struct stat st; return stat(p, &st) ? -1 : (long)st.st_size; }

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    FILE *f = fopen(argv[1], "rb"); fseek(f, 0, SEEK_END); size_t n = (size_t)ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *rom = malloc(n); fread(rom, 1, n, f); fclose(f);
    char sav[4096]; snprintf(sav, sizeof sav, "%s", argv[1]); char *d = strrchr(sav, '.'); strcpy(d, ".sav");

    save_set_path(argv[1]);
    if (!emu_init(rom, n)) { puts("emu_init falhou"); return 1; }
    Bus *b = ctx.bus;
    printf("cartucho: tipo 0x%02X, titulo %s\n", b->cart->header.type, emu_title());

    bus_write(b, 0x0000, 0x0A);   // habilita a RAM (MBC1/3/5)
    bus_write(b, 0x4000, 0x00);   // banco de RAM 0
    if (!strcmp(argv[2], "escrever")) {
        for (int i = 0; i < 8; i++) bus_write(b, (uint16_t)(0xA000 + i), (uint8_t)(0xB0 + i));
        printf("escreveu 8 bytes; .sav existe agora? %s\n", file_size(sav) >= 0 ? "sim" : "nao");
        for (int q = 0; q < 59; q++) emu_run_frame();
        printf("apos 59 quadros: .sav = %ld bytes (esperado: ainda nao)\n", file_size(sav));
        emu_run_frame();
        printf("apos 60 quadros: .sav = %ld bytes (periodico)\n", file_size(sav));
        bus_write(b, 0xA008, 0x5A);                       // escrita nova depois do periodico
        emu_shutdown();
        printf("apos emu_shutdown: .sav = %ld bytes\n", file_size(sav));
    } else {
        printf("RAM lida de A000:");
        for (int i = 0; i < 9; i++) printf(" %02X", bus_read(b, (uint16_t)(0xA000 + i)));
        puts("");
        emu_shutdown();
    }
    return 0;
}
