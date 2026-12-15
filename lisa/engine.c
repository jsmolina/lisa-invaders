#include <stdint.h>
#include "art.h"
#include "font.h"
#include "game.h"
#include "packet.h"
/* Retained objects and 8x8 dirty tiles. No full-scene cache invalidation. */
static uint8_t bitmap[32760] __attribute__((aligned(2)));
typedef struct {
    const uint8_t* art;
    int16_t x, y, width, height;
    uint8_t row_bytes, kind, tile_left, tile_top, tile_right, tile_bottom;
} Object;
static Object objects[512], previous[512];
static unsigned draw_slot;
static uint16_t dirty_tiles[40][80], dirty_generation;
static uint8_t row_left[40], row_right[40];
static int dirty_left, dirty_top, dirty_right, dirty_bottom;
#define SCALE_COORD_MIN (-1024)
#define SCALE_COORD_MAX 2048
#define SCALE_COORD_COUNT (SCALE_COORD_MAX - SCALE_COORD_MIN + 1)
static int16_t scaled_x[SCALE_COORD_COUNT], scaled_y[SCALE_COORD_COUNT];
static uint8_t scale_tables_initialized;
/* Add a sprite to the retained draw list at the current object slot. */
static void sprite(const uint8_t* image, int width, int height, int row_bytes, int x, int y) {
    Object* object = &objects[draw_slot++];
    object->art = image;
    object->x = x;
    object->y = y;
    object->width = width;
    object->height = height;
    object->row_bytes = row_bytes;
    object->kind = 1;
}

/* Add a filled rectangle using exclusive right and bottom coordinates. */
static void rect(int left, int top, int right, int bottom) {
    Object* object = &objects[draw_slot++];
    object->art = 0;
    object->x = left;
    object->y = top;
    object->width = right - left;
    object->height = bottom - top;
    object->row_bytes = 0;
    object->kind = 2;
}

/* Add a one-pixel rectangle to the draw list. */
static void pixel(int x, int y) { rect(x, y, x + 1, y + 1); }

/* Add uppercase 8x8 glyph sprites for a null-terminated string. */
static void text(int x, int y, const char* string) {
    uint8_t character;
    while ((character = *string++)) {
        if (character >= 'a' && character <= 'z')
            character -= 32;
        if (character >= 32 && character <= 90)
            sprite(font[character - 32], 8, 8, 1, x, y);
        x += 8;
    }
}

/* Add the decimal representation of an unsigned value to the draw list. */
static void number(int x, int y, unsigned value) {
    char digits[6];
    int digit_count = 0, digit_index;
    do {
        digits[digit_count++] = '0' + value % 10;
        value /= 10;
    } while (value);
    digits[digit_count] = 0;
    for (digit_index = 0; digit_index < (digit_count >> 1); digit_index++) {
        char temporary = digits[digit_index];
        digits[digit_index] = digits[digit_count - digit_index - 1];
        digits[digit_count - digit_index - 1] = temporary;
    }
    text(x, y, digits);
}

/* Clip an object's pixel bounds to the screen and return its tile bounds. */
static int bounds(const Object* object, int* left, int* top, int* right, int* bottom) {
    int x = object->x, y = object->y;
    int clipped_right = x + object->width, clipped_bottom = y + object->height;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (clipped_right > 640)
        clipped_right = 640;
    if (clipped_bottom > 320)
        clipped_bottom = 320;
    if (x >= clipped_right || y >= clipped_bottom)
        return 0;
    *left = x >> 3;
    *right = (clipped_right + 7) >> 3;
    *top = y >> 3;
    *bottom = (clipped_bottom + 7) >> 3;
    return 1;
}

/* Cache the screen-clipped tile bounds on an object before rendering. */
static void prepare(Object* object) {
    int left = 0, top = 0, right = 0, bottom = 0;
    if (object->kind)
        bounds(object, &left, &top, &right, &bottom);
    object->tile_left = left;
    object->tile_top = top;
    object->tile_right = right;
    object->tile_bottom = bottom;
}

