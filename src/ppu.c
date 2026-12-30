#include <string.h>
#include "ppu.h"
#include "lcd.h"
#include "hal.h"
#include "gbprof.h"
#include "emu.h"

#define XRES          160
#define YRES          144
#define DOTS_PER_LINE 456
#define MODE2_DOTS    80
#define MODE3_DOTS    172  
#define LINES         154

static struct {
    Bus *bus;
    uint32_t line_dots;   
    uint32_t frames;
    bool stat_line;     
    uint32_t last;        // emu_clock() ate onde a PPU ja foi executada
} ppu;

static bool win_y_cond;     
static uint8_t win_line;  

static void request_interrupt(int bit) { ppu.bus->if_reg |= (1u << bit); }

static ppu_mode get_mode(void) { return (ppu_mode)(lcd_get()->stat & 3); }

void ppu_stat_changed(void) {
    lcd_context *l = lcd_get();
    l->stat = (l->stat & ~0x04) | (l->ly == l->lyc ? 0x04 : 0);   // flag LY==LYC

    bool line = false;
    if (l->stat & 0x40 && (l->stat & 0x04))   line = true;   // LY == LYC
    if (l->stat & 0x20 && get_mode() == MODE_OAM)    line = true;
    if (l->stat & 0x10 && get_mode() == MODE_VBLANK) line = true;
    if (l->stat & 0x08 && get_mode() == MODE_HBLANK) line = true;

    if (line && !ppu.stat_line) request_interrupt(1);
    ppu.stat_line = line;
}

static void set_mode(ppu_mode m) {
    lcd_context *l = lcd_get();
    l->stat = (l->stat & ~3) | m;
    ppu_stat_changed();
}

void ppu_init(Bus *bus) {
    ppu.bus = bus;
    ppu.line_dots = 0;
    ppu.frames = 0;
    ppu.stat_line = false;
    ppu.last = emu_clock();
    win_y_cond = false;
    win_line = 0;
    lcd_init();
    set_mode(MODE_OAM);
}

void ppu_lcd_off(void) {
    lcd_context *l = lcd_get();
    win_y_cond = false;
    win_line = 0;
    l->ly = 0;
    ppu.line_dots = 0;
    l->stat &= ~3;          // modo 0
    ppu.stat_line = false;
}

void ppu_lcd_on(void) {
    win_y_cond = false;
    win_line = 0;
    lcd_get()->ly = 0;
    ppu.line_dots = 0;
    set_mode(MODE_OAM);
}

uint32_t ppu_frames(void) { return ppu.frames; }

// Preenche dst[x0..x1) com o indice de cor (0..3) do mapa de tiles, buscando o tile UMA vez
// a cada 8 pixels (Peanut-GB, peanut_gb.h:1520-1555, faz o mesmo com t1/t2 deslocados).
// map_x de um pixel e (uint8_t)(x + off): off = SCX para o fundo, -WX+7 para a janela.
// Mapa 32x32 de ids (1 byte cada) em vram[map_base]; cada tile = 16 bytes, 2 por linha:
// byte baixo = bit 0 da cor, byte alto = bit 1; o pixel mais a esquerda e o bit 7.
static void bg_row(uint8_t *dst, uint16_t map_base, bool unsigned_ids,
                   uint8_t map_y, int off, int x0, int x1) {
    const uint8_t *vram = ppu.bus->vram;
    const uint8_t *map_row = vram + map_base + (map_y >> 3) * 32;
    uint8_t row = map_y & 7;
    int x = x0;
    while (x < x1) {
        uint8_t map_x = (uint8_t)(x + off);
        uint8_t id = map_row[map_x >> 3];
        uint16_t tile = unsigned_ids ? (uint16_t)id * 16 : (uint16_t)(0x1000 + (int8_t)id * 16);
        uint8_t lo = vram[tile + row * 2];
        uint8_t hi = vram[tile + row * 2 + 1];
        int first = map_x & 7;                         // 1o pixel deste tile que aparece
        int n = 8 - first;
        if (n > x1 - x) n = x1 - x;
        for (int k = 0; k < n; k++) {
            int bit = 7 - (first + k);
            dst[x + k] = (uint8_t)((((hi >> bit) & 1) << 1) | ((lo >> bit) & 1));
        }
        x += n;
    }
}

