/* Bursts of particles. The slave CPU simulates them. A burst occupies one of eight groups until its last particle is
   gone. */
#include "common.h"
#include "camera.h"
#include "effects.h"
#include "object.h"

/* Positions and speeds are in 1/64 pixel. */
#define PIXELS(n) ((n) * 64)

s16 particles_take_group(void) {
    s16 found = -1;
    s16 i;

    for (i = 0; i < PARTICLE_GROUPS; i++) {
        if (particle_groups[i][GROUP_IN_USE] == 0) {
            particle_groups[i][GROUP_IN_USE] = 1;
            found = i;
            break;
        }
    }
    return found;
}

/* Group 0 has 64 particles and every further group 8 fewer. The range of the random speeds widens upward and to both
   sides with i. */
void particles_burst(s16 x, s16 y) {
    s16 group = particles_take_group();
    s16 *next_word;
    s16 i;
    s16 speed_y;
    s16 speed_x;

    if (group == -1)
        return;
    /* Fills in the Particle field by field. */
    next_word = particle_groups[group];
    for (i = 0; i < PARTICLES_IN_GROUP - (group << 3); i++) {
        *next_word++ = x << 6;
        *next_word++ = y << 6;
        speed_y = random_up_to((i << 2) + 128) - 256;
        speed_y -= i << 1;
        speed_x = random_up_to((i << 2) + 64);
        speed_x -= 32;
        *next_word++ = speed_x - (i << 1);
        *next_word++ = speed_y;
        *(u8 *)next_word = random_up_to(8) + 8;
        ((u8 *)next_word)[1] = PARTICLE_ALIVE;
        next_word++;
    }
}

/* The camera's movement is subtracted. Particles die at the left and right edges and 16 pixels below the screen, but
   not above it. */
void particles_move(void) {
    s16 i;
    s16 j;
    s16 any_alive;
    s16 dx;
    s16 dy;
    Particle *particle;

    dx = scroll_dx * 64;
    dy = scroll_dy * 64;
    for (i = 0; i < PARTICLE_GROUPS; i++) {
        any_alive = 0;
        if (particle_groups[i][GROUP_IN_USE] == 1) {
            particle = (Particle *)particle_groups[i];
            for (j = 0; j < PARTICLES_IN_GROUP; particle++, j++) {
                if (particle->alive >= PARTICLE_ALIVE) {
                    particle->x += particle->speed_x - dx;
                    particle->y += particle->speed_y - dy;
                    if (particle->x < 1 || particle->x > PIXELS(320) || particle->y > PIXELS(240)) {
                        particle->alive = 0;
                    } else {
                        any_alive = 1;
                    }
                    particle->speed_y += particle->pull;
                }
            }
            particle_groups[i][GROUP_IN_USE] = any_alive;
        }
    }
}
