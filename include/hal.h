#ifndef HAL_H
#define HAL_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#define HAL_AUDIO_RATE 44100


void hal_draw_line(uint8_t y, const uint8_t *shades160); 
void hal_debug_putc(char c); 

void hal_audio_push(const int16_t *stereo, unsigned frames);

size_t   hal_save_load(uint8_t *buf, size_t cap);   
bool     hal_save_store(const uint8_t *buf, size_t len);
uint64_t hal_time_unix(void); 

#endif
