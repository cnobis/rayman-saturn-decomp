#include "common.h"
#include "level.h"
#include "player.h"

void level_finish(void) {
    level_choose_next(&player);
    level_change_requested = 1;
}
