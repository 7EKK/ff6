/* layer_beside_text.c: layer 4 in mode 1 (picture.h): what layer 3 has besides its text, on the lines that a text has
   taken from it.

   Mode 1 has three layers, and the engine draws no tiles in a fourth. But a layer's list is drawn in any mode, and that
   of layer 4 lies where layer 3's cells lie. So the lines that show layer 4 are drawn here as an image, dot by dot. The
   two layers are of the same depth, so where layer 3 has a dot, as of a letter or its shadow, the image has none. */
#include "video/picture.h"
#include "video/picture_lines.h"
#include "video/shades.h"

#include <stdlib.h>
#include <string.h>

enum { TILE = 8 };

/* A field's values on each line, in the middle and at the sides. The screen's line 0 comes MARGIN_ROWS_MOST after the
   first. */
typedef struct Shown { s32 middle[LINES_KEPT], sides[LINES_KEPT]; } Shown;
typedef struct LayerShown { Shown main, sub, scroll_x, scroll_y, mosaic; } LayerShown;
static LayerShown text, beside;

static void find_shown(Shown *shown, unsigned field)
{
    picture_lines_seen((nshvc_line_field)field, shown->middle, shown->sides);
}

static void find_layer(LayerShown *shown, unsigned number)
{
    find_shown(&shown->main, NSHVC_LINE_MAIN + number);
    find_shown(&shown->sub, NSHVC_LINE_SUB + number);
    find_shown(&shown->scroll_x, NSHVC_LINE_SCROLL_X + number);
    find_shown(&shown->scroll_y, NSHVC_LINE_SCROLL_Y + number);
    find_shown(&shown->mosaic, NSHVC_LINE_MOSAIC + number);
}

static s32 on_line(const Shown *shown, int line, bool in_middle)
{
    return (in_middle ? shown->middle : shown->sides)[line + MARGIN_ROWS_MOST];
}

static int in_round(int place, int round)
{
    return (place % round + round) % round;
}

/* The number of the colour that a layer has at a column of a line, 0 for none, and its cell's priority. */
static u8 colour_at(unsigned number, const LayerShown *shown, int line, int column, bool in_middle, u8 *priority)
{
    const Layer *layer = &picture.layer[number];
    int block = on_line(&shown->mosaic, line, in_middle), x, y;
    const Cell *cell;
    unsigned tile;
    u8 dot;

    if (block > 1) {
        column -= in_round(column, block);
    }
    x = in_round(column + on_line(&shown->scroll_x, line, in_middle), layer->map->width * TILE);
    y = in_round(line + 1 + on_line(&shown->scroll_y, line, in_middle), layer->map->height * TILE);
    cell = &layer->map->cells[y / TILE * layer->map->width + x / TILE];
    tile = layer->first_tile + cell->tile;
    if (tile >= layer->tiles->count) {
        return 0;
    }
    dot = layer->tiles->tiles[tile].dots[cell->vflip ? TILE - 1 - y % TILE : y % TILE]
                                        [cell->hflip ? TILE - 1 - x % TILE : x % TILE];
    *priority = cell->priority;
    return dot == 0 ? 0 : (u8)(cell->palette * layer->tiles->colours + dot);
}

/* A line's dots into `to`. Gives where the list lies on it: as its cells do, all of which have one priority. */
static u8 line_draw(int line, u8 *to)
{
    u8 place = NSHVC_LIST_OFF;

    for (int column = -view.margin; column < SCREEN_WIDTH + view.margin; column++) {
        bool in_middle = column >= MIDDLE_LEFT && column <= MIDDLE_RIGHT;
        u8 colour, priority, other;

        if (!on_line(&beside.main, line, in_middle) && !on_line(&beside.sub, line, in_middle)) {
            continue;
        }
        colour = colour_at(LAYER_4, &beside, line, column, in_middle, &priority);
        if (colour == 0 || (on_line(&text.main, line, in_middle)
                            && colour_at(LAYER_3, &text, line, column, in_middle, &other) != 0)) {
            continue;
        }
        to[column + view.margin] = colour;
        place = priority != 0 ? NSHVC_LIST_FRONT : NSHVC_LIST_BACK;
    }
    return place;
}

static bool has_cells(const Layer *layer)
{
    return layer->tiles != NULL && layer->map != NULL && layer->tiles->tiles != NULL && layer->map->cells != NULL;
}

void layer_beside_text_draw(nshvc_layer *to)
{
    static struct { nshvc_draw_list list; nshvc_image image; int width, height; u8 *dots; } drawn;   /* it only grows */
    static s32 places[LINES_KEPT];
    int width = SCREEN_WIDTH + 2 * view.margin;
    int above = picture_rows_above(), height = SCREEN_LINES + above + picture_rows_below();
    bool any = false;

    to->tiles = (nshvc_tiles){ 0 };
    to->map = (nshvc_map){ 0 };
    if (!has_cells(&picture.layer[LAYER_3]) || !has_cells(&picture.layer[LAYER_4])) {
        return;
    }
    find_layer(&text, LAYER_3);
    find_layer(&beside, LAYER_4);
    if (drawn.list.id == 0) {
        drawn.list = nshvc_draw_list_create();
    }
    if (width > drawn.width || height > drawn.height) {
        drawn.width = width > drawn.width ? width : drawn.width;
        drawn.height = height > drawn.height ? height : drawn.height;
        free(drawn.dots);
        drawn.dots = malloc((size_t)drawn.width * (size_t)drawn.height);
        if (drawn.dots == NULL) {
            abort();
        }
        drawn.image = nshvc_image_create((u32)drawn.width, (u32)drawn.height, NSHVC_IMAGE_INDEXED);
    }
    memset(drawn.dots, 0, (size_t)drawn.width * (size_t)drawn.height);
    for (int y = 0; y < height; y++) {
        places[y] = line_draw(y - above, &drawn.dots[y * drawn.width]);
        any = any || places[y] != NSHVC_LIST_OFF;
    }
    if (!any) {
        return;
    }
    nshvc_image_write(drawn.image, drawn.dots);
    nshvc_draw_list_clear(drawn.list, (u32)width, (u32)height);
    nshvc_draw_image(drawn.list, drawn.image, &(nshvc_rect){ 0, 0, (float)drawn.width, (float)drawn.height }, NULL);
    nshvc_lines(0, (u32)height, (nshvc_line_field)(NSHVC_LINE_DRAW_LIST + LAYER_4), places);
    to->draw_list = drawn.list;
    to->draw_list_place = NSHVC_LIST_OFF;
}