static void render_line(void) {
    lcd_context *l = lcd_get();
    Bus *b = ppu.bus;
    uint8_t y = l->ly;
    uint8_t out[XRES];                     // a linha pronta; quem guarda o quadro é a plataforma
    uint8_t bg_idx[XRES];                  // índice de cor (0..3) do fundo/janela

    if (y == l->wy) win_y_cond = true;

    if (l->lcdc & 0x01) {
        bool unsigned_ids = (l->lcdc & 0x10) != 0;
        uint16_t bg_map = (l->lcdc & 0x08) ? 0x1C00 : 0x1800;
        bg_row(bg_idx, bg_map, unsigned_ids, (uint8_t)(y + l->scy), l->scx, 0, XRES);

        int wx = (int)l->wx - 7;           // WX guarda a posição + 7
        if ((l->lcdc & 0x20) && win_y_cond && wx < XRES) {
            uint16_t win_map = (l->lcdc & 0x40) ? 0x1C00 : 0x1800;
            bg_row(bg_idx, win_map, unsigned_ids, win_line, -wx, wx < 0 ? 0 : wx, XRES);
            win_line++;                    // só avança nas linhas em que a janela apareceu
        }
    } else {
        memset(bg_idx, 0, sizeof bg_idx);
    }

    // paletas expandidas: indice 0..3 -> tom 0..3
    uint8_t bg_pal[4] = { l->bgp & 3, (l->bgp >> 2) & 3, (l->bgp >> 4) & 3, (l->bgp >> 6) & 3 };

    int sel[10], n = 0;
    if (l->lcdc & 0x02) {
        int h = (l->lcdc & 0x04) ? 16 : 8;
        for (int i = 0; i < 40 && n < 10; i++) {
            int sy = b->oam[i * 4] - 16;
            if (y >= sy && y < sy + h) sel[n++] = i;
        }
    }
    if (n == 0) {                          // caso comum: sem sprites na linha
        for (int x = 0; x < XRES; x++) out[x] = bg_pal[bg_idx[x]];
        hal_draw_line(y, out);
        return;
    }

    int h = (l->lcdc & 0x04) ? 16 : 8;
    uint8_t obj_color[XRES] = {0};
    uint8_t obj_attr[XRES] = {0};
    for (int a = 1; a < n; a++) {
        int k = sel[a], j = a - 1;
        while (j >= 0 && b->oam[sel[j] * 4 + 1] > b->oam[k * 4 + 1]) { sel[j + 1] = sel[j]; j--; }
        sel[j + 1] = k;
    }
    for (int s = 0; s < n; s++) {
        const uint8_t *o = &b->oam[sel[s] * 4];
        int sx = o[1] - 8;
        uint8_t tile = o[2], attr = o[3];
        int r = y - (o[0] - 16);                 // linha dentro do sprite
        if (attr & 0x40) r = h - 1 - r;          // flip vertical
        if (h == 16) tile = (uint8_t)((tile & 0xFE) + (r >> 3));
        uint16_t addr = (uint16_t)tile * 16 + (r & 7) * 2;
        uint8_t lo = b->vram[addr], hi = b->vram[addr + 1];

        for (int px = 0; px < 8; px++) {
            int x = sx + px;
            if (x < 0 || x >= XRES || obj_color[x]) continue;
            int bit = (attr & 0x20) ? px : 7 - px;   // flip horizontal
            uint8_t c = (uint8_t)((((hi >> bit) & 1) << 1) | ((lo >> bit) & 1));
            if (c == 0) continue;                    // cor 0 é transparente
            obj_color[x] = c;
            obj_attr[x] = attr;
        }
    }

    for (int x = 0; x < XRES; x++) {
        bool obj_wins = obj_color[x] &&
                        !((obj_attr[x] & 0x80) && bg_idx[x] != 0);   // "BG sobre OBJ"
        if (obj_wins) {
            uint8_t pal = (obj_attr[x] & 0x10) ? l->obp1 : l->obp0;
            out[x] = (pal >> (obj_color[x] * 2)) & 3;
        } else {
            out[x] = bg_pal[bg_idx[x]];
        }
    }
    hal_draw_line(y, out);
}

void ppu_oam_dma(uint8_t value) {
    for (int i = 0; i < 0xA0; i++)
        ppu.bus->oam[i] = bus_read(ppu.bus, (uint16_t)((value << 8) | i));
}

// Proximo ponto (dot) da linha em que algo muda: fim do modo 2 (80), fim do modo 3 (252)
// ou fim da linha (456). Fora das linhas visiveis (VBlank) so existe o fim da linha.
static uint32_t next_event(uint8_t ly, uint32_t dots) {
    if (ly < YRES) {
        if (dots < MODE2_DOTS) return MODE2_DOTS;
        if (dots < MODE2_DOTS + MODE3_DOTS) return MODE2_DOTS + MODE3_DOTS;
    }
    return DOTS_PER_LINE;
}

// Avanca `dots` pontos de uma vez. So para nos eventos acima, onde faz o mesmo que
// o ppu_tick de 1 ponto fazia: troca de modo, render_line, ++LY, VBlank. Entre dois
// eventos nada muda, entao somar de uma vez da o mesmo estado que contar um a um.
void ppu_advance(uint32_t dots) {
    lcd_context *l = lcd_get();
    if (!(l->lcdc & 0x80)) return;

    while (dots) {
        uint32_t ev = next_event(l->ly, ppu.line_dots);
        uint32_t step = ev - ppu.line_dots;
        if (step > dots) { ppu.line_dots += dots; return; }
        ppu.line_dots = ev;
        dots -= step;

        if (ev == MODE2_DOTS) {
            set_mode(MODE_DRAW);
        } else if (ev == MODE2_DOTS + MODE3_DOTS) {
            PROF(5, render_line());
            set_mode(MODE_HBLANK);
        } else {                                    // ev == DOTS_PER_LINE
            ppu.line_dots = 0;
            l->ly++;
            if (l->ly == YRES) {
                win_y_cond = false;
                win_line = 0;
                set_mode(MODE_VBLANK);
                request_interrupt(0);
                ppu.frames++;
            } else if (l->ly >= LINES) {
                l->ly = 0;
                set_mode(MODE_OAM);
            } else if (l->ly < YRES) {
                set_mode(MODE_OAM);
            }
            ppu_stat_changed();
        }
    }
}

// 4 pontos por ciclo-M. Com o LCD desligado ppu_advance nao faz nada, mas last anda igual.
void ppu_sync(void) {
    uint32_t n = emu_clock() - ppu.last;
    if (n) { ppu.last += n; PROF(3, ppu_advance(4 * n)); }
}

// Quem so olha IF ou o contador de quadros precisa da PPU em dia apenas quando passou um
// evento: modo 2->3, 3->0 (render_line), fim da linha (LY, VBlank, STAT). Antes do proximo
// evento nada na PPU muda de forma visivel a esses observadores.
void ppu_sync_irq(void) {
    uint32_t n = emu_clock() - ppu.last;
    if (!n) return;
    lcd_context *l = lcd_get();
    if (l->lcdc & 0x80) {
        if (4 * n < next_event(l->ly, ppu.line_dots) - ppu.line_dots) return;
    }
    ppu_sync();
}
