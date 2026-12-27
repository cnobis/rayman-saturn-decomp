#include "common.h"
#include "graphics.h"
#include "player.h"

/* Hit points 1 and 2 go to shown_digits[3], hit points 3 and 4 to shown_digits[2]. Each pair has its own symbol. */
void player_counters_split_digits(void) {
    if (player_counters.max_hit_points == 2) {
        player_counters.shown_digits[3] = player.hit_points;
        player_counters.shown_digits[2] = 0;
    } else if (player.hit_points <= 2) {
        player_counters.shown_digits[3] = player.hit_points;
        player_counters.shown_digits[2] = 0;
    } else {
        player_counters.shown_digits[3] = 2;
        player_counters.shown_digits[2] = player.hit_points - 2;
    }
    player_counters.shown_digits[1] = player_counters.lives % 10;
    player_counters.shown_digits[0] = player_counters.lives / 10;
    player_counters.ting_count = player_counters.ting_count > 99 ? 99 : player_counters.ting_count;
    player_counters.ting_digits[0] = player_counters.ting_count / 10;
    player_counters.ting_digits[1] = player_counters.ting_count % 10;
}
