/* window_corners.c: where the windows' see-through corners are in the picture (window_corners.h). */
#include <string.h>

#include "video/picture_lines.h"
#include "video/window_corners.h"

enum { TILE = 8, FLAT_LAYERS = 2 };     /* layers 1 and 2 have windows */

static LineOpenings openings[LINES_KEPT];
static bool any;                        /* there may be some */

/* A layer's lines in the picture's middle. A field's value for the screen's line 0 comes MARGIN_ROWS_MOST after its
   first. */
typedef struct MiddleLines { s32 shown[LINES_KEPT], scroll_x[LINES_KEPT], scroll_y[LINES_KEPT]; } MiddleLines;
static MiddleLines middle[FLAT_LAYERS];

static bool has_frames(const Layer *layer)
{
    return layer->tiles != NULL && layer->map != NULL && layer->tiles->tiles != NULL && layer->map->cells != NULL
        && layer->tiles->frames[0].count != 0;
}

static bool is_frame(const TileSet *set, unsigned tile)
{
    for (unsigned i = 0; i < FRAME_RANGES; i++) {
        if (tile >= set->frames[i].first && tile < set->frames[i].first + set->frames[i].count) {
            return true;
        }
    }
    return false;
}

static int in_round(int place, int round)
{
    return (place % round + round) % round;
}

/* What a layer has at a column of a line. */
typedef enum { SEEN_NOTHING, SEEN_THROUGH_CORNER, SEEN_ART } Seen;

static Seen seen_at(unsigned number, int line, int column)
{
    const Layer *layer = &picture.layer[number];
    const MiddleLines *lines = &middle[number];
    int at = line + MARGIN_ROWS_MOST, x, y;
    const Cell *cell;
    unsigned tile;

    if (!has_frames(layer) || !lines->shown[at]) {
        return SEEN_NOTHING;
    }
    x = in_round(column + lines->scroll_x[at], layer->map->width * TILE);
    y = in_round(line + 1 + lines->scroll_y[at], layer->map->height * TILE);
    cell = &layer->map->cells[y / TILE * layer->map->width + x / TILE];
    tile = layer->first_tile + cell->tile;
    if (tile >= layer->tiles->count) {
        return SEEN_NOTHING;
    }
    if (layer->tiles->tiles[tile].dots[cell->vflip ? TILE - 1 - y % TILE : y % TILE]
                                      [cell->hflip ? TILE - 1 - x % TILE : x % TILE] != 0) {
        return SEEN_ART;
    }
    return is_frame(layer->tiles, tile) ? SEEN_THROUGH_CORNER : SEEN_NOTHING;
}

/* A corner is open where the other layer has nothing either. */
static bool is_open(int line, int column)
{
    Seen first = seen_at(LAYER_1, line, column), second = seen_at(LAYER_2, line, column);

    return first != SEEN_ART && second != SEEN_ART && (first == SEEN_THROUGH_CORNER || second == SEEN_THROUGH_CORNER);
}

/* Whether a layer has a corner on a line at all. It is at the left or the right edge of its cell. */
static bool has_corner(unsigned number, int line)
{
    const Layer *layer = &picture.layer[number];
    int first = MIDDLE_LEFT + in_round(-(middle[number].scroll_x[line + MARGIN_ROWS_MOST] + MIDDLE_LEFT), TILE) - TILE;

    if (!has_frames(layer)) {
        return false;
    }
    for (int column = first; column <= MIDDLE_RIGHT; column += TILE) {
        if (seen_at(number, line, column) == SEEN_THROUGH_CORNER
            || seen_at(number, line, column + TILE - 1) == SEEN_THROUGH_CORNER) {
            return true;
        }
    }
    return false;
}

static void find_on_line(int line, LineOpenings *found)
{
    bool open = false;

    for (int column = MIDDLE_LEFT; column <= MIDDLE_RIGHT; column++) {
        bool now = is_open(line, column);

        if (now && !open) {
            if (found->count == OPENINGS_MOST) {
                return;
            }
            found->at[found->count++].from = (s16)column;
        }
        if (now) {
            found->at[found->count - 1].end = (s16)(column + 1);
        }
        open = now;
    }
}

void window_corners_find(void)
{
    static s32 sides[LINES_KEPT];

    if (any) {
        memset(openings, 0, sizeof openings);
    }
    any = has_frames(&picture.layer[LAYER_1]) || has_frames(&picture.layer[LAYER_2]);
    if (!any) {
        return;
    }
    for (unsigned layer = 0; layer < FLAT_LAYERS; layer++) {
        picture_lines_seen((nshvc_line_field)(NSHVC_LINE_MAIN + layer), middle[layer].shown, sides);
        picture_lines_seen((nshvc_line_field)(NSHVC_LINE_SCROLL_X + layer), middle[layer].scroll_x, sides);
        picture_lines_seen((nshvc_line_field)(NSHVC_LINE_SCROLL_Y + layer), middle[layer].scroll_y, sides);
    }
    for (int line = -picture_rows_above(); line < SCREEN_LINES + picture_rows_below(); line++) {
        if (has_corner(LAYER_1, line) || has_corner(LAYER_2, line)) {
            find_on_line(line, &openings[line + MARGIN_ROWS_MOST]);
        }
    }
}

const LineOpenings *window_corners_on(int line)
{
    return &openings[line + MARGIN_ROWS_MOST];
}
