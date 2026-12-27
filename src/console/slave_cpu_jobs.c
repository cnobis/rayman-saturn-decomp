/* The job queue of the slave CPU.

   In each frame of a level, slave_start_frame puts the first job into the queue and starts slave_run_commands on the
   slave. The master keeps adding jobs while the slave is already working through them, and closes the queue with
   JOB_END. The slave then overwrites the start of the queue with the scroll position of the level layer.

   Writes always reach memory, but each CPU may hold stale data in its cache, so the queue, the result and the two busy
   flags are read through CACHE_THROUGH. */
#include "common.h"
#include "camera.h"
#include "effects.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/sega_vdp.h"
#include "object.h"
#include "slave_cpu.h"

/* The queue, and later the result. Clearing the queue for a new frame also clears the busy flag in halfword 25.
   saves/file.c unpacks the backup library to the same address. */
#define SHARED_BLOCK ((s16 *)0x060D3000)
#define SHARED_HALFWORDS 50
#define SCROLL_BUSY 25

extern s16 *slave_queue_read;
extern s16 *slave_queue_write;
extern s16 slave_scroll_x;
extern s16 slave_scroll_y;

/* assembly */
s32 cache_control_write();

#define QUEUE_TAKE(variable) \
    variable = *(s16 *)((u8 *)slave_queue_read + CACHE_THROUGH); \
    slave_queue_read++

/* The arguments of slave_begin_scroll_job */
#define QUEUE_CAMERA()                    \
    *slave_queue_write++ = camera_x;      \
    *slave_queue_write++ = camera_y;      \
    *slave_queue_write++ = camera_prev_x; \
    *slave_queue_write++ = camera_prev_y; \
    *slave_queue_write++ = lava_screen_y

/* The scroll job comes first in every frame, and it alone sets the busy flag. The master waits for that job before it
   draws the background, while the rest of the queue is still open. */
void slave_clear_busy(void) {
    SHARED_BLOCK[SCROLL_BUSY] = 0;
}

s32 slave_wait_not_busy(void) {
    while (*(volatile s16 *)((u32)&SHARED_BLOCK[SCROLL_BUSY] + CACHE_THROUGH))
        ;
}

void slave_begin_scroll_job(void) {
    SHARED_BLOCK[SCROLL_BUSY] = 1;
    QUEUE_TAKE(scroll_camera_x);
    QUEUE_TAKE(scroll_camera_y);
    QUEUE_TAKE(scroll_last_camera_x);
    QUEUE_TAKE(scroll_last_camera_y);
    QUEUE_TAKE(wave_first_line);
}

void slave_write_answer(void) {
    slave_queue_read = SHARED_BLOCK;
    *slave_queue_read++ = slave_scroll_x;
    *slave_queue_read++ = slave_scroll_y;
}

s32 slave_read_answer(void) {
    slave_queue_write = (s16 *)((u32)SHARED_BLOCK + CACHE_THROUGH);
    nbg0_scroll_x = *slave_queue_write++;
    nbg0_scroll_y = *slave_queue_write++;
}

/* Runs on the slave when a level starts. Halfword 0 of the queue is skipped, and the arguments of level_scroll_begin
   follow it. */
void slave_run_level_start(void) {
    cache_control_write();
    slave_queue_read = &SHARED_BLOCK[1];
    slave_begin_scroll_job();
    QUEUE_TAKE(scroll_with_level);
    QUEUE_TAKE(scroll_world);
    QUEUE_TAKE(scroll_background);
    QUEUE_TAKE(scroll_map_height);
    QUEUE_TAKE(scroll_map_width);
    UNDECLARED(level_scroll_begin)();
    slave_write_answer();
}

/* Has the slave fill the tile layer and waits for it. */
void slave_start_level(void) {
    slave_queue_write = SHARED_BLOCK;
    *slave_queue_write++ = 0;
    QUEUE_CAMERA();
    *slave_queue_write++ = current_level;
    *slave_queue_write++ = current_world;
    *slave_queue_write++ = level_background;
    *slave_queue_write++ = level_map.h;
    *slave_queue_write++ = level_map.w;
    slave_job = slave_run_level_start;
    SLAVE_WAKE();
    while (SLAVE_IS_WORKING) {
    }
    CALLED_AS(void (*)(), slave_read_answer)();
    /* 16.16 fixed point */
    layer_select(LAYER_NBG0);
    layer_set_position(nbg0_scroll_x * 65536.0, nbg0_scroll_y * 65536.0, 0);
    layer_set_size(0x10000, 0x10000);
    layer_finish();
    gouraud_gray_index = 0;
    gouraud_gray_change = 1;
    gouraud_gray_frames = 0;
    switch (level_background_types[current_world][current_level]) {
    case BACKGROUND_VERTICAL:
        UNDECLARED(background_set_up_columns)();
        if (current_world == WORLD_BLUE_MOUNTAINS && current_level == 7) {
            UNDECLARED(vdp2_hide_nbg1)();
        } else {
            layer_select(LAYER_NBG1);
            layer_set_position(24 << 16, 0, 0);
            layer_finish();
        }
        break;
    case BACKGROUND_WHOLE:
    case BACKGROUND_BANDS:
    case BACKGROUND_STILL:
    case BACKGROUND_LAST_FIGHT:
        UNDECLARED(background_set_up_bands)();
        layer_select(LAYER_NBG1);
        layer_set_position(0, 0, 0);
        layer_finish();
        break;
    }
    camera_prev_x = camera_x;
    camera_prev_y = camera_y;
    if (level_background_types[current_world][current_level] != BACKGROUND_VERTICAL)
        UNDECLARED(loose_sprites_set_y)();
}

