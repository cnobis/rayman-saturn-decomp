/* Bresenham's line algorithm for lines of separate points, such as the links of a swing and the path on the world
   map. */
#include "common.h"
#include "graphics.h"

void swap_halfwords(s16 *a, s16 *b) {
    s16 old_a = *a;
    s16 old_b = *b;

    *b = old_a;
    *a = old_b;
}

/* ALONG is the major axis and moves by MOVE in every step. ACROSS only moves when the error is positive. */
#define WALK(ALONG, ACROSS, NOT_PAST, MOVE) \
    for (ALONG++; ALONG NOT_PAST end; ALONG MOVE) { \
        count++; \
        if (error > 0) { \
            ACROSS += step; \
            error += error_aslant; \
        } else \
            error += error_straight; \
        if (count > left_out) { \
            plot(x, y); \
            count = 0; \
        } \
    }

/* Calls plot for every (gap + 1)th pixel from (x0, y0) toward (x1, y1) and stops at percent of the distance.

   The setup needs a line that goes right or down, so the ends of any other line are swapped. The walk still has to
   begin at the original start, which is now the far end, and runs backwards from there. In that case it starts one
   pixel too far out. */
void dotted_line_walk(void (*plot)(s16 x, s16 y), s16 x0, s16 y0, s16 x1, s16 y1, s32 gap, s16 percent) {
    s32 x;
    s32 y;
    s32 dx;
    s32 dy;
    s32 error;
    s32 end;
    s16 left_out;
    s16 error_straight; /* added to the error without and with a step on the minor axis */
    s16 error_aslant;
    s16 count;          /* at first 1 for a flat line, later the pixels since the last plot */
    s16 swapped;
    s32 step;           /* direction on the minor axis */
    s32 slope;

    count = 0;
    swapped = 0;
    left_out = gap;
    dx = x1 - x0;
    dy = y1 - y0;
    if (dx) {
        slope = ABS(dy / dx);
        if (slope > 0)
            count = 0;
        else
            count = 1;
    }
    if (count == 1) {
        if (dx < 0) {
            swapped = 1;
            swap_halfwords(&x0, &x1);
            swap_halfwords(&y0, &y1);
            dx = -dx;
            dy = -dy;
        } else if (dx == 0 && dy < 0) {
            swapped = 1;
            swap_halfwords(&y0, &y1);
            dy = -dy;
        }
        if (dy > 0)
            step = 1;
        else if (dy < 0)
            step = -1;
        else
            step = 0;
        dy = ABS(dy);
        error = dy * 2 - dx;
        error_aslant = (dy - dx) * 2;
        error_straight = dy * 2;
        if (swapped) {
            x = x1;
            y = y1;
            step = -step;
            end = x + (x0 - x) * percent / 100;
            WALK(x, y, >=, --)
        } else {
            x = x0;
            y = y0;
            end = x + (x1 - x) * percent / 100;
            WALK(x, y, <=, ++)
        }
    } else {
        if (dy < 0) {
            swapped = 1;
            swap_halfwords(&x0, &x1);
            swap_halfwords(&y0, &y1);
            dx = -dx;
            dy = -dy;
        } else if (dy == 0 && dx < 0) {
            swapped = 1;
            swap_halfwords(&x0, &x1);
            dx = -dx;
        }
        if (dx > 0)
            step = 1;
        else if (dx < 0)
            step = -1;
        else
            step = 0;
        dx = ABS(dx);
        error = dx * 2 - dy;
        error_aslant = (dx - dy) * 2;
        error_straight = dx * 2;
        if (swapped) {
            x = x1;
            y = y1;
            step = -step;
            end = y + (y0 - y) * percent / 100;
            WALK(y, x, >=, --)
        } else {
            x = x0;
            y = y0;
            end = y + (y1 - y) * percent / 100;
            WALK(y, x, <=, ++)
        }
    }
}
