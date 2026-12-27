#ifndef EFFECTS_H
#define EFFECTS_H

#include "object.h"
#include "types.h"

/* The drifting dots have eight depths. The scale of a depth is DOTS_NEAREST_SCALE plus DOTS_DEPTH_STEP times its
   number, where 0 is the original size and 256 half of it. All depths shrink toward the vanishing point. */
#define DOTS_DEPTH_STEP 32
#define DOTS_NEAREST_SCALE (-2 * DOTS_DEPTH_STEP)
#define DOTS_VANISHING_X 160
#define DOTS_VANISHING_Y 170

typedef struct {
    s16 x;     /* before scaling */
    s16 y;
    s16 z;     /* scale of its depth */
    s16 unk_6; /* never read */
} DriftingDot;

extern DriftingDot drifting_dots[512];
extern s16 dots_depth_first[8];  /* index of the first dot by depth */
extern s16 dots_shown_counts[8]; /* by depth */
extern s16 dots_drawing_on;
extern s16 dots_speed_x;         /* in 1/4 pixel per frame */
extern s16 dots_speed_y;

typedef struct {
    s16 x;    /* on the screen, in 1/64 pixel */
    s16 y;
    s16 speed_x;
    s16 speed_y;
    u8 pull;  /* added to speed_y in every frame */
    u8 alive; /* 0 or PARTICLE_ALIVE */
} Particle;

#define PARTICLE_ALIVE 128

/* Each group is an array of 64 Particles and then a halfword that is not 0 while the group is in use. */
#define PARTICLE_GROUPS 8
#define PARTICLES_IN_GROUP 64
#define GROUP_IN_USE 320 /* index of that halfword */
extern s16 particle_groups[PARTICLE_GROUPS][GROUP_IN_USE + 1];

/* flash_state */
enum {
    FLASH_OFF,
    FLASH_RUNS,     /* flash_update */
    FLASH_DIES_AWAY /* flash_die_away */
};
extern u8 flash_state;

/* The point that keeps its position in scale_x and scale_y */
extern s16 scale_origin_x;
extern s16 scale_origin_y;

/* own_3C of a sparkle that is part of the status display */
#define SPARKLE_ON_SCREEN 255

extern Object *walker_burst_object; /* the object that the walkers fly out of */
extern u8 walker_burst_requested;

/* effects/light_flash.c */
void flash_update(void);
void flash_die_away(void);

/* effects/drifting_dots_draw.c */
void dots_write_shapes(void);
void dots_init_list(void);
void dots_draw_far(void);
void dots_draw_near(void);

/* effects/particles_draw.c */
void particle_groups_draw(void);

/* effects/sparkle_on_object.c */
void sparkle_update(Object *o);

/* effects/dust.c */
void dust_show_pair(Object *src);

/* effects/bursts.c */
Object *object_show_burst(Object *o);
void object_replace_with_burst(Object *o);
void maraca_drop_handle(Object *o);
s16 object_angle_to_player(Object *o);

/* effects/sparkles.c */
Object *sparkle_allocate(void);
void sparkle_show_at_object(Object *o);
void sparkle_show_five_on_object(Object *src);
s16 sparkle_allocate_on_screen(void);

/* effects/drifting_dots_move.c */
void dots_init(void);
void dots_move(s32 speed_x, s32 speed_y);
void dots_start_program(s16 program);
void dots_update_mode(void);

/* effects/particles_move.c */
void particles_burst(s16 x, s16 y);
void particles_move(void);

/* effects/firefly.c */
void firefly_init(void);
void firefly_update(void);

/* effects/spiral.c */
void spiral_draw(void);

#endif
