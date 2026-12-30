#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "hal_esp32.h"

#include "emu.h"

// A ROM entra no binario pelo EMBED_FILES e fica na flash, como const.
extern const uint8_t rom_start[] asm("_binary_rom_gb_start");
extern const uint8_t rom_end[]   asm("_binary_rom_gb_end");
#ifdef GB_PROFILE
extern uint32_t gb_prof[16];
extern uint32_t gb_cnt[16];
extern uint32_t gb_child;
extern uint32_t gb_over;
#endif
void app_main(void)
{
    hal_esp32_init();
    size_t size = (size_t)(rom_end - rom_start);
    if (!emu_init(rom_start, size)) {
        printf("emu_init falhou (ROM de %u bytes)\n", (unsigned)size);
        return;
    }
    printf("Jogo: %s (%u bytes)\n", emu_title(), (unsigned)size);

    int64_t soma = 0, maximo = 0, ini = esp_timer_get_time();
    int n = 0;

    for (;;) {
        int64_t t0 = esp_timer_get_time();
        if (!emu_run_frame()) {
            printf("CPU parou\n");
            break;
        }
        int64_t dt = esp_timer_get_time() - t0;

        soma += dt;
        if (dt > maximo) maximo = dt;
        if (++n == 60) {
            int64_t agora = esp_timer_get_time();
            printf("quadro: media %lld us, max %lld us (meta < 16700) | periodo %lld us\n",
                   (long long)(soma / n), (long long)maximo, (long long)((agora - ini) / n));
            soma = 0; maximo = 0; n = 0; ini = agora;
#ifdef GB_PROFILE
            printf("sonda: custo total %lu ticks por chamada\n", (unsigned long)gb_over);
            static const char *nome[16] = {"timer_run","","","ppu_adv","apu_catch","render","cpu_step","emit","bus_read","bus_write","fetch_i","fetch_d","execute","svc_irq","",""};
            uint32_t nprobe = 0;
            for (int k = 0; k < 14; k++) nprobe += gb_cnt[k] / 60;
            printf("sonda: %lu chamadas/quadro => overhead total %lu us/quadro\n", (unsigned long)nprobe, (unsigned long)((uint64_t)nprobe * gb_over / 240));
            for (int k = 0; k < 14; k++) {
                if (!gb_cnt[k]) continue;
                int64_t liq = (int64_t)(gb_prof[k] / 60) - (int64_t)(gb_cnt[k] / 60) * gb_over;
                printf("prof %-9s n/quadro %6lu  ticks/chamada %5ld  us/quadro %6ld (bruto %6lu)\n", nome[k], (unsigned long)(gb_cnt[k] / 60),
                       gb_cnt[k] ? (long)(liq * 60 / (int64_t)gb_cnt[k]) : 0L, (long)(liq / 240), (unsigned long)(gb_prof[k] / 60 / 240));
            }
            for (int k = 0; k < 16; k++) { gb_prof[k] = 0; gb_cnt[k] = 0; }
            gb_child = 0;
#endif
        }

        // Cede a CPU para a tarefa idle (senao o watchdog reinicia a placa).
        // O delay fica fora da medicao.
        vTaskDelay(1);
    }
    emu_shutdown();
}