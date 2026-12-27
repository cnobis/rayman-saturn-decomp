#include "common.h"
#include "lib/sega_vdp.h"

/* Bytes of WCTLA to WCTLD (one per layer) */
enum {
    WINDOW_BYTE_NBG1, /* also EXBG */
    WINDOW_BYTE_NBG0, /* also RBG1 */
    WINDOW_BYTE_NBG3,
    WINDOW_BYTE_NBG2,
    WINDOW_BYTE_SPRITES,
    WINDOW_BYTE_RBG0,
    WINDOW_BYTE_COLOR_CALC,
    WINDOW_BYTE_ROTATION
};

#define SET_BYTE(LAYER, BYTE)     \
    if (chosen & LAYER)           \
        controls[BYTE] |= set;    \
    else                          \
        controls[BYTE] &= clear;

/* Touches only the bytes of the layers in layers: set is ORed into those that are also in chosen, the rest are ANDed
   with clear. */
void vdp2_set_window_bits(s32 chosen, s32 layers, u8 *controls, u8 set, u8 clear) {
    if ((layers & LAYER_NBG0) || (layers & LAYER_RBG1)) {
        if ((chosen & LAYER_NBG0) || (chosen & LAYER_RBG1))
            controls[WINDOW_BYTE_NBG0] |= set;
        else
            controls[WINDOW_BYTE_NBG0] &= clear;
    }
    if ((layers & LAYER_NBG1) || (layers & LAYER_EXBG)) {
        if ((chosen & LAYER_NBG1) || (chosen & LAYER_EXBG))
            controls[WINDOW_BYTE_NBG1] |= set;
        else
            controls[WINDOW_BYTE_NBG1] &= clear;
    }
    if (layers & LAYER_NBG2) {
        SET_BYTE(LAYER_NBG2, WINDOW_BYTE_NBG2)
    }
    if (layers & LAYER_NBG3) {
        SET_BYTE(LAYER_NBG3, WINDOW_BYTE_NBG3)
    }
    if (layers & LAYER_RBG0) {
        SET_BYTE(LAYER_RBG0, WINDOW_BYTE_RBG0)
    }
    if (layers & LAYER_SPRITES) {
        SET_BYTE(LAYER_SPRITES, WINDOW_BYTE_SPRITES)
    }
    if (layers & LAYER_ROTATION_WINDOW) {
        SET_BYTE(LAYER_ROTATION_WINDOW, WINDOW_BYTE_ROTATION)
    }
    if (layers & LAYER_COLOR_CALC) {
        SET_BYTE(LAYER_COLOR_CALC, WINDOW_BYTE_COLOR_CALC)
    }
}