/* Mark an object's tile region as dirty for the current render generation. */
static void damage(const Object* object) {
    int tile_x, tile_y;
    if (!object->kind || object->tile_left >= object->tile_right)
        return;
    if (dirty_left > object->tile_left)
        dirty_left = object->tile_left;
    if (dirty_top > object->tile_top)
        dirty_top = object->tile_top;
    if (dirty_right < object->tile_right)
        dirty_right = object->tile_right;
    if (dirty_bottom < object->tile_bottom)
        dirty_bottom = object->tile_bottom;
    for (tile_y = object->tile_top; tile_y < object->tile_bottom; tile_y++) {
        if (row_left[tile_y] > object->tile_left)
            row_left[tile_y] = object->tile_left;
        if (row_right[tile_y] < object->tile_right)
            row_right[tile_y] = object->tile_right;
        for (tile_x = object->tile_left; tile_x < object->tile_right; tile_x++)
            dirty_tiles[tile_y][tile_x] = dirty_generation;
    }
}

/* Draw an object only where it intersects the current dirty tile region. */
static __attribute__((noinline)) void draw(const Object* object) {
    int tile_left, tile_top, tile_right, tile_bottom;
    int tile_x, tile_y, row_index, sprite_column, byte_offset, bit_shift;
    uint8_t pixel_mask, *bitmap_row;
    const uint8_t* image_row;
    if (!object->kind)
        return;
    tile_left = object->tile_left;
    tile_top = object->tile_top;
    tile_right = object->tile_right;
    tile_bottom = object->tile_bottom;
    if (tile_left >= tile_right || tile_left >= dirty_right || tile_right <= dirty_left || tile_top >= dirty_bottom || tile_bottom <= dirty_top)
        return;
    for (tile_y = tile_top; tile_y < tile_bottom; tile_y++)
        for (tile_x = tile_left; tile_x < tile_right; tile_x++)
            if (dirty_tiles[tile_y][tile_x] == dirty_generation)
                goto needed;
    return;
needed:
    if (object->kind == 2) {
        for (tile_y = object->y; tile_y < object->y + object->height; tile_y++) {
            if (tile_y < 0 || tile_y >= 320)
                continue;
            bitmap_row = bitmap + tile_y * 90;
            for (tile_x = tile_left; tile_x < tile_right; tile_x++) {
                int tile_pixel_x = tile_x << 3;
                int mask_left = object->x > tile_pixel_x ? object->x - tile_pixel_x : 0;
                int mask_right = object->x + object->width < tile_pixel_x + 8
                                     ? object->x + object->width - tile_pixel_x
                                     : 8;
                bitmap_row[tile_x] &= ~((255 >> mask_left) & (255 << (8 - mask_right)));
            }
        }
        return;
    }
    byte_offset = object->x >> 3;
    bit_shift = object->x & 7;
    image_row = object->art;
    if (object->width <= 24 && object->x >= 0 && object->x + object->width <= 640 && object->y >= 0 && object->y + object->height <= 320) {
        bitmap_row = bitmap + object->y * 90 + byte_offset;
        for (row_index = 0; row_index < object->height; row_index++, image_row += object->row_bytes, bitmap_row += 90) {
            uint32_t mask = (uint32_t)image_row[0] << 24;
            if (object->row_bytes > 1)
                mask |= (uint32_t)image_row[1] << 16;
            if (object->row_bytes > 2)
                mask |= (uint32_t)image_row[2] << 8;
            mask >>= bit_shift;
            if (!(byte_offset & 1))
                *(uint32_t*)bitmap_row &= ~mask;
            else {
                bitmap_row[0] &= ~(mask >> 24);
                *(uint16_t*)(bitmap_row + 1) &= ~(mask >> 8);
                bitmap_row[3] &= ~mask;
            }
        }
        return;
    }

    for (tile_y = object->y; tile_y < object->y + object->height; tile_y++, image_row += object->row_bytes) {
        if (tile_y < 0 || tile_y >= 320)
            continue;
        bitmap_row = bitmap + tile_y * 90;
        for (sprite_column = 0; sprite_column < object->row_bytes; sprite_column++) {
            pixel_mask = image_row[sprite_column];
            if (sprite_column == object->row_bytes - 1 && (object->width & 7))
                pixel_mask &= 255 << (8 - (object->width & 7));
            tile_x = byte_offset + sprite_column;
            if (tile_x >= 0 && tile_x < 80)
                bitmap_row[tile_x] &= ~(pixel_mask >> bit_shift);
            if (bit_shift && tile_x + 1 >= 0 && tile_x + 1 < 80)
                bitmap_row[tile_x + 1] &= ~(pixel_mask << (8 - bit_shift));
        }
    }
}

