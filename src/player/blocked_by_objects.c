/* Both functions run after the pad and the platform have set the speed and before the player moves. */
#include "common.h"
#include "camera.h"
#include "level.h"
#include "object_types.h"
#include "platforms.h"
#include "player.h"

/* TYPE_ROPED_SLAB pushes the player down. Only the first of the two branches converts its speed to whole pixels. */
void player_pushed_down_by_object(void) {
    Object *slab;

    slab = &level_objects.list[roped_slab_id];
    if (!(slab->flags & OBJ_ACTIVE))
        return;
    if (player.x > slab->x - 82 && player.x < slab->x + 150 && player.y < slab->y + 96) {
        player.y = slab->y + 96;
        if (player.state != PLAYER_IN_AIR) {
            object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_TOP);
            player.speed_y = speed_to_frame_pixels(slab->speed_y);
            air_frames = 0;
            air_move_timer = -1;
            player.counts[0] = 0;
            player.counts[1] = 0;
            jump_button_phase = 0;
        } else {
            player.speed_y = slab->speed_y;
        }
    }
    if (slab->y > camera_y + 192)
        slab->flags &= ~OBJ_ALIVE;
}

/* Tests at five heights of the player's box whether his leading edge crosses the near side of an object in this frame.
   The frame box of an object is too wide for that, so it is cut by a quarter, and its top is that of the body or of the
   part he can stand on. */
s16 player_blocked_by_object(void) {
    s16 x, y, w, h;
    s16 part_x, part_y, part_w, part_h;
    s16 blocked;
    s16 front;
    s16 quarter;
    s16 i;
    s16 probe_y;
    s16 right;
    s16 bottom;
    Object *o;

    blocked = 0;
    if (player.speed_x == 0)
        goto done;
    front = player_box_x + (player.speed_x > 0 ? player_box_w : 0);
    quarter = player_box_h >> 2;
    o = &level_objects.list[active_ids[0]];
    for (i = 0; i < active_count; i++, o = &level_objects.list[active_ids[i]]) {
        if (!type_flags[o->type].blocks_player)
            continue;
        object_frame_box(o, &x, &y, &w, &h);
        x += w >> 3;
        w -= w >> 2;
        if (o->flags2 & OBJ2_CARRIES) {
            /* One pixel lower under his feet, or the platform would block its own rider. */
            object_part_box(o, o->own_5E[1], &part_x, &part_y, &part_w, &part_h);
            y = part_y + o->own_5E[0] + (player.link == o->id);
        } else {
            y = o->y + o->own_5E[0];
        }
        h = o->y + o->offset_y - y;
        if (type_flags[o->type].blocks_narrowly) {
            y += 2;
            x += 6;
            w -= 12;
        }
        if (o->type == TYPE_BREAKING_BOULDER) {
            x += 4;
            w -= 8;
        }
        right = x + w;
        if ((player.speed_x > 0 && front >= x - player.speed_x && front <= x)
            || (front >= right + player.speed_x && front <= right)) {
            probe_y = player_box_y;
            bottom = y + h;
            if ((probe_y >= y && probe_y <= bottom) || ((probe_y += quarter) >= y && probe_y <= bottom)
                || ((probe_y += quarter) >= y && probe_y <= bottom)
                || ((probe_y += quarter) >= y && probe_y <= bottom)
                || ((probe_y += quarter) >= y && probe_y <= bottom)) {
                blocked = 1;
                break;
            }
        }
    }
done:
    return blocked;
}
