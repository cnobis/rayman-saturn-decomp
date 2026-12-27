/* The ship and its crew form a circular list through group_next. Releasing a crew member takes it out of that list. */
#include "common.h"
#include "enemies.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "script.h"
#include "viking.h"

/* own_3E. The pirate and the cannon helmet are released in the same frame, the viking after both are gone. */
enum {
    TURN_FIRST = 0,
    TURN_CANNON_HELMET = 1,
    TURN_PIRATE = 2,
    TURN_VIKING = 3,
    TURN_OVER = 4
};

/* Releases crew while the script gives no command. The next turn waits until the last member released (own_3C) is out
   of play and own_6B has run out.

   wanted is set to the ship's own type if nobody is due. The search uses the same comparison: coming around to the
   ship means that there is no such member. */
void pirate_ship_release_group(Object *o) {
    Object *member;
    s32 again; /* another member follows in this frame */
    u8 wanted;
    u8 last_gone;
    u8 i;

    switch (o->command) {
    case COMMAND_WAIT:
        o->speed_x = o->speed_y = 0;
        break;
    case COMMAND_SPEEDS:
        o->speed_x = o->timer;
        o->speed_y = o->link;
        break;
    case COMMAND_NONE:
        if (!(o->flags & OBJ_LINKED))
            break;
        last_gone = 1;
        if (o->own_3C != -1) {
            member = &level_objects.list[o->own_3C];
            if (member->flags & OBJ_ACTIVE)
                last_gone = 0;
            else
                last_gone = 1;
        }
        if (last_gone && o->own_6B && frame_divider[2])
            o->own_6B--;
        do {
            again = 0;
            if (o->own_6B)
                continue;
            switch (o->own_3E) {
            case TURN_FIRST:
                o->own_3E = TURN_PIRATE;
                /* fall through */
            case TURN_OVER:
                wanted = o->type;
                break;
            case TURN_CANNON_HELMET:
                o->own_3E = TURN_VIKING;
                wanted = TYPE_CANNON_HELMET_RIDING;
                break;
            case TURN_PIRATE:
                o->own_3E = TURN_CANNON_HELMET;
                wanted = TYPE_PIRATE;
                again = 1;
                break;
            case TURN_VIKING:
                o->own_3E = TURN_OVER;
                wanted = TYPE_VIKING;
                break;
            }
            if (!again)
                o->own_6B = 50;
            if (wanted == o->type)
                continue;
            script_skip_command(o);
            o->script_arg = 0;
            i = o->id;
            do {
                i = group_next[i];
                member = &level_objects.list[i];
            } while (member->type != wanted && member->type != o->type);
            if (member->type == o->type)
                continue;
            switch (member->type) {
            case TYPE_CANNON_HELMET_RIDING:
                cannon_helmet_follow_ship(member);
                break;
            case TYPE_PIRATE:
                pirate_join_ship(member);
                break;
            case TYPE_VIKING:
                viking_follow_ship(member);
                viking_start_fight(member);
                break;
            }
            object_leave_group(member);
            object_move(member);
            object_update_screen_pos(member);
            member->flags |= OBJ_ALIVE;
            o->own_3C = member->id;
        } while (again);
        break;
    }
}
