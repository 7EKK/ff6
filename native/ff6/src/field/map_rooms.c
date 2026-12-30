/* map_rooms.c: the rooms next door, which a wide or a tall picture would show beside the one the party is in.
 *
 * Many maps hold several rooms, with the dark between them, as far apart as the original's screen needed. A bigger
 * picture reaches over the dark into the next room, with the people in it. So whatever stands by itself in the dark is
 * left dark too, unless the original could show it: from where the party can walk to, or because a script takes the
 * picture there. It is there whole or not at all, so that nothing comes or goes at the edge of the original's screen.
 *
 * What hangs together is found on the map's tiles: those that are seen to be lit and touch, at a corner too.
 */
#include <string.h>

#include "data/field_frame_tables.h"
#include "field/field_events.h"
#include "field/field_frame.h"
#include "field/field_map.h"
#include "field/field_objects.h"

enum { TILE = 16, PLACES = LAYOUT_ROWS * LAYOUT_COLUMNS, ROUND = 8 };
typedef struct Place { int x, y; } Place;

static const Place steps[ROUND] = {
    { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 }, { -1, -1 }, { 1, -1 }, { -1, 1 }, { 1, 1 }
};

typedef enum { DARK, LIT, SHOWN, HIDDEN } PlaceState;
static u8 states[LAYOUT_ROWS][LAYOUT_COLUMNS];
static u16 pieces[LAYOUT_ROWS][LAYOUT_COLUMNS];         /* the number of the piece that a lit place is of; 0 dark */
static bool walked[LAYOUT_ROWS][LAYOUT_COLUMNS];        /* where the party can walk to */
static bool blank[MAP_LAYERS][LAYOUT_ROWS][LAYOUT_COLUMNS];
static MapPlace dark_place[MAP_LAYERS];                 /* a tile of the dark in each layer, to put in their stead */
static bool any_hidden;
static bool rooms_known;                /* for the map as it is */
static bool layout_changed;             /* since then */
static MapPlace leader_before;

/* ---- the map's places ---- */

/* The place, gone round where the map has no edge; false past an edge. */
static bool find_place(Place *place)
{
    enum { SCREEN_ACROSS = 15, SCREEN_DOWN = 14 };
    int across = map_properties.edges.x, down = map_properties.edges.y;

    if (across != 0 && (place->x < 1 || place->x > (across < SCREEN_ACROSS ? SCREEN_ACROSS : across))) {
        return false;
    }
    if (down != 0 && (place->y < 0 || place->y >= (down < SCREEN_DOWN ? SCREEN_DOWN : down))) {
        return false;
    }
    place->x &= map_last_column(LAYER_1);
    place->y &= map_last_row(LAYER_1);
    return true;
}

static Place leader_place(void)
{
    const Object *leader = leader_object();

    return (Place){ (int)(object_dots_x(leader) / TILE), (int)(object_dots_y(leader) / TILE) };
}

enum { ALL_KINDS = 256, NOT_JUDGED = 0, NOT_LIT, IS_LIT };
static u8 kinds_judged[ALL_KINDS][ALL_KINDS];           /* a tile of layer 1 over one of layer 2 */

/* Whether one dot of a cell is there, and whether it is more than nearly black. The tiles that move always are. */
static bool dot_is_there(const Cell *cell, unsigned line, unsigned column, bool *is_lit)
{
    enum { COLOURS = 16, PALETTES = MAP_COLOURS / COLOURS, NEARLY_BLACK = 3, PART = 31, LAST = 7 };
    unsigned dot;
    u16 colour;

    if (cell->tile >= MOVING_TILES_FIRST) {
        *is_lit = true;
        return true;
    }
    dot = tile_at(&field_map_tiles, cell->tile)->dots[cell->vflip ? LAST - line : line]
                                                     [cell->hflip ? LAST - column : column] % COLOURS;
    if (dot == 0) {
        return false;
    }
    colour = map_palettes[map_properties.palette][cell->palette % PALETTES * COLOURS + dot];
    *is_lit = (colour & PART) > NEARLY_BLACK || (colour >> 5 & PART) > NEARLY_BLACK
              || (colour >> 10 & PART) > NEARLY_BLACK;
    return true;
}

/* The layer of those in `shown` whose dot is before the other's; LAYER_BACKDROP where neither has one. */
static unsigned front_layer(const Cell *const cells[LAYER_3], u8 shown, unsigned line, unsigned column, bool *is_lit)
{
    unsigned first = cells[LAYER_2]->priority > cells[LAYER_1]->priority ? LAYER_2 : LAYER_1;

    for (unsigned n = 0; n < LAYER_3; n++) {
        unsigned layer = n == 0 ? first : LAYER_1 + LAYER_2 - first;

        if ((shown >> layer & 1) != 0 && map_properties.layers[layer].layout != 0
            && dot_is_there(cells[layer], line, column, is_lit)) {
            return layer;
        }
    }
    *is_lit = false;
    return LAYER_BACKDROP;
}

