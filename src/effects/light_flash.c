/* The flashes in Band Land 4 and Picture City 9. level_run_flashes starts one at random and calls flash_update or
   flash_die_away every frame until flash_state is FLASH_OFF. */
#include "common.h"
#include "effects.h"
#include "level.h"
#include "lib/sega_vdp.h"

#define FLASHED_LAYERS (LAYER_SPRITES | LAYER_NBG3 | LAYER_NBG1 | LAYER_NBG0)

/* flash_phase */
enum {
    FLASH_CLEARS, /* fades what an interrupted flash left behind */
    FLASH_STRIKES,
    FLASH_FLICKERS
};

extern s16 flash_amount;
extern s16 flash_step;
extern s16 flash_phase;

/* The flash is added to the color offset the level already has. */
#define SHOW_FLASH() \
    vdp2_set_color_offset(0, FLASHED_LAYERS, level_color_offset_red + flash_amount, \
                          level_color_offset_green + flash_amount, level_color_offset_blue + flash_amount)

/* A flash is one bright peak of 250 (five frames up and five down) and then a dimmer one of 100 that takes ten frames
   each way. */
void flash_update(void) {
    switch (flash_phase) {
    case FLASH_CLEARS:
        flash_amount -= 10;
        if (flash_amount <= 0) {
            flash_amount = 0;
            flash_phase = FLASH_STRIKES;
        }
        break;
    case FLASH_STRIKES:
        if (flash_amount == 250)
            flash_step = -50;
        else if (flash_amount == 0)
            flash_step = 50;
        flash_amount += flash_step;
        if (flash_amount == 0)
            flash_phase = FLASH_FLICKERS;
        break;
    case FLASH_FLICKERS:
        if (flash_amount == 100)
            flash_step = -10;
        else if (flash_amount == 0)
            flash_step = 10;
        flash_amount += flash_step;
        if (flash_amount == 0) {
            flash_phase = FLASH_CLEARS;
            flash_state = FLASH_OFF;
        }
        break;
    }
    SHOW_FLASH();
}

/* Called when the player enters PLAYER_SPECIAL during a flash. The second peak is skipped. */
void flash_die_away(void) {
    if (flash_amount > 0) {
        flash_amount -= 10;
        SHOW_FLASH();
    } else {
        flash_amount = 0;
        flash_phase = FLASH_CLEARS;
        flash_state = FLASH_OFF;
    }
}
