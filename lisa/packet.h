#ifndef NP_LOS_H
#define NP_LOS_H
#include <stdint.h>
typedef struct {
    int16_t top, left, bottom, right;
} LosRect;
typedef struct {
    uint16_t command, keys, pressed, pause;
    uint32_t bitmap;
    uint16_t count, cue, state, is_paused;
    LosRect rects[192];
    int16_t mouse_x, mouse_y;
} LosPacket;
void los_entry(LosPacket*);
#endif