/* Convert signed 8-bit fixed-point positions using C's truncation semantics. */
static int fixed_to_pixel(int32_t coordinate) {
    if (coordinate < 0)
        return -(int)((-coordinate) >> 8);
    return (int)(coordinate >> 8);
}

/* Precompute the game's-to-screen coordinate ratios once for common positions. */
static void initialize_scale_tables(void) {
    int coordinate;
    if (scale_tables_initialized)
        return;
    for (coordinate = SCALE_COORD_MIN; coordinate <= SCALE_COORD_MAX; coordinate++) {
        scaled_x[coordinate - SCALE_COORD_MIN] = coordinate * 4 / 5;
        scaled_y[coordinate - SCALE_COORD_MIN] = coordinate * 8 / 15;
    }
    scale_tables_initialized = 1;
}

/* Scale a game-space x coordinate, preserving C's truncation for table misses. */
static int scale_game_x(int coordinate) {
    if (coordinate >= SCALE_COORD_MIN && coordinate <= SCALE_COORD_MAX)
        return scaled_x[coordinate - SCALE_COORD_MIN];
    return coordinate * 4 / 5;
}

/* Scale a game-space y coordinate, preserving C's truncation for table misses. */
static int scale_game_y(int coordinate) {
    if (coordinate >= SCALE_COORD_MIN && coordinate <= SCALE_COORD_MAX)
        return scaled_y[coordinate - SCALE_COORD_MIN];
    return coordinate * 8 / 15;
}

