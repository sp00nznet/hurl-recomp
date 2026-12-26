/* The 3D view drawn again with more pixels, wider, or between two steps of the game. */
#pragma once
#include <stdint.h>

/* What moves, as one turn of the game left it. */
typedef struct {
    float x, y, ang;                      /* the player; a circle is 1800 */
    float slide_x, slide_y;               /* the secret walls on the move */
    float door[10]; int16_t door_cell[10];
    struct { float x, y; uint32_t rec; } obj[255];      /* rec 0: none */
} view_turn;

void view_note(view_turn* v);             /* now, from the game's memory */
/* The view at `f` of the way from a to b, into a w x h picture of palette indices: `scale` pixels to one of the
 * game's, the picture's middle the view's, the view's first row on the picture's `top`. Reads the game's memory,
 * writes none of it. */
void view_draw(uint8_t* out, int w, int h, int scale, int top, const view_turn* a, const view_turn* b, float f);
