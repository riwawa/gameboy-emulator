#include "cpu_internal.h"
#include "emu.h"
// Layout de cpu_registers: a f b c d e h l, bytes seguidos (sem preenchimento: so uint8_t),
// depois pc e sp. reg_type comeca em RT_NONE = 0, entao RT_A..RT_L = 1..8 e o campo e reg-1.
// Os pares de 16 bits sao o byte alto seguido do baixo: BC = (b,c), DE = (d,e), HL = (h,l)
// e AF = (a,f). Cada par e um offset na mesma area, em vez de um case por registrador.
static const uint8_t pair_hi[4] = {0, 2, 4, 6};                        // AF BC DE HL

uint16_t cpu_read_reg(const cpu_context *cpu, reg_type reg) {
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

void cpu_write_reg(cpu_context *cpu, reg_type reg, uint16_t value) {
    switch (reg) {
        case RT_A:
            cpu->regs.a = (uint8_t)value;
            return;

        case RT_F:
            cpu->regs.f = (uint8_t)(value & 0xF0);
            return;

        case RT_B:
            cpu->regs.b = (uint8_t)value;
            return;

        case RT_C:
            cpu->regs.c = (uint8_t)value;
            return;

        case RT_D:
            cpu->regs.d = (uint8_t)value;
            return;

        case RT_E:
            cpu->regs.e = (uint8_t)value;
            return;

        case RT_H:
            cpu->regs.h = (uint8_t)value;
            return;

        case RT_L:
            cpu->regs.l = (uint8_t)value;
            return;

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

        case RT_SP:
            cpu->regs.sp = value;
            return;

        case RT_PC:
            cpu->regs.pc = value;
            return;

        default:
            return;
    }
}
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