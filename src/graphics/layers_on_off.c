/* All settings except "shown" are zero here, so switching a layer on or off also resets its tile format, plane size
   and maps. */
#include "common.h"
#include "graphics.h"

void vdp2_show_nbg0(void) {
    LayerSettings settings;

    layer_select(LAYER_NBG0);
    layer_setup_clear(&settings);
    settings.shown = 1;
    layer_setup_apply(LAYER_NBG0, &settings);
    layer_finish();
}

void vdp2_hide_nbg0(void) {
    LayerSettings settings;

    layer_select(LAYER_NBG0);
    layer_setup_clear(&settings);
    settings.shown = 0;
    layer_setup_apply(LAYER_NBG0, &settings);
    layer_finish();
}

void vdp2_show_nbg1(void) {
    LayerSettings settings;

    layer_select(LAYER_NBG1);
    layer_setup_clear(&settings);
    settings.shown = 1;
    layer_setup_apply(LAYER_NBG1, &settings);
    layer_finish();
}

void vdp2_hide_nbg1(void) {
    LayerSettings settings;

    layer_select(LAYER_NBG1);
    layer_setup_clear(&settings);
    settings.shown = 0;
    layer_setup_apply(LAYER_NBG1, &settings);
    layer_finish();
}

/* Never called. */
void unused_stub(void) {
}
