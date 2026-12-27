/* Particles are single pixels. The slave CPU writes them into the frame buffer after the VDP1 has finished
   drawing. */
#include "common.h"
#include "effects.h"
#include "graphics.h"

#define FRAME_BUFFER_WIDTH 512 /* in halfwords */
#define PARTICLE_COLOR 0x40FD  /* color 253 with the priority of the objects */

void frame_buffer_set_pixel(s32 x, s32 y) {
    s32 index;
    s16 pixel_y = y;
    s16 pixel_x = x;

    if (pixel_x >= 1 && pixel_x <= 319 && pixel_y >= 1 && pixel_y <= 223) {
        index = FRAME_BUFFER_WIDTH * pixel_y + pixel_x;
        ((u16 *)frame_buffer_address)[index] = PARTICLE_COLOR;
    }
}

void particle_groups_draw(void) {
    s16 i;
    s16 j;
    Particle *particle;
    u8 pixel_y;
    s16 flip;

    for (i = 0; i < PARTICLE_GROUPS; i++) {
        if (particle_groups[i][GROUP_IN_USE]) {
            particle = (Particle *)particle_groups[i];
            for (j = 0; j < PARTICLES_IN_GROUP; j++) {
                if (particle->alive >= PARTICLE_ALIVE && particle->y > 0) {
                    /* No effect because pixel_y is never read. */
                    flip = 0;
                    if ((*(s8 *)&particle->speed_y < 0) != flip) {
                        pixel_y = particle->y >> 6;
                    }
                    frame_buffer_set_pixel((s16)(particle->x >> 6), (s16)(particle->y >> 6));
                }
                particle++;
            }
        }
    }
}
