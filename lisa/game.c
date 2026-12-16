/* Native adaptation of phaserjs/examples: games/space invaders. */
#include "game.h"
uint8_t state, paused, lives, aliens[55], alien_count, control_mode, march_frame, wave;
uint8_t bunkers[4][6][8];
uint16_t score, high_score, ticks, respawn_timer;
int16_t ship_x, fleet_x, fleet_y, ufo_x;
Bullet player_bullets[3], enemy_bullets[12];
Explosion explosions[6];
static uint32_t rng;
static uint16_t ship_move_remainder;
static int16_t ship_move_direction;
static uint8_t fleet_move_phase, ufo_move_remainder;
static int16_t ufo_move_direction;
static uint16_t march_timer, shot_timer, fire_timer, wave_timer, ufo_timer;
static int16_t march_dir, ufo_dir;
static const int16_t bunker_lefts[4] = { 92, 227, 361, 496 };
static const int8_t bunker_column_offsets[9] = { 0, 6, 12, 18, 24, 30, 36, 42, 48 };
static const int16_t alien_column_offsets[11] = { 0, 40, 80, 120, 160, 200, 240, 280, 320, 360, 400 };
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
    fleet_x = 112;
    fleet_y = 57 + (wave - 1) * 10;
    if (fleet_y > 105)
        fleet_y = 105;
    march_dir = 1;
    fleet_move_phase = 0;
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
    ship_x = 320;
    ship_move_remainder = 0;
    ship_move_direction = 0;
    rng = 1;
    ufo_x = -80;
    ufo_move_remainder = 0;
    ufo_move_direction = 0;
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
        if (x < bunker_lefts[bunker_index] || x >= bunker_lefts[bunker_index] + 48 || y < 241 || y >= 265)
            continue;
        column = 0;
        while (column < 8 && x >= bunker_lefts[bunker_index] + bunker_column_offsets[column + 1])
            ++column;
        row = (y - 241) >> 2;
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
    int16_t x, y, alien_x, alien_y, ship_direction, ship_distance;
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
            ship_x = 320;
        }
        return;
    }
    if (control_mode == MOUSE_MODE) {
        ship_move_remainder = 0;
        ship_move_direction = 0;
        int16_t target = mouse_x;
        if (ship_x < target - 5)
            ship_x += 5;
        else if (ship_x > target + 5)
            ship_x -= 5;
        should_fire = (pressed & 256) != 0;
    } else {
        ship_direction = (keys & 4) ? -1 : (keys & 8) ? 1 : 0;
        if (!ship_direction) {
            ship_move_remainder = 0;
            ship_move_direction = 0;
        } else if (keys & 32) {
            ship_move_remainder = 0;
            ship_move_direction = ship_direction;
            ship_x += ship_direction;
        } else {
            if (ship_direction != ship_move_direction) {
                ship_move_remainder = 0;
                ship_move_direction = ship_direction;
            }
            ship_move_remainder += 248;
            ship_distance = ship_move_remainder / 50;
            ship_move_remainder %= 50;
            if (ship_direction < 0)
                ship_x -= ship_distance;
            else
                ship_x += ship_distance;
        }
        should_fire = (keys & 16) || (pressed & 16);
    }
    if (ship_x < 18)
        ship_x = 18;
    if (ship_x > 622)
        ship_x = 622;
    if (fire_timer)
        --fire_timer;
    if (should_fire && !fire_timer) {
        shot(player_bullets, 3, ship_x, 275, -1475);
        fire_timer = 13;
    }
    if (march_timer)
        --march_timer;
    if (!march_timer) {
        alien_column = 0;
        alien_column_offset = 0;
        for (alien_index = 0; alien_index < 55; alien_index++) {
            if (aliens[alien_index]) {
                x = fleet_x + alien_column_offset;
                if (march_dir < 0)
                    x -= 10;
                else
                    x += 10;
                if (x < 29 || x > 611)
                    reached_edge = 1;
            }
            if (++alien_column == 11) {
                alien_column = 0;
                alien_column_offset = 0;
            } else
                alien_column_offset += 40;
        }
        if (reached_edge) {
            fleet_y += 12;
            march_dir = -march_dir;
        } else {
            int16_t fleet_step = fleet_move_phase < 2 ? 9 : 10;
            if (march_dir < 0)
                fleet_x -= fleet_step;
            else
                fleet_x += fleet_step;
            if (++fleet_move_phase == 5)
                fleet_move_phase = 0;
        }
        march_frame ^= 1;
        alien_column = 0;
        alien_column_offset = 0;
        alien_row_offset = 0;
        for (alien_index = 0; alien_index < 55; alien_index++) {
            if (aliens[alien_index]) {
                alien_x = fleet_x + alien_column_offset;
                alien_y = fleet_y + alien_row_offset;
                if (alien_y >= 273) {
                    state = END;
                    return;
                }
                for (y = alien_y - 8; y <= alien_y + 8; y += 4)
                    for (x = alien_x - 16; x <= alien_x + 16; x += 6)
                        shield_hit(x, y);
            }
            if (++alien_column == 11) {
                alien_column = 0;
                alien_column_offset = 0;
                alien_row_offset += 20;
            } else
                alien_column_offset += 40;
        }
        delay = wave >= 7 ? 340 : 640 - (wave - 1) * 55;
        march_timer = (70 + ((alien_count - 1) * delay) / 54 + 19) / 20;
    }
    if (shot_timer)
        --shot_timer;
    if (!shot_timer) {
        target_column = random16() % 11;
        target_alien_index = 44;
        alien_row_offset = 81;
        for (target_row = 5; target_row; target_row--) {
            if (aliens[target_alien_index + target_column]) {
                shot(enemy_bullets, 12, fleet_x + alien_column_offsets[target_column], fleet_y + alien_row_offset + 10, (wave < 7 ? 128 + (wave - 1) * 11 : 192) * 256L / 50);
                break;
            }
            target_alien_index -= 11;
            alien_row_offset -= 20;
        }
        delay = wave >= 7 ? 420 : 950 - (wave - 1) * 90;
        shot_timer = (delay + random16() % 551) / 20;
    }
    if (ufo_timer)
        --ufo_timer;
    if (ufo_x >= -56 && ufo_x <= 696) {
        int16_t ufo_step;
        if (ufo_move_direction != ufo_dir) {
            ufo_move_direction = ufo_dir;
            ufo_move_remainder = 0;
        }
        ufo_move_remainder += 12;
        ufo_step = ufo_move_remainder / 5;
        ufo_move_remainder %= 5;
        if (ufo_dir < 0)
            ufo_x -= ufo_step;
        else
            ufo_x += ufo_step;
    }
    else if (!ufo_timer) {
        ufo_dir = (random16() & 1) ? 1 : -1;
        ufo_x = ufo_dir > 0 ? -32 : 672;
        ufo_timer = 800 + random16() % 401;
        ufo_move_direction = ufo_dir;
        ufo_move_remainder = 0;
    }
    for (bullet_index = 0; bullet_index < 3; bullet_index++)
        if (player_bullets[bullet_index].live) {
            Bullet* bullet = &player_bullets[bullet_index];
            bullet->y += bullet->vy;
            x = fixed_to_pixel(bullet->x);
            y = fixed_to_pixel(bullet->y);
            if (y < 17) {
                bullet->live = 0;
                continue;
            }
            if (shield_hit(x, y)) {
                bullet->live = 0;
                continue;
            }
            if (ufo_x >= -56 && ufo_x <= 696 && x >= ufo_x - 22 && x <= ufo_x + 22 && y >= 28 && y <= 43) {
                static const unsigned bonus[4] = { 50, 100, 150, 300 };
                add_score(bonus[random16() & 3]);
                explode(ufo_x, 36);
                ufo_x = -80;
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
                    if (x >= alien_x - 15 && x <= alien_x + 15 && y >= alien_y - 9 && y <= alien_y + 9) {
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
                    alien_row_offset += 20;
                } else
                    alien_column_offset += 40;
            }
        }
    for (bullet_index = 0; bullet_index < 12; bullet_index++)
        if (enemy_bullets[bullet_index].live) {
            Bullet* bullet = &enemy_bullets[bullet_index];
            bullet->y += bullet->vy;
            x = fixed_to_pixel(bullet->x);
            y = fixed_to_pixel(bullet->y);
            if (y > 299) {
                bullet->live = 0;
                continue;
            }
            if (shield_hit(x, y)) {
                bullet->live = 0;
                continue;
            }
            if (x >= ship_x - 18 && x <= ship_x + 18 && y >= 280 && y <= 292) {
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