/* Rebuild changed objects, redraw damaged tiles, and return update rectangles. */
static __attribute__((noinline)) void render(LosPacket* packet, int full_redraw) {
    int tile_x, tile_y, left, right;
    unsigned object_index;
    LosRect* previous_rect = 0;
    static uint16_t old_state = 65535, old_score, old_high;
    static uint8_t old_wave, old_lives, old_aliens[55], old_bunkers[192];
    static unsigned fleet_cursor = 55;
    static unsigned fleet_column, fleet_row;
    static unsigned fleet_column_offset, fleet_row_offset;
    initialize_scale_tables();
    int scene_changed = full_redraw || state != old_state;
    if (scene_changed)
        for (object_index = 0; object_index < 512; object_index++)
            objects[object_index].kind = 0;
    for (object_index = 0; object_index < 55; object_index++)
        if (old_aliens[object_index] != aliens[object_index]) {
            old_aliens[object_index] = aliens[object_index];
            if (!aliens[object_index])
                objects[128 + object_index].kind = 0;
        }
    draw_slot = 0;
    if (state == TITLE) {
        text(264, 44, "SPACE INVADERS");
        sprite(art_squid, 16, 16, 2, 248, 78);
        sprite(art_crab, 22, 16, 3, 308, 78);
        sprite(art_saucer, 24, 16, 3, 368, 78);
        text(264, 110, "Author: JORDI");
        text(184, 128, "forked from: phaserjs/examples");
        rect(184, 176, 313, 177);
        rect(184, 202, 313, 203);
        rect(184, 176, 185, 203);
        rect(312, 176, 313, 203);
        rect(336, 176, 465, 177);
        rect(336, 202, 465, 203);
        rect(336, 176, 337, 203);
        rect(464, 176, 465, 203);
        text(216, 186, "M MOUSE");
        text(360, 186, "K KEYBOARD");
        if (control_mode == MOUSE_MODE) {
            text(224, 210, "SELECTED");
            text(208, 238, "MOVE MOUSE - CLICK TO FIRE");
        } else {
            text(368, 210, "SELECTED");
            text(208, 238, "ARROWS / J L - SPACE FIRES");
        }
        text(240, 270, "PRESS SPACE TO START");
    } else {
        if (scene_changed || score != old_score || high_score != old_high || wave != old_wave) {
            for (object_index = 0; object_index < 64; object_index++)
                objects[object_index].kind = 0;
            draw_slot = 0;
            text(16, 8, "SCORE");
            number(64, 8, score);
            text(280, 8, "HI");
            number(312, 8, high_score);
            text(552, 8, "WAVE");
            number(600, 8, wave);
        }
        if (scene_changed) {
            draw_slot = 64;
            {
                /* Each step is smaller than its range, so one subtraction wraps it. */
                int star_x = 31, star_y = 0;
                for (object_index = 0; object_index < 60; object_index++) {
                    pixel(16 + star_x, 26 + star_y);
                    star_x += 137;
                    if (star_x >= 608)
                        star_x -= 608;
                    star_y += 71;
                    if (star_y >= 268)
                        star_y -= 268;
                }
            }
        }
        if (scene_changed || fleet_cursor >= 55) {
            fleet_cursor = 0;
            fleet_column = 0;
            fleet_row = 0;
            fleet_column_offset = 0;
            fleet_row_offset = 0;
        }
        {
            unsigned updated_count = 0, scanned_count = 0;
            unsigned update_limit = scene_changed ? 55 : 5;
            int fleet_pixel_x = scale_game_x(fleet_x);
            while (scanned_count++ < 55 && updated_count < update_limit) {
                unsigned alien_row = fleet_row;
                unsigned alien_column_offset = fleet_column_offset;
                unsigned alien_row_offset = fleet_row_offset;
                unsigned alien_index = fleet_cursor++;
                if (++fleet_column >= 11) {
                    fleet_column = 0;
                    fleet_column_offset = 0;
                    if (++fleet_row >= 5) {
                        fleet_row = 0;
                        fleet_row_offset = 0;
                    } else
                        fleet_row_offset += 38;
                } else {
                    fleet_column_offset += 40;
                }
                if (fleet_cursor >= 55)
                    fleet_cursor = 0;
                if (aliens[alien_index]) {
                    int sprite_width = alien_row == 0 ? 16 : alien_row < 3 ? 22
                                                                           : 24;
                    int sprite_row_bytes = (sprite_width + 7) >> 3;
                    const uint8_t* alien_art = alien_row == 0 ? art_squid : alien_row < 3 ? art_crab
                                                                        : art_saucer;
                    draw_slot = 128 + alien_index;
                    sprite(alien_art + (march_frame * sprite_row_bytes << 4), sprite_width, 16, sprite_row_bytes, fleet_pixel_x + alien_column_offset - (sprite_width >> 1), scale_game_y(fleet_y + alien_row_offset) - 8);
                    updated_count++;
                }
            }
        }
        {
            static const int centers[4] = { 148, 316, 484, 652 };
            unsigned bunker_index, bunker_row, bunker_column, bunker_offset = 0;
            for (bunker_index = 0; bunker_index < 4; bunker_index++)
                for (bunker_row = 0; bunker_row < 6; bunker_row++)
                    for (bunker_column = 0; bunker_column < 8; bunker_column++, bunker_offset++)
                        if (scene_changed || old_bunkers[bunker_offset] != bunkers[bunker_index][bunker_row][bunker_column]) {
                            old_bunkers[bunker_offset] = bunkers[bunker_index][bunker_row][bunker_column];
                            objects[192 + bunker_offset].kind = 0;
                            if (!bunkers[bunker_index][bunker_row][bunker_column])
                                continue;
                            draw_slot = 192 + bunker_offset;
                            int left = scale_game_x(centers[bunker_index] - 32 + (bunker_column << 3));
                            int right = scale_game_x(centers[bunker_index] - 24 + (bunker_column << 3));
                            int top = scale_game_y(452 + (bunker_row << 3));
                            int bottom = scale_game_y(460 + (bunker_row << 3));
                            rect(left, top, right, bottom);
                        }
        }
        if (scene_changed) {
            draw_slot = 384;
            rect(16, 301, 624, 302);
        }
        if (scene_changed || lives != old_lives) {
            for (object_index = 385; object_index < 388; object_index++)
                objects[object_index].kind = 0;
            for (object_index = 0; object_index < lives; object_index++) {
                draw_slot = 385 + object_index;
                sprite(art_life, 13, 8, 2, 26 + object_index * 30, 308);
            }
        }
    }

    /* Stable slots also retire objects when a shot or temporary message ends. */
    for (object_index = 400; object_index < 512; object_index++)
        objects[object_index].kind = 0;
    if (state != TITLE) {
        draw_slot = 400;
        if (respawn_timer)
            sprite(art_death, 30, 16, 4, scale_game_x(ship_x) - 15, 278);
        else
            sprite(art_ship, 26, 16, 4, scale_game_x(ship_x) - 13, 278);
        for (object_index = 0; object_index < 3; object_index++)
            if (player_bullets[object_index].live) {
                draw_slot = 404 + object_index;
                sprite(art_shot, 2, 12, 1, scale_game_x(fixed_to_pixel(player_bullets[object_index].x)) - 1, scale_game_y(fixed_to_pixel(player_bullets[object_index].y)) - 6);
            }
        for (object_index = 0; object_index < 12; object_index++)
            if (enemy_bullets[object_index].live) {
                draw_slot = 408 + object_index;
                sprite(art_enemy_shot, 12, 14, 2, scale_game_x(fixed_to_pixel(enemy_bullets[object_index].x)) - 6, scale_game_y(fixed_to_pixel(enemy_bullets[object_index].y)) - 7);
            }
        for (object_index = 0; object_index < 6; object_index++)
            if (explosions[object_index].age != 255) {
                draw_slot = 424 + object_index;
                sprite(art_explosion, 26, 16, 4, scale_game_x(explosions[object_index].x) - 13, scale_game_y(explosions[object_index].y) - 8);
            }
        if (ufo_x >= -70 && ufo_x <= 870) {
            draw_slot = 431;
            sprite(art_ufo, 48, 21, 6, scale_game_x(ufo_x) - 24, 26);
        }
        if (paused) {
            draw_slot = 440;
            text(292, 168, "PAUSED");
        }
        if (state == END) {
            draw_slot = 450;
            text(280, 180, "GAME OVER");
            text(224, 200, "SPACE OR CLICK FOR MENU");
        }
        if (state == WAVE_CLEAR) {
            draw_slot = 480;
            text(280, 180, "NEXT WAVE");
            number(368, 180, wave);
        }
    }
    old_state = state;
    old_score = score;
    old_high = high_score;
    old_wave = wave;
    old_lives = lives;
    dirty_left = full_redraw ? 0 : 80;
    dirty_right = full_redraw ? 80 : 0;
    dirty_top = full_redraw ? 0 : 40;
    dirty_bottom = full_redraw ? 40 : 0;
    if (++dirty_generation == 0) {
        for (tile_y = 0; tile_y < 40; tile_y++)
            for (tile_x = 0; tile_x < 80; tile_x++)
                dirty_tiles[tile_y][tile_x] = 0;
        dirty_generation = 1;
    }
    for (tile_y = 0; tile_y < 40; tile_y++) {
        row_left[tile_y] = full_redraw ? 0 : 80;
        row_right[tile_y] = full_redraw ? 80 : 0;
        if (full_redraw)
            for (tile_x = 0; tile_x < 80; tile_x++)
                dirty_tiles[tile_y][tile_x] = dirty_generation;
    }
    for (object_index = 0; object_index < 512; object_index++) {
        Object* current_object = &objects[object_index];
        Object* previous_object = &previous[object_index];
        if (current_object->kind != previous_object->kind || (current_object->kind && (current_object->art != previous_object->art || current_object->x != previous_object->x || current_object->y != previous_object->y || current_object->width != previous_object->width || current_object->height != previous_object->height))) {
            prepare(current_object);
            damage(current_object);
            damage(previous_object);
            *previous_object = *current_object;
        }
    }
    for (tile_y = dirty_top; tile_y < dirty_bottom; tile_y++) {
        uint8_t* bitmap_line = bitmap + tile_y * 720;
        for (tile_x = row_left[tile_y]; tile_x < row_right[tile_y]; tile_x++)
            if (dirty_tiles[tile_y][tile_x] == dirty_generation) {
                uint8_t* tile_row = bitmap_line + tile_x;
                tile_row[0] = 255;
                tile_row[90] = 255;
                tile_row[180] = 255;
                tile_row[270] = 255;
                tile_row[360] = 255;
                tile_row[450] = 255;
                tile_row[540] = 255;
                tile_row[630] = 255;
            }
    }
    for (object_index = 0; object_index < 512; object_index++) {
        Object* object = &objects[object_index];
        if (object->kind && object->tile_left < dirty_right && object->tile_right > dirty_left && object->tile_top < dirty_bottom && object->tile_bottom > dirty_top)
            draw(object);
    }
    packet->count = 0;
    for (tile_y = dirty_top; tile_y < dirty_bottom; tile_y++) {
        left = row_left[tile_y];
        right = row_right[tile_y];
        if (left >= right)
            continue;
        if (previous_rect && previous_rect->bottom == (tile_y << 3) && previous_rect->left == (left << 3) && previous_rect->right == (right << 3))
            previous_rect->bottom += 8;
        else {
            previous_rect = &packet->rects[packet->count++];
            previous_rect->top = tile_y << 3;
            previous_rect->bottom = (tile_y << 3) + 8;
            previous_rect->left = left << 3;
            previous_rect->right = right << 3;
        }
    }
}
static uint16_t pending_pressed;
/* Handle a host packet, advance simulation ticks, and render its framebuffer. */
__attribute__((section(".entry"))) void los_entry(LosPacket* packet) {
    unsigned tick_index;
    uint8_t before = state;
    int full_redraw = packet->command == 0, mode_changed = 0;
    packet->cue = 0;
    if (!full_redraw && (state == TITLE || state == END) && !packet->pressed && !packet->pause && !pending_pressed) {
        packet->count = 0;
        packet->state = state;
        packet->is_paused = paused;
        return;
    }
    if (full_redraw) {
        pending_pressed = 0;
        game_init();
    } else if (packet->command >= 16 && packet->command <= 24) {
        if (packet->pressed & 64) {
            control_mode = MOUSE_MODE;
            mode_changed = 1;
        }
        if (packet->pressed & 128) {
            control_mode = KEYBOARD_MODE;
            mode_changed = 1;
        }
        if (state == TITLE && (packet->pressed & 256) && packet->mouse_y >= 176 && packet->mouse_y <= 202) {
            if (packet->mouse_x >= 184 && packet->mouse_x <= 312) {
                control_mode = MOUSE_MODE;
                mode_changed = 1;
            }
            if (packet->mouse_x >= 336 && packet->mouse_x <= 464) {
                control_mode = KEYBOARD_MODE;
                mode_changed = 1;
            }
        }
        {
            uint16_t incoming = packet->pressed;
            if ((state == TITLE || state == END) && (incoming & 256) && !mode_changed)
                incoming |= 16;
            pending_pressed |= incoming;
        }
        if (packet->pause && state == PLAY)
            paused = !paused;
        else if (paused && !mode_changed) {
            pending_pressed = 0;
            packet->count = 0;
            packet->state = state;
            packet->is_paused = 1;
            return;
        }
        for (tick_index = 0; tick_index < packet->command - 16; tick_index++)
            game_update(packet->keys, tick_index ? 0 : pending_pressed, packet->mouse_x);
        if (packet->command > 16 || paused)
            pending_pressed = 0;
    }
    render(packet, full_redraw);
    packet->bitmap = (uint32_t)(uintptr_t)bitmap;
    packet->state = state;
    packet->is_paused = paused;
    if (before != state && state == END)
        packet->cue = 1;
}
