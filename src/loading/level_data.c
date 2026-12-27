/* The object and map files are memory images. Their headers are copied into variables, and everything else is used
   where it was loaded. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/libc.h"
#include "loading.h"
#include "menus.h"
#include "player.h"
#include "text.h"
#include "world_map.h"

/* second header of a level's .DTA file */
typedef struct {
    u8 *next; /* becomes group_next */
    u8 count;
} ObjectLinks;

extern ObjectLinks object_links_record;

#define COPY_BYTE() \
    byte = *source++; \
    *target++ = byte;
#define COPY_7_BYTES() \
    COPY_BYTE() \
    COPY_BYTE() \
    COPY_BYTE() \
    COPY_BYTE() \
    COPY_BYTE() \
    COPY_BYTE() \
    COPY_BYTE()

/* The cast forces a call of the library's memcpy. GCC would expand a plain one inline. */
#define COPY_OBJECT(TARGET) CALLED_AS(void *(*)(), memcpy)(TARGET, source, sizeof(Object))

/* Copies 12 bytes and returns the end of the source. */
static __inline__ u8 *copy_font_data(u8 *source, u8 *target) {
    u8 byte;

    COPY_7_BYTES()
    COPY_BYTE()
    COPY_BYTE()
    COPY_BYTE()
    COPY_BYTE()
    *target = *source++;
    return source;
}

void *common_objects_unpack(void) {
    void *result;
    u8 *source = common_load_buffer;

    source = copy_font_data(source, (u8 *)&small_font_sprites);
    source = copy_font_data(source, (u8 *)&large_font_sprites);

    COPY_OBJECT(&player);
    source += sizeof(Object);
    COPY_OBJECT(&map_player_object);
    source += sizeof(Object);
    COPY_OBJECT(&continue_screen_object);
    source += sizeof(Object);
    result = COPY_OBJECT(&status_digits_object);
    source += sizeof(Object);
    map_place_objects = (Object *)source;
    return result;
}

void level_take_objects(void) {
    u8 *source;
    u8 *target;
    u8 byte;

    if (current_world == WORLD_DREAM_FOREST) {
        source = WORLD1_LEVEL_OBJECTS_FILE;
        target = (u8 *)&level_objects;
        COPY_7_BYTES()
        COPY_BYTE()
        target = (u8 *)&object_links_record;
        COPY_7_BYTES()
        *target = *source;
    } else {
        source = LEVEL_OBJECTS_FILE;
        target = (u8 *)&level_objects;
        COPY_7_BYTES()
        COPY_BYTE()
        target = (u8 *)&object_links_record;
        COPY_7_BYTES()
        *target = *source;
    }
    group_next = object_links_record.next;
}

/* The .XMP file has the width, the height and then the cells. */
void level_take_map(void) {
    s16 *header = (s16 *)LEVEL_MAP_FILE;

    level_map.w = *header++;
    level_map.h = *header++;
    level_map.count = level_map.w * level_map.h;
    level_map.map = (u8 *)header;
    level_take_objects();
    UNDECLARED(sprite_palettes_load)();
}
