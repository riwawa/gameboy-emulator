#include "cpu_internal.h"

#include "gblog.h"
#include <string.h>
#include "emu.h"
#include "timer.h"
#include "ppu.h"
#include "gbprof.h"

static cpu_context ctx = {0};

void cpu_init(Bus *bus) {
    memset(&ctx, 0, sizeof(ctx));

    ctx.bus = bus;

    ctx.regs.pc = 0x0100;
    ctx.regs.sp = 0xFFFE;

    cpu_write_reg(&ctx, RT_AF, 0x01B0);
    cpu_write_reg(&ctx, RT_BC, 0x0013);
    cpu_write_reg(&ctx, RT_DE, 0x00D8);
    cpu_write_reg(&ctx, RT_HL, 0x014D);
    ctx.ime = false;
    ctx.ime_enable_delay = 0;
    ctx.halted = false;
    ctx.stopped = false;
    ctx.halt_bug = false;
    instructions_init();
}
static bool cpu_service_interrupt(void) {
    // IE (FFFF) e IF (FF0F) lidos direto da struct do barramento: sao dois registradores de 1
    // byte sem efeito colateral na leitura, e esta checagem roda ANTES DE CADA INSTRUCAO
    // (~7600x por quadro no Tetris, metade de todos os bus_read). O IF tem que estar em dia:
    // o timer (TIMA estourou) e a PPU (VBlank, STAT) o levantam, entao sincroniza os dois
    // como o bus_read(FF0F) faria. Os bits 5-7 do IF leem 1 no barramento, mas o "& 0x1F"
    // abaixo os descarta, entao o valor usado e o mesmo.
    timer_sync_irq();
    uint8_t ie = ctx.bus->ie;
    uint8_t if_reg = ctx.bus->if_reg;

    uint8_t pending = ie & if_reg & 0x1F;

    if (!pending) {
        return false;
    }

    ctx.halted = false;

    if (!ctx.ime) {
        return false;
    }

    static const uint16_t vectors[5] = {
        0x0040,  // VBlank
        0x0048,  // LCD STAT
        0x0050,  // Timer
        0x0058,  // Serial
        0x0060   // Joypad
    };

    for (int i = 0; i < 5; i++) {
        if (pending & (1u << i)) {
            ctx.ime = false;

            bus_write(
                ctx.bus,
                0xFF0F,
                (uint8_t)(if_reg & ~(1u << i))
            );

            emu_cycles(2);
            stack_push16(&ctx, ctx.regs.pc);
            ctx.regs.pc = vectors[i];
            emu_cycles(1);

            return true;
        }
    }

    return false;
}
bool cpu_step(void) {
    if (__builtin_expect(ctx.stopped, 0)) {
        return true;
    }

    bool irq;
    PROF(13, irq = cpu_service_interrupt());
    if (__builtin_expect(irq, 0)) {
        return true;
    }

    if (ctx.halted) {
        emu_cycles(1);
        return true;
    }

    uint16_t pc = ctx.regs.pc;

    bool fi;
    PROF(10, fi = cpu_fetch_instruction(&ctx));
    if (__builtin_expect(!fi, 0)) {
        GB_LOG(
                "Unknown opcode: %02X at %04X\n",
                ctx.current_opcode, pc);
        return false;
    }

    bool fd, ex;
    PROF(11, fd = cpu_fetch_data(&ctx));
    if (__builtin_expect(!fd, 0)) {
        return false;
    }

    PROF(12, ex = cpu_execute(&ctx));
    if (__builtin_expect(!ex, 0)) {
        return false;
    }

    // Atualiza o atraso de EI após executar a instrução.
    if (__builtin_expect(ctx.ime_enable_delay > 0, 0)) {
        ctx.ime_enable_delay--;

        if (ctx.ime_enable_delay == 0) {
            ctx.ime = true;
        }
    }

    return true;
}