/* Native adaptation of phaserjs/examples: games/space invaders. */
#include "game.h"
uint8_t state, paused, lives, aliens[55], alien_count, control_mode, march_frame, wave;
uint8_t bunkers[4][6][8];
uint16_t score, high_score, ticks, respawn_timer;
int16_t ship_x, fleet_x, fleet_y, ufo_x;
Bullet player_bullets[3], enemy_bullets[12];
Explosion explosions[6];
static uint32_t rng;
static uint16_t march_timer, shot_timer, fire_timer, wave_timer, ufo_timer;
static int16_t march_dir, ufo_dir;
static const int16_t centers[4] = { 148, 316, 484, 652 };
static const int16_t alien_column_offsets[11] = { 0, 50, 100, 150, 200, 250, 300, 350, 400, 450, 500 };
static const char* shield[6] = { "01111110", "11111111", "11111111", "11111111", "11100111", "11000011" };

/* Advance the deterministic random-number generator and return its high bits. */
static uint16_t random16(void) {
    rng = rng * 1664525UL + 1013904223UL;
    return rng >> 16;
}

/* Convert signed 8-bit fixed-point coordinates with C's truncation semantics. */
static int16_t fixed_to_pixel(int32_t coordinate) {
    if (coordinate < 0)
        return -(int16_t)((-coordinate) >> 8);
    return (int16_t)(coordinate >> 8);
}

/* Remove all active player and enemy projectiles. */
static void clear_bullets(void) {
    unsigned bullet_index;
    for (bullet_index = 0; bullet_index < 3; bullet_index++)
        player_bullets[bullet_index].live = 0;
    for (bullet_index = 0; bullet_index < 12; bullet_index++)
        enemy_bullets[bullet_index].live = 0;
}

/* Reset the alien fleet, shields, and projectile state for the current wave. */
static void spawn_wave(void) {
    unsigned alien_index, bunker_index, row, column;
    alien_count = 55;
    for (alien_index = 0; alien_index < 55; alien_index++)
        aliens[alien_index] = 1;
    fleet_x = 140;
    fleet_y = 108 + (wave - 1) * 18;
    if (fleet_y > 198)
        fleet_y = 198;
    march_dir = 1;
    march_frame = 0;
    march_timer = 28;
    shot_timer = 55;
    for (bunker_index = 0; bunker_index < 4; bunker_index++)
        for (row = 0; row < 6; row++)
            for (column = 0; column < 8; column++)
                bunkers[bunker_index][row][column] = shield[row][column] == '1';
    clear_bullets();
}

/* Initialize a fresh game while preserving the previous high score. */
void game_init(void) {
    unsigned explosion_index;
    state = TITLE;
    paused = 0;
    lives = 3;
    score = ticks = respawn_timer = fire_timer = 0;
    wave = 1;
    ship_x = 400;
    rng = 1;
    ufo_x = -100;
    ufo_timer = 600 + random16() % 301;
    for (explosion_index = 0; explosion_index < 6; explosion_index++)
        explosions[explosion_index].age = 255;
    spawn_wave();
}

/* Add points and update the persistent high score when it is surpassed. */
static void add_score(unsigned points) {
    score += points;
    if (score > high_score)
        high_score = score;
}

/* Start an explosion in the first available effect slot. */
static void explode(int16_t x, int16_t y) {
    unsigned explosion_index;
    for (explosion_index = 0; explosion_index < 6; explosion_index++)
        if (explosions[explosion_index].age == 255) {
            explosions[explosion_index].x = x;
            explosions[explosion_index].y = y;
            explosions[explosion_index].age = 0;
            return;
        }
}

/* Spawn a projectile at pixel coordinates using 8-bit fixed-point positions. */
static void shot(Bullet* bullets, unsigned bullet_count, int16_t x, int16_t y, int16_t velocity_y) {
    unsigned bullet_index;
    for (bullet_index = 0; bullet_index < bullet_count; bullet_index++)
        if (!bullets[bullet_index].live) {
            bullets[bullet_index].live = 1;
            bullets[bullet_index].x = (int32_t)x << 8;
            bullets[bullet_index].y = (int32_t)y << 8;
            bullets[bullet_index].vx = 0;
            bullets[bullet_index].vy = velocity_y;
            return;
        }
}

/* Erase and report a shield cell hit at the given game-space position. */
static int shield_hit(int16_t x, int16_t y) {
    unsigned bunker_index;
    int16_t column, row;
    for (bunker_index = 0; bunker_index < 4; bunker_index++) {
        if (x < centers[bunker_index] - 32 || x >= centers[bunker_index] + 32 || y < 452 || y >= 500)
            continue;
        column = (x - (centers[bunker_index] - 32)) >> 3;
        row = (y - 452) >> 3;
        if (bunkers[bunker_index][row][column]) {
            bunkers[bunker_index][row][column] = 0;
            return 1;
        }
    }
    return 0;
}

/* Advance one simulation tick, processing controls, movement, and collisions. */
void game_update(uint16_t keys, uint16_t pressed, int16_t mouse_x) {
    unsigned alien_index, alien_column, effect_index, bullet_index, target_alien_index, target_column, target_row, delay;
    int16_t alien_column_offset, alien_row_offset;
    int16_t x, y, alien_x, alien_y;
    int reached_edge = 0, should_fire = 0;
    if (pressed & 64)
        control_mode = MOUSE_MODE;
    if (pressed & 128)
        control_mode = KEYBOARD_MODE;
    if (state == TITLE) {
        if (pressed & 16) {
            game_init();
            state = PLAY;
        }
        return;
    }
    if (state == END) {
        if (pressed & 16)
            state = TITLE;
        return;
    }
    if (paused)
        return;
    ++ticks;
    for (effect_index = 0; effect_index < 6; effect_index++)
        if (explosions[effect_index].age != 255 && ++explosions[effect_index].age >= 6)
            explosions[effect_index].age = 255;
    if (state == WAVE_CLEAR) {
        if (wave_timer && !--wave_timer) {
            spawn_wave();
            state = PLAY;
        }
        return;
    }
    if (respawn_timer) {
        if (!--respawn_timer) {
            if (!lives) {
                state = END;
                return;
            }
            ship_x = 400;
        }
        return;
    }
    if (control_mode == MOUSE_MODE) {
        int16_t target = (int32_t)mouse_x * 5 / 4;
        if (ship_x < target - 6)
            ship_x += 6;
        else if (ship_x > target + 6)
            ship_x -= 6;
        should_fire = (pressed & 256) != 0;
    } else {
        if (keys & 4)
            ship_x -= 6;
        else if (keys & 8)
            ship_x += 6;
        should_fire = (keys & 16) || (pressed & 16);
    }
    if (ship_x < 22)
        ship_x = 22;
    if (ship_x > 778)
        ship_x = 778;
    if (fire_timer)
        --fire_timer;
    if (should_fire && !fire_timer) {
        shot(player_bullets, 3, ship_x, 516, -2765);
        fire_timer = 13;
    }
    if (march_timer)
        --march_timer;
    if (!march_timer) {
        alien_column = 0;
        alien_column_offset = 0;
        for (alien_index = 0; alien_index < 55; alien_index++) {
            if (aliens[alien_index]) {
                x = fleet_x + alien_column_offset + 12 * march_dir;
                if (x < 36 || x > 764)
                    reached_edge = 1;
            }
            if (++alien_column == 11) {
                alien_column = 0;
                alien_column_offset = 0;
            } else
                alien_column_offset += 50;
        }
        if (reached_edge) {
            fleet_y += 22;
            march_dir = -march_dir;
        } else
            fleet_x += 12 * march_dir;
        march_frame ^= 1;
        alien_column = 0;
        alien_column_offset = 0;
        alien_row_offset = 0;
        for (alien_index = 0; alien_index < 55; alien_index++) {
            if (aliens[alien_index]) {
                alien_x = fleet_x + alien_column_offset;
                alien_y = fleet_y + alien_row_offset;
                if (alien_y >= 512) {
                    state = END;
                    return;
                }
                for (y = alien_y - 16; y <= alien_y + 16; y += 8)
                    for (x = alien_x - 20; x <= alien_x + 20; x += 8)
                        shield_hit(x, y);
            }
            if (++alien_column == 11) {
                alien_column = 0;
                alien_column_offset = 0;
                alien_row_offset += 38;
            } else
                alien_column_offset += 50;
        }
        delay = wave >= 7 ? 340 : 640 - (wave - 1) * 55;
        march_timer = (70 + ((alien_count - 1) * delay) / 54 + 19) / 20;
    }
    if (shot_timer)
        --shot_timer;
    if (!shot_timer) {
        target_column = random16() % 11;
        target_alien_index = 44;
        alien_row_offset = 152;
        for (target_row = 5; target_row; target_row--) {
            if (aliens[target_alien_index + target_column]) {
                shot(enemy_bullets, 12, fleet_x + alien_column_offsets[target_column], fleet_y + alien_row_offset + 18, (wave < 7 ? 240 + (wave - 1) * 20 : 360) * 256L / 50);
                break;
            }
            target_alien_index -= 11;
            alien_row_offset -= 38;
        }
        delay = wave >= 7 ? 420 : 950 - (wave - 1) * 90;
        shot_timer = (delay + random16() % 551) / 20;
    }
    if (ufo_timer)
        --ufo_timer;
    if (ufo_x >= -70 && ufo_x <= 870)
        ufo_x += ufo_dir * 3;
    else if (!ufo_timer) {
        ufo_dir = (random16() & 1) ? 1 : -1;
        ufo_x = ufo_dir > 0 ? -40 : 840;
        ufo_timer = 800 + random16() % 401;
    }
    for (bullet_index = 0; bullet_index < 3; bullet_index++)
        if (player_bullets[bullet_index].live) {
            Bullet* bullet = &player_bullets[bullet_index];
            bullet->y += bullet->vy;
            x = fixed_to_pixel(bullet->x);
            y = fixed_to_pixel(bullet->y);
            if (y < 32) {
                bullet->live = 0;
                continue;
            }
            if (shield_hit(x, y)) {
                bullet->live = 0;
                continue;
            }
            if (ufo_x >= -70 && ufo_x <= 870 && x >= ufo_x - 28 && x <= ufo_x + 28 && y >= 52 && y <= 80) {
                static const unsigned bonus[4] = { 50, 100, 150, 300 };
                add_score(bonus[random16() & 3]);
                explode(ufo_x, 68);
                ufo_x = -100;
                bullet->live = 0;
                continue;
            }
            alien_column = 0;
            alien_column_offset = 0;
            alien_row_offset = 0;
            for (target_alien_index = 0; target_alien_index < 55; target_alien_index++) {
                if (aliens[target_alien_index]) {
                    alien_x = fleet_x + alien_column_offset;
                    alien_y = fleet_y + alien_row_offset;
                    if (x >= alien_x - 19 && x <= alien_x + 19 && y >= alien_y - 17 && y <= alien_y + 17) {
                        aliens[target_alien_index] = 0;
                        --alien_count;
                        bullet->live = 0;
                        add_score(target_alien_index < 11 ? 30 : target_alien_index < 33 ? 20
                                                       : 10);
                        explode(alien_x, alien_y);
                        break;
                    }
                }
                if (++alien_column == 11) {
                    alien_column = 0;
                    alien_column_offset = 0;
                    alien_row_offset += 38;
                } else
                    alien_column_offset += 50;
            }
        }
    for (bullet_index = 0; bullet_index < 12; bullet_index++)
        if (enemy_bullets[bullet_index].live) {
            Bullet* bullet = &enemy_bullets[bullet_index];
            bullet->y += bullet->vy;
            x = fixed_to_pixel(bullet->x);
            y = fixed_to_pixel(bullet->y);
            if (y > 560) {
                bullet->live = 0;
                continue;
            }
            if (shield_hit(x, y)) {
                bullet->live = 0;
                continue;
            }
            if (x >= ship_x - 22 && x <= ship_x + 22 && y >= 524 && y <= 548) {
                bullet->live = 0;
                --lives;
                respawn_timer = 45;
                clear_bullets();
                break;
            }
        }
    if (!alien_count) {
        ++wave;
        state = WAVE_CLEAR;
        wave_timer = 75;
        clear_bullets();
    }
}
