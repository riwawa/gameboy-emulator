#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "bus.h"

void    timer_init(Bus *bus);
void    timer_sync(void);                       // poe o timer em dia com emu_clock(): roda os ciclos-M pendentes de uma vez
void    timer_sync_irq(void);                   // como timer_sync, mas so se algo pode ter levantado o IF
uint8_t timer_read(uint16_t address);           // FF04..FF07 (sincroniza antes)
void    timer_write(uint16_t address, uint8_t value);