void slave_queue_particle_burst(s16 x, s16 y) {
    *slave_queue_write++ = JOB_PARTICLE_BURST;
    *slave_queue_write++ = x;
    *slave_queue_write++ = y;
}

/* The CPU plots the particles into the frame buffer itself, so the VDP1 must have finished drawing. */
void slave_run_particles(void) {
    UNDECLARED(particles_move)();
    vdp1_wait_draw_end();
    UNDECLARED(particle_groups_draw)();
}

void slave_queue_particles(void) {
    *slave_queue_write++ = JOB_PARTICLES;
}

void particles_and_dots_clear(void) {
    s16 i, j;

    for (i = 0; i < PARTICLE_GROUPS; i++) {
        s16 *cell;

        particle_groups[i][GROUP_IN_USE] = 0;
        cell = particle_groups[i];
        for (j = 0; j < GROUP_IN_USE; j++)
            *cell++ = 0;
    }
    for (i = 0; i <= 7; i++) {
        dots_shown_counts[i] = 0;
        dots_depth_first[i] = 0;
    }
}

void dots_start_program_11(void) {
    UNDECLARED(dots_start_program)(11);
}

/* Only four levels have drifting dots. The ones in Dream Forest 9 start moving at once. */
void slave_prepare_dots(void) {
    dots_speed_x = 0;
    dots_speed_y = 0;
    if (((current_world == WORLD_DREAM_FOREST || current_world == WORLD_BLUE_MOUNTAINS) && current_level == 9)
        || (current_world == WORLD_BAND_LAND && current_level == 13)
        || (current_world == WORLD_BAND_LAND && current_level == 14)) {
        while (SLAVE_IS_WORKING) {
        }
        slave_job = dots_init;
        SLAVE_WAKE();
        while (SLAVE_IS_WORKING) {
        }
    }
    if (current_world == WORLD_DREAM_FOREST && current_level == 9) {
        slave_job = dots_start_program_11;
        SLAVE_WAKE();
        while (SLAVE_IS_WORKING) {
        }
    }
}

void slave_clear_particles(void) {
    slave_job = particles_and_dots_clear;
    SLAVE_WAKE();
    while (SLAVE_IS_WORKING) {
    }
}

/* Never called. The master builds the list of active objects itself. */
void slave_queue_active_list(void) {
    *slave_queue_write++ = JOB_ACTIVE_LIST;
}

void slave_queue_dots_move(void) {
    *slave_queue_write++ = JOB_DOTS_MOVE;
    *slave_queue_write++ = dots_speed_x;
    *slave_queue_write++ = dots_speed_y;
}

void slave_queue_dots_draw(void) {
    *slave_queue_write++ = JOB_DOTS_DRAW;
}

void slave_run_commands(void) {
    s16 command;
    s16 x;
    s16 y;
    s16 done = 0;

    slave_queue_read = SHARED_BLOCK;
    while (!done) {
        while ((command = *(volatile s16 *)((u8 *)slave_queue_read + CACHE_THROUGH)) == 0)
            ;
        slave_queue_read++;
        switch ((u16)command) {
        case JOB_END:
            done = 1;
            break;
        case JOB_SCROLL_LEVEL:
            UNDECLARED(slave_scroll_level)();
            break;
        case JOB_SCROLL_BACKGROUND:
            UNDECLARED(slave_scroll_background)();
            break;
        case JOB_PARTICLE_BURST:
            QUEUE_TAKE(x);
            QUEUE_TAKE(y);
            CALLED_AS(s32 (*)(u16, u16), particles_burst)(x, y);
            break;
        case JOB_PARTICLES:
            slave_run_particles();
            break;
        case JOB_ACTIVE_LIST:
            UNDECLARED(objects_build_active_list)();
            break;
        case JOB_DOTS_MOVE:
            /* The queued speeds are skipped, and the variables are read directly. */
            slave_queue_read += 2;
            UNDECLARED(dots_move)(dots_speed_x, dots_speed_y);
            UNDECLARED(dots_update_mode)();
            break;
        case JOB_DOTS_DRAW:
            if (scroll_world == WORLD_BLUE_MOUNTAINS || scroll_with_level == 14)
                vdp1_wait_draw_end();
            UNDECLARED(dots_draw_far)();
            UNDECLARED(dots_draw_near)();
            break;
        }
    }
    slave_write_answer();
}

/* level_frame uses this for the extra scroll step after a frame that took too long. The level layer stays where it
   is. */
void slave_start_background_frame(void) {
    s16 i;
    s16 *cell = SHARED_BLOCK;

    for (i = 0; i < SHARED_HALFWORDS; i++)
        *cell++ = 0;
    slave_queue_write = SHARED_BLOCK;
    *slave_queue_write++ = JOB_SCROLL_BACKGROUND;
    QUEUE_CAMERA();
    slave_job = slave_run_commands;
    SLAVE_WAKE();
}

void slave_start_frame(void) {
    s16 i;
    s16 *cell = SHARED_BLOCK;

    for (i = 0; i < SHARED_HALFWORDS; i++)
        *cell++ = 0;
    slave_queue_write = SHARED_BLOCK;
    *slave_queue_write++ = JOB_SCROLL_LEVEL;
    QUEUE_CAMERA();
    slave_job = slave_run_commands;
    SLAVE_WAKE();
}

void slave_queue_end(void) {
    *slave_queue_write++ = JOB_END;
}