/* Whether a dot is seen to be lit. What lies behind a dark dot is not seen, unless the two are mixed: behind the dark
   between the houses of a town there often is a wall or a floor. */
static bool dot_is_lit(const Cell *const cells[LAYER_3], unsigned line, unsigned column)
{
    const MapScreens *screens = &map_screens[map_properties.colour_math];
    bool is_lit;
    unsigned front = front_layer(cells, screens->main | SHOW_1, line, column, &is_lit);

    if (!is_lit && !screens->math_subtract && (screens->math_layers >> front & 1) != 0) {
        (void)front_layer(cells, screens->sub, line, column, &is_lit);
    }
    return is_lit;
}

static bool cells_are_lit(Cell cells[LAYER_3][CORNERS])
{
    enum { FEW_DOTS = 6, TILE_DOTS = 8 };
    unsigned count = 0;

    for (unsigned corner = 0; corner < CORNERS; corner++) {
        const Cell *const here[LAYER_3] = { &cells[LAYER_1][corner], &cells[LAYER_2][corner] };

        for (unsigned dot = 0; dot < TILE_DOTS * TILE_DOTS; dot++) {
            count += dot_is_lit(here, dot / TILE_DOTS, dot % TILE_DOTS);
            if (count >= FEW_DOTS) {
                return true;
            }
        }
    }
    return false;
}

/* Whether there is something to see at a place, in layer 1 or in layer 2. The same two kinds of tile look the same
   everywhere, but not where Figaro Castle dives, whose cells go by their place. */
static bool place_is_lit(Place place)
{
    Cell cells[LAYER_3][CORNERS] = { 0 };
    u8 kinds[LAYER_3] = { 0 };
    bool by_kind = true;
    u8 *judged;

    for (unsigned layer = LAYER_1; layer <= LAYER_2; layer++) {
        u8 column = (u8)place.x & map_last_column(layer), row = (u8)place.y & map_last_row(layer);

        if (map_properties.layers[layer].layout != 0) {
            kinds[layer] = layer_layouts[layer][row][column];
            by_kind &= !castle_dive_cells(layer, column, row, cells[layer]);
            MapTileCells(layer, column, row, cells[layer]);
        }
    }
    if (!by_kind) {
        return cells_are_lit(cells);
    }
    judged = &kinds_judged[kinds[LAYER_1]][kinds[LAYER_2]];
    if (*judged == NOT_JUDGED) {
        *judged = cells_are_lit(cells) ? IS_LIT : NOT_LIT;
    }
    return *judged == IS_LIT;
}

/* ---- the pieces ---- */

static Place waiting[PLACES];           /* those that a search has still to look round from */

static void find_lit_places(void)
{
    memset(kinds_judged, NOT_JUDGED, sizeof kinds_judged);
    memset(states, DARK, sizeof states);
    for (int y = 0; y <= map_last_row(LAYER_1); y++) {
        for (int x = 0; x <= map_last_column(LAYER_1); x++) {
            Place place = { x, y };

            if (find_place(&place) && place_is_lit(place)) {
                states[y][x] = LIT;
            }
        }
    }
}

static void find_piece(Place from, u16 number)
{
    unsigned count = 0;

    pieces[from.y][from.x] = number;
    waiting[count++] = from;
    while (count != 0) {
        Place at = waiting[--count];

        for (unsigned step = 0; step < ROUND; step++) {
            Place next = { at.x + steps[step].x, at.y + steps[step].y };

            if (find_place(&next) && states[next.y][next.x] != DARK && pieces[next.y][next.x] == 0) {
                pieces[next.y][next.x] = number;
                waiting[count++] = next;
            }
        }
    }
}

static u16 find_pieces(void)
{
    u16 number = 0;

    memset(pieces, 0, sizeof pieces);
    for (int y = 0; y <= map_last_row(LAYER_1); y++) {
        for (int x = 0; x <= map_last_column(LAYER_1); x++) {
            if (states[y][x] != DARK && pieces[y][x] == 0) {
                find_piece((Place){ x, y }, ++number);
            }
        }
    }
    return number;
}

/* Where the leader can go from his place, over all that is lit and no wall. */
static void find_walked(void)
{
    Place from = leader_place();
    unsigned count = 0;

    memset(walked, 0, sizeof walked);
    if (!find_place(&from)) {
        return;
    }
    walked[from.y][from.x] = true;
    waiting[count++] = from;
    while (count != 0) {
        Place at = waiting[--count];

        for (unsigned step = 0; step < ROUND; step++) {
            Place next = { at.x + steps[step].x, at.y + steps[step].y };

            if (find_place(&next) && !walked[next.y][next.x] && states[next.y][next.x] != DARK
                && tile_floors[layer_layouts[LAYER_1][next.y][next.x]] != FLOOR_WALL) {
                walked[next.y][next.x] = true;
                waiting[count++] = next;
            }
        }
    }
}

/* ---- what the original's screen shows ---- */

typedef struct Part { int left, right, top, bottom; } Part;     /* of the map, in tiles */

static int within(int n, int least, int most)
{
    return n > most ? (most < least ? least : most) : n < least ? least : n;
}

/* The part it shows with the leader at a place. */
static Part part_from(Place leader)
{
    enum { BEFORE = 7, AFTER = 7, ABOVE = 7, BELOW = 6 };
    int across = map_properties.edges.x, down = map_properties.edges.y;

    if (across != 0) {
        leader.x = within(leader.x, BEFORE + 1, across - AFTER);
    }
    if (down != 0) {
        leader.y = within(leader.y, ABOVE, down - AFTER);
    }
    return (Part){ leader.x - BEFORE, leader.x + AFTER, leader.y - ABOVE, leader.y + BELOW };
}

static int tile_of_dot(int dot)
{
    return dot >= 0 ? dot / TILE : -((TILE - 1 - dot) / TILE);
}

/* The part it shows now. */
static Part part_now(void)
{
    int left = map_scroll_x(LAYER_1), top = map_scroll_y(LAYER_1) + 1 + MAP_FIRST_LINE;

    return (Part){ tile_of_dot(left), tile_of_dot(left + MIDDLE_RIGHT - MIDDLE_LEFT), tile_of_dot(top),
                   tile_of_dot(top + MAP_LINES - 1) };
}

static void mark_part(Part part, bool *seen)
{
    for (int y = part.top; y <= part.bottom; y++) {
        for (int x = part.left; x <= part.right; x++) {
            Place place = { x, y };

            if (find_place(&place)) {
                seen[pieces[place.y][place.x]] = true;
            }
        }
    }
}

static bool part_has_hidden(Part part)
{
    for (int y = part.top; y <= part.bottom; y++) {
        for (int x = part.left; x <= part.right; x++) {
            Place place = { x, y };

            if (find_place(&place) && states[place.y][place.x] == HIDDEN) {
                return true;
            }
        }
    }
    return false;
}

/* ---- what is hidden ---- */

/* The kind of tile that a layer has most in the dark. */
static void find_dark_place(unsigned layer)
{
    enum { KINDS = 256 };
    static unsigned counts[KINDS];
    unsigned most = 0;

    memset(counts, 0, sizeof counts);
    for (int y = 0; y <= map_last_row(LAYER_1); y++) {
        for (int x = 0; x <= map_last_column(LAYER_1); x++) {
            MapPlace at = { (u8)x & map_last_column(layer), (u8)y & map_last_row(layer) };
            Place place = { x, y };

            if (pieces[y][x] == 0 && find_place(&place)) {
                unsigned count = ++counts[layer_layouts[layer][at.y][at.x]];

                if (count > most) {
                    most = count;
                    dark_place[layer] = at;
                }
            }
        }
    }
}

/* A layer of another size than the first is seen at several places of it, or has several there. */
static void find_blanks(unsigned layer)
{
    static bool shown[LAYOUT_ROWS][LAYOUT_COLUMNS];
    int last_x = map_last_column(LAYER_1), last_y = map_last_row(LAYER_1);

    memset(blank[layer], 0, sizeof blank[layer]);
    if (!any_hidden || !map_layer_goes_along(layer)) {
        return;
    }
    memset(shown, 0, sizeof shown);
    last_x = map_last_column(layer) > last_x ? map_last_column(layer) : last_x;
    last_y = map_last_row(layer) > last_y ? map_last_row(layer) : last_y;
    for (int y = 0; y <= last_y; y++) {
        for (int x = 0; x <= last_x; x++) {
            u8 state = states[y & map_last_row(LAYER_1)][x & map_last_column(LAYER_1)];
            int column = x & map_last_column(layer), row = y & map_last_row(layer);

            blank[layer][row][column] |= state == HIDDEN;
            shown[row][column] |= state == SHOWN;
        }
    }
    for (int y = 0; y < LAYOUT_ROWS; y++) {
        for (int x = 0; x < LAYOUT_COLUMNS; x++) {
            blank[layer][y][x] &= !shown[y][x];
        }
    }
    find_dark_place(layer);
}

/* With `keep`, what was shown before stays. */
static void find_rooms(bool keep)
{
    static bool seen[PLACES + 1];
    static u8 before[LAYOUT_ROWS][LAYOUT_COLUMNS];
    bool whole;

    memcpy(before, states, sizeof before);
    memset(seen, 0, sizeof seen);
    find_lit_places();
    whole = find_pieces() == 1;         /* all of the map hangs together: out of doors it does */
    seen[1] = whole;
    find_walked();
    for (int y = 0; y <= map_last_row(LAYER_1); y++) {
        for (int x = 0; x <= map_last_column(LAYER_1); x++) {
            if (walked[y][x] && !whole) {
                mark_part(part_from((Place){ x, y }), seen);
            }
            if (keep && before[y][x] == SHOWN) {
                seen[pieces[y][x]] = true;
            }
        }
    }
    mark_part(part_now(), seen);
    any_hidden = false;
    for (int y = 0; y <= map_last_row(LAYER_1); y++) {
        for (int x = 0; x <= map_last_column(LAYER_1); x++) {
            if (pieces[y][x] != 0) {
                states[y][x] = seen[pieces[y][x]] ? SHOWN : HIDDEN;
                any_hidden |= states[y][x] == HIDDEN;
            }
        }
    }
    for (unsigned layer = 0; layer < MAP_LAYERS; layer++) {
        find_blanks(layer);
    }
}

/* Nothing is hidden in a picture of the original's size, nor where layer 2 is a view of something far behind the map:
   there is no dark between the rooms then. */
static bool map_has_rooms(void)
{
    return (view.margin > 0 || view.margin_rows > 0)
           && (map_properties.layers[LAYER_2].layout == 0 || map_layer_goes_along(LAYER_2));
}

static void forget_rooms(void)
{
    any_hidden = false;
    memset(states, DARK, sizeof states);
    memset(blank, 0, sizeof blank);
}

/* ---- for the rest of the field ---- */

/* When a map opens, before it is drawn. */
void map_rooms_begin(void)
{
    Place leader = leader_place();

    leader_before = (MapPlace){ (u8)leader.x, (u8)leader.y };
    layout_changed = false;
    rooms_known = map_has_rooms();
    if (rooms_known) {
        find_rooms(false);
    } else {
        forget_rooms();
    }
}

void map_rooms_layout_changed(void)
{
    layout_changed = true;
}

static bool layers_settled(void)
{
    for (unsigned layer = 0; layer < MAP_LAYERS; layer++) {
        if (map_layers[layer].redraw != REDRAW_DONE) {
            return false;
        }
    }
    return true;
}

/* Every frame, once the map has scrolled. The rooms are looked for again when the leader is where he could not walk to,
   when tiles have changed and the change is seen, and when the original's screen comes upon something hidden. */
void map_rooms_frame(void)
{
    static bool old_blank[MAP_LAYERS][LAYOUT_ROWS][LAYOUT_COLUMNS];
    Place leader = leader_place(), on_map = leader;
    int far_x = leader.x - leader_before.x, far_y = leader.y - leader_before.y;
    bool jumped = far_x < -1 || far_x > 1 || far_y < -1 || far_y > 1;
    bool stale;

    leader_before = (MapPlace){ (u8)leader.x, (u8)leader.y };
    if (!map_has_rooms()) {
        if (rooms_known) {
            rooms_known = false;
            forget_rooms();
            MapDrawAllLayers();
        }
        return;
    }
    stale = !rooms_known || (layout_changed && layers_settled())
         || (find_place(&on_map) && states[on_map.y][on_map.x] != DARK && !walked[on_map.y][on_map.x])
         || (any_hidden && part_has_hidden(part_now()));
    if (!stale) {
        return;
    }
    memcpy(old_blank, blank, sizeof old_blank);
    find_rooms(rooms_known && !jumped);
    rooms_known = true;
    layout_changed = layout_changed && !layers_settled();
    if (memcmp(old_blank, blank, sizeof old_blank) != 0) {
        MapDrawAllLayers();
    }
}

/* The cells of one tile of a layer, or of the dark where a room is hidden. */
void map_room_cells(unsigned layer, u8 column, u8 row, Cell cells[CORNERS])
{
    if (any_hidden && blank[layer][row][column]) {
        column = dark_place[layer].x;
        row = dark_place[layer].y;
    }
    MapTileCells(layer, column, row, cells);
}

/* Whether somebody stands in a room that is hidden. */
bool map_rooms_hide(const Object *object)
{
    Place place = { (int)(object_dots_x(object) / TILE), (int)(object_dots_y(object) / TILE) };

    return any_hidden && find_place(&place) && states[place.y][place.x] == HIDDEN;
}
