#include <stdio.h>
#include "hal.h"
#include "hal_esp32.h"

void hal_draw_line(uint8_t y, const uint8_t *shades160) { (void)y; (void)shades160; }
void hal_debug_putc(char c) { putchar(c); }
void hal_audio_push(const int16_t *stereo, unsigned frames) { (void)stereo; (void)frames; }
size_t hal_save_load(uint8_t *buf, size_t cap) { (void)buf; (void)cap; return 0; }
bool hal_save_store(const uint8_t *buf, size_t len) { (void)buf; (void)len; return false; }
uint64_t hal_time_unix(void) { return 0; }
void hal_esp32_init(void) { /* depois: SPI do display, I2S, GPIOs dos botoes */ }