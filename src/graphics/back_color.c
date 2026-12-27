#include "common.h"
#include "graphics.h"

/* The back screen reads its color from VRAM. */
#define BACK_COLOR (*(u16 *)(VDP2_MEMORY + 0x3EFFE))

/* Special values for vdp2_set_back_color */
#define WINDOW_OFF 0x8000
#define WINDOW_ON 0xFFFF

extern s16 vdp2_window_on;

/* An unused string. */
INCLUDE_ASM(main, D_06012E18);

/* WINDOW_ON masks the sprites and the level's layers out of the leftmost 20 pixels, so a strip of the back screen
   shows there. The color is only written while that window is on, and WINDOW_ON itself goes in as white. The
   transitions pass black, white and WINDOW_OFF but never WINDOW_ON, so the back screen never changes. */
void vdp2_set_back_color(u16 color) {
    if (color == WINDOW_OFF) {
        vdp2_set_window(0, 0, 0, 0, 20, 0, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1);
        vdp2_window_on = 0;
    }
    if (color == WINDOW_ON) {
        vdp2_set_window(0, 0, LEVEL_LAYERS, LEVEL_LAYERS, 20, 0, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1);
        vdp2_window_on = 1;
    }
    if (vdp2_window_on)
        BACK_COLOR = color;
}
