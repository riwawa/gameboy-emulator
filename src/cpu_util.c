#include "cpu_internal.h"
#include "emu.h"
void stack_push16(cpu_context *cpu, uint16_t value) {
    uint8_t high = (uint8_t)(value >> 8);
    uint8_t low  = (uint8_t)(value & 0xFF);

    cpu->regs.sp--;
    bus_write(cpu->bus, cpu->regs.sp, high);
    emu_cycles(1);

    cpu->regs.sp--;
    bus_write(cpu->bus, cpu->regs.sp, low);
    emu_cycles(1);
}
uint16_t stack_pop16(cpu_context *cpu) {
    uint8_t low = bus_read(cpu->bus, cpu->regs.sp++);
    emu_cycles(1);

    uint8_t high = bus_read(cpu->bus, cpu->regs.sp++);
    emu_cycles(1);

    return ((uint16_t)high << 8) | low;
}