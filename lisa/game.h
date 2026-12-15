#ifndef SI_GAME_H
#define SI_GAME_H
#include <stdint.h>
#define TITLE 0
#define PLAY 1
#define END 2
#define WAVE_CLEAR 3
#define MOUSE_MODE 0
#define KEYBOARD_MODE 1
typedef struct {
    int32_t x, y;
    int16_t vx, vy;
    uint8_t live;
} Bullet;
typedef struct {
    int16_t x, y;
    uint8_t age;
} Explosion;
extern uint8_t state, paused, lives, aliens[55], alien_count, control_mode, march_frame, wave;
extern uint8_t bunkers[4][6][8];
extern uint16_t score, high_score, ticks, respawn_timer;
extern int16_t ship_x, fleet_x, fleet_y, ufo_x;
extern Bullet player_bullets[3], enemy_bullets[12];
extern Explosion explosions[6];
void game_init(void);
void game_update(uint16_t keys, uint16_t pressed, int16_t mouse_x);
#endif
