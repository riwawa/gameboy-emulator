#ifndef CPU_INTERNAL_H
#define CPU_INTERNAL_H

#include "cpu.h"

bool cpu_fetch_instruction(cpu_context *cpu);
bool cpu_fetch_data(cpu_context *cpu);

static inline uint16_t cpu_read_reg(const cpu_context *cpu, reg_type reg) {
    static const uint8_t pair_hi[4] = {0, 2, 4, 6}; // AF BC DE HL
    const uint8_t *r = (const uint8_t *)&cpu->regs;
    if (reg >= RT_A && reg <= RT_L) return r[reg - RT_A];
    if (reg >= RT_AF && reg <= RT_HL) {
        const uint8_t *p = r + pair_hi[reg - RT_AF];
        return (uint16_t)((p[0] << 8) | p[1]);
    }
    if (reg == RT_SP) return cpu->regs.sp;
    if (reg == RT_PC) return cpu->regs.pc;
    return 0;
}

static inline void cpu_write_reg(cpu_context *cpu, reg_type reg, uint16_t value) {
    switch (reg) {
        case RT_A:  cpu->regs.a = (uint8_t)value; return;
        case RT_F:  cpu->regs.f = (uint8_t)(value & 0xF0); return;
        case RT_B:  cpu->regs.b = (uint8_t)value; return;
        case RT_C:  cpu->regs.c = (uint8_t)value; return;
        case RT_D:  cpu->regs.d = (uint8_t)value; return;
        case RT_E:  cpu->regs.e = (uint8_t)value; return;
        case RT_H:  cpu->regs.h = (uint8_t)value; return;
        case RT_L:  cpu->regs.l = (uint8_t)value; return;
        case RT_AF:
            cpu->regs.a = (uint8_t)(value >> 8);
            cpu->regs.f = (uint8_t)(value & 0xF0);
            return;
        case RT_BC:
            cpu->regs.b = (uint8_t)(value >> 8);
            cpu->regs.c = (uint8_t)value;
            return;
        case RT_DE:
            cpu->regs.d = (uint8_t)(value >> 8);
            cpu->regs.e = (uint8_t)value;
            return;
        case RT_HL:
            cpu->regs.h = (uint8_t)(value >> 8);
            cpu->regs.l = (uint8_t)value;
            return;
        case RT_SP: cpu->regs.sp = value; return;
        case RT_PC: cpu->regs.pc = value; return;
        default:    return;
    }
}

bool cpu_execute(cpu_context *cpu);
void stack_push16(cpu_context *cpu, uint16_t value);
uint16_t stack_pop16(cpu_context *cpu);

#endif
