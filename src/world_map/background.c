#include "common.h"
#include "camera.h"
#include "lib/sega_vdp.h"
#include "world_map.h"

extern s16 map_last_camera_y;

/* Uses the camera of the previous frame, because the sprites show up one frame late. x and y are the screen position
   of the map's corner. */
void map_scroll_background(s32 unused_x, s32 unused_y, s16 x, s16 y) {
    s32 scroll_y;

    if (map_last_camera_x == -1) {
        map_last_camera_x = camera_x;
        map_last_camera_y = camera_y;
    }
    layer_select(LAYER_NBG1);
    scroll_y = (map_last_camera_y - y) * 65536.0;
    layer_set_position((s32)((map_last_camera_x - x) * 65536.0), scroll_y, 0);
    layer_set_size(65536, 65536); /* 1.0 */
    layer_finish();
    map_last_camera_x = camera_x;
    map_last_camera_y = camera_y;
}
