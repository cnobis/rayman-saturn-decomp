/* Each frame the master CPU queues jobs for the slave, which scrolls the layers and handles the particles and the
   drifting dots. */
#ifndef SLAVE_CPU_H
#define SLAVE_CPU_H

#include "types.h"

/* Added to an address, this bypasses the cache. */
#define CACHE_THROUGH 0x20000000

/* A 0 in the queue makes the slave wait for the master to write the next job. */
enum {
    JOB_END = 1,
    JOB_SCROLL_LEVEL = 2,
    JOB_PARTICLE_BURST = 3, /* followed by x and y */
    JOB_PARTICLES = 4,
    JOB_ACTIVE_LIST = 5,    /* never queued */
    JOB_DOTS_MOVE = 6,      /* followed by the x and y speeds, which are ignored */
    JOB_DOTS_DRAW = 7,
    JOB_SCROLL_BACKGROUND = 8
};

/* The slave sets this back to 0 when the function has returned. */
extern void (*slave_job)();

/* A write to this address sets the slave's input capture flag, which slave_run_jobs polls. */
#define SLAVE_WAKE() *(s16 *)0x21000000 = -1

#define SLAVE_IS_WORKING (*(volatile s32 *)((u32)&slave_job + CACHE_THROUGH))

/* console/slave_cpu_jobs.c */
void slave_clear_busy(void);
s32 slave_wait_not_busy(void);
void slave_begin_scroll_job(void);
s32 slave_read_answer(void);
void slave_start_level(void);
void slave_queue_particle_burst(s16 x, s16 y);
void slave_queue_particles(void);
void slave_prepare_dots(void);
void slave_clear_particles(void);
void slave_queue_dots_move(void);
void slave_queue_dots_draw(void);
void slave_start_background_frame(void);
void slave_start_frame(void);
void slave_queue_end(void);

#endif
