/* title_sides.c: what is beside the title's sky, and beside the sky of the march, in a wide picture.
 *
 * The title's artists had a few clouds come again further down, turned or upside down, and each belongs to one of the
 * rows of colours that the lightning flashes. The sides are made in the same way. A cloud that the screen's edge cut
 * off goes on as the same cloud does elsewhere in the sky, or has an end of another's that fits, and always in its own
 * row, so that a flash lights the whole of it. Beside those there are a few others, all of them whole. None is at the
 * height of the logo, where the sky is plain. The bright band over the horizon goes on without its brightest place
 * coming a third time. The cliff at the left has a long slope behind it, and the hill at the right one that goes down
 * and up again; the town is there once. The march is under the same hills.
 *
 * All in dots of the title's sky, its three pieces one under the other.
 */
#include <string.h>

#include "cutscene/scenes.h"
#include "video/scenery.h"

enum { SIDE_ROWS = TITLE_MAP_SIDE + MARCH_SKY_ROWS };    /* the title shows no more of the last piece */
enum { CLOUDS_ROW = 14, BANK_ROW = 70 };                 /* from one to the other the clouds stand alone */

/* { kind, turned, upside_down, out, top, wide, high, from_x, from_y }: the horizon, and the bank over the hills */
static const SceneryPiece sky_left[] = {
    { PIECE_JOINED, 0, 0, -2, 0, 240, 64, 239, 0 }, { PIECE_JOINED, 0, 0, -2, 56, 44, 52, 169, 56 },
    { PIECE_JOINED, 0, 0, 30, 56, 44, 52, 137, 56 }, { PIECE_JOINED, 0, 0, 62, 56, 44, 52, 191, 56 },
    { PIECE_JOINED, 0, 0, 94, 56, 44, 52, 127, 56 }, { PIECE_JOINED, 0, 0, 126, 56, 44, 52, 181, 56 },
    { PIECE_JOINED, 0, 0, 158, 56, 44, 52, 149, 56 }, { PIECE_JOINED, 0, 0, 190, 56, 44, 52, 193, 56 },
    { PIECE_JOINED, 0, 0, 222, 56, 44, 52, 129, 56 }, { PIECE_PLACED, 0, 0, 0, 66, 20, 24, 255, 66 },
    { PIECE_JOINED, 0, 0, 9, 56, 33, 36, 158, 56 }, { PIECE_JOINED, 0, 0, -2, 544, 80, 104, 253, 544 },
    { PIECE_JOINED, 0, 0, 66, 544, 90, 104, 195, 546 }, { PIECE_JOINED, 0, 0, 144, 544, 90, 104, 117, 546 },
    { PIECE_JOINED, 0, 0, 222, 544, 90, 104, 167, 546 },
};
static const SceneryPiece sky_right[] = {
    { PIECE_JOINED, 0, 0, -2, 0, 240, 64, 10, 0 }, { PIECE_JOINED, 0, 0, -2, 56, 44, 52, 96, 56 },
    { PIECE_JOINED, 0, 0, 30, 56, 44, 52, 128, 56 }, { PIECE_JOINED, 0, 0, 62, 56, 44, 52, 84, 56 },
    { PIECE_JOINED, 0, 0, 94, 56, 44, 52, 150, 56 }, { PIECE_JOINED, 0, 0, 126, 56, 44, 52, 110, 56 },
    { PIECE_JOINED, 0, 0, 158, 56, 44, 52, 142, 56 }, { PIECE_JOINED, 0, 0, 190, 56, 44, 52, 84, 56 },
    { PIECE_JOINED, 0, 0, 222, 56, 44, 52, 116, 56 }, { PIECE_JOINED, 0, 0, -2, 544, 64, 104, 64, 543 },
    { PIECE_JOINED, 0, 0, 50, 544, 90, 104, 120, 547 }, { PIECE_JOINED, 0, 0, 128, 544, 90, 104, 2, 549 },
    { PIECE_JOINED, 0, 0, 206, 544, 90, 104, 80, 549 },
};

/* The clouds that stand alone: first those that go on from the screen, then the others. */
typedef struct Cloud {
    u8 row;                             /* of colours */
    SceneryPiece piece;
} Cloud;
static const Cloud clouds_left[] = {
    { 5, { PIECE_OVER, 0, 0, 0, 112, 8, 32, 255, 112 } }, { 5, { PIECE_OVER, 0, 0, 6, 117, 30, 16, 121, 129 } },
    { 5, { PIECE_OVER, 0, 0, 0, 136, 24, 8, 255, 136 } }, { 5, { PIECE_OVER, 1, 0, 0, 152, 16, 16, 136, 152 } },
    { 5, { PIECE_OVER, 1, 0, 0, 168, 8, 16, 152, 120 } }, { 5, { PIECE_OVER, 1, 0, 0, 192, 8, 8, 152, 144 } },
    { 5, { PIECE_OVER, 0, 0, 58, 146, 56, 22, 150, 130 } }, { 5, { PIECE_OVER, 1, 0, 20, 176, 56, 16, 200, 168 } },
    { 6, { PIECE_OVER, 1, 0, 0, 216, 40, 56, 40, 288 } }, { 2, { PIECE_OVER, 1, 0, 0, 488, 13, 24, 112, 430 } },
    { 3, { PIECE_OVER, 0, 0, 0, 512, 8, 24, 135, 488 } }, { 3, { PIECE_OVER, 1, 0, 24, 290, 130, 40, 96, 520 } },
    { 6, { PIECE_OVER, 0, 0, 16, 424, 64, 24, 192, 488 } },
};
static const Cloud clouds_right[] = {
    { 5, { PIECE_OVER, 0, 0, 0, 112, 16, 32, 0, 112 } }, { 5, { PIECE_OVER, 0, 0, 0, 136, 32, 8, 0, 136 } },
    { 5, { PIECE_OVER, 0, 0, 16, 112, 50, 32, 46, 112 } }, { 5, { PIECE_OVER, 0, 0, 0, 160, 8, 8, 184, 112 } },
    { 5, { PIECE_OVER, 1, 0, 0, 168, 88, 16, 87, 152 } }, { 6, { PIECE_OVER, 1, 0, 0, 418, 26, 14, 251, 418 } },
    { 6, { PIECE_OVER, 1, 1, 0, 398, 29, 25, 146, 207 } }, { 3, { PIECE_OVER, 1, 0, 0, 440, 16, 17, 252, 440 } },
    { 3, { PIECE_OVER, 1, 0, 0, 457, 8, 16, 252, 457 } }, { 3, { PIECE_OVER, 0, 1, 0, 458, 36, 20, 190, 532 } },
    { 2, { PIECE_OVER, 0, 0, 46, 230, 80, 56, 0, 288 } }, { 6, { PIECE_OVER, 1, 0, 14, 310, 64, 24, 192, 488 } },
    { 2, { PIECE_OVER, 0, 0, 60, 500, 130, 40, 96, 520 } },
};
static const SceneryPiece hills_left[] = {
    { PIECE_JOINED, 0, 0, -2, 636, 130, 92, 242, 636 }, { PIECE_JOINED, 0, 0, 116, 636, 60, 92, 255, 633 },
    { PIECE_JOINED, 0, 0, 164, 636, 60, 92, 197, 636 }, { PIECE_JOINED, 0, 0, 212, 636, 60, 92, 253, 636 },
    { PIECE_OVER, 1, 0, 0, 646, 26, 19, 22, 646 },          /* the cliff's snow does not break off at the edge */
};
static const SceneryPiece hills_right[] = {
    { PIECE_JOINED, 1, 0, -2, 636, 110, 92, 236, 636 }, { PIECE_JOINED, 1, 0, 36, 636, 52, 83, 150, 645 },
    { PIECE_JOINED, 0, 0, 76, 636, 60, 92, 196, 626 }, { PIECE_JOINED, 0, 0, 124, 636, 60, 92, 178, 626 },
    { PIECE_JOINED, 0, 0, 172, 636, 60, 92, 196, 635 }, { PIECE_JOINED, 0, 0, 220, 636, 60, 92, 128, 627 },
};

/* The colours that the clouds and the hills have when they are not lit up: by these the pieces are fitted together. */
static const u16 *sky_colours(void)
{
    static const struct { u8 row; CutscenePalette colours; } rows[] = {
        { 2, COLOURS_CLOUDS }, { 3, COLOURS_CLOUDS }, { 5, COLOURS_CLOUDS_5 }, { 6, COLOURS_CLOUDS_6 },
        { FLICKER_ROW, COLOURS_FLICKER_1 }
    };
    static u16 colours[256];

    for (unsigned n = 0; n < COUNT(rows); n++) {
        memcpy(&colours[rows[n].row * SCENE_COLOURS], cutscene_palettes[rows[n].colours],
               sizeof cutscene_palettes[0]);
    }
    return colours;
}

static bool of_one_colour(const Tile *tile)
{
    for (unsigned n = 1; n < sizeof *tile; n++) {
        if (tile->dots[n / 8][n % 8] != tile->dots[0][0]) {
            return false;
        }
    }
    return true;
}

/* Where nothing was laid is the plain sky, in the colour that it has in the row of each cell. */
static void put_plain_sky(Cell *cell, Tile *tile)
{
    enum { HORIZON_COLOURS = 5, PLAIN_IN_HORIZON = 6, PLAIN_IN_CLOUDS = 12 };

    if (cell->palette == 0) {
        cell->palette = 2;              /* there is no cloud in it */
    }
    for (unsigned n = 0; n < sizeof *tile; n++) {
        u8 *dot = &tile->dots[n / 8][n % 8];

        if (*dot == 0) {
            *dot = cell->palette == HORIZON_COLOURS ? PLAIN_IN_HORIZON : PLAIN_IN_CLOUDS;
        }
    }
}

/* Puts rows of a side that was composed into a map, with tiles of its own from `*next` on. Cells of one colour share a
   tile. The side is there once more where the map has room: only a picture of four screens would show it. */
static void put_side(TileMap *map, TileSet *tiles, u32 *next, ScenerySide side, int first, int rows,
                     bool plain_round)
{
    int beside = (SKY_COLUMNS - SCENE_MAP_SIDE) / 2;
    u32 plain[16] = { 0 };

    for (int row = first; row < rows; row++) {
        for (int past = 0; past < TITLE_SIDE_COLUMNS; past++) {
            Tile tile;
            Cell cell = { .palette = scenery_tile(row, past, &tile) };
            u32 *place;

            if (plain_round) {
                put_plain_sky(&cell, &tile);
            }
            place = of_one_colour(&tile) ? &plain[tile.dots[0][0]] : NULL;
            if (place != NULL && *place != 0) {
                cell.tile = (u16)*place;
            } else if (*next < tiles->count) {
                cell.tile = (u16)*next;
                tiles_write(tiles, (*next)++, &tile, 1);
                if (place != NULL) {
                    *place = cell.tile;
                }
            }
            for (int at = past; at < beside; at += TITLE_SIDE_COLUMNS) {
                *map_at(map, side == SCENERY_LEFT ? map->width - 1u - (u32)at : SCENE_MAP_SIDE + (u32)at, (u32)row) =
                    cell;
            }
        }
    }
    map_changed(map, 0, (u32)rows);
}

/* One side of the title: the horizon, the clouds, then the bank and the hills. */
static void put_title_side(const SceneryArt *art, ScenerySide side, u32 *next)
{
    static const struct TitleSide {
        const SceneryPiece *sky, *hills;
        const Cloud *clouds;
        u32 sky_count, hills_count, clouds_count;
    } sides[] = {
        [SCENERY_LEFT] = { sky_left, hills_left, clouds_left, COUNT(sky_left), COUNT(hills_left), COUNT(clouds_left) },
        [SCENERY_RIGHT] = { sky_right, hills_right, clouds_right, COUNT(sky_right), COUNT(hills_right),
                            COUNT(clouds_right) },
    };
    const u16 plain = cutscene_palettes[COLOURS_CLOUDS][12];
    const struct TitleSide *own = &sides[side];

    scenery_compose(art, side, own->sky, own->sky_count, TITLE_SIDE_COLUMNS, SIDE_ROWS);
    scenery_compose_more(own->hills, own->hills_count, 0);
    put_side(&title_scene_map, &title_scene_tiles, next, side, 0, CLOUDS_ROW, true);
    put_side(&title_scene_map, &title_scene_tiles, next, side, BANK_ROW, SIDE_ROWS, false);
    scenery_begin(art, side, TITLE_SIDE_COLUMNS, SIDE_ROWS);
    for (u32 n = 0; n < own->clouds_count; n++) {
        scenery_lay_alone(&own->clouds[n].piece, plain, own->clouds[n].row);
    }
    put_side(&title_scene_map, &title_scene_tiles, next, side, CLOUDS_ROW, BANK_ROW, true);
}

void title_sides_put(void)
{
    SceneryArt *art = scenery_art(SCENE_MAP_SIDE, SIDE_ROWS, sky_colours());
    u32 next = TITLE_TILES;

    for (int row = 0; row < SIDE_ROWS; row++) {
        const Cell *cells = row < TITLE_MAP_SIDE ? title_picture_map[row] : title_next_rows[row - TITLE_MAP_SIDE];

        for (int column = 0; column < SCENE_MAP_SIDE; column++) {
            scenery_art_cell(row, column, cells[column], &title_picture_tiles[cells[column].tile]);
        }
    }
    put_title_side(art, SCENERY_LEFT, &next);
    put_title_side(art, SCENERY_RIGHT, &next);
}

/* The march's sky has the hills' rows where they are in the last of the title's three pieces. */
void march_sides_put(void)
{
    enum { TITLE_ROWS_ABOVE = TITLE_MAP_SIDE * 8, HILLS_ROW = 17 };    /* over them it is of one colour */
    SceneryArt *art = scenery_art(SCENE_MAP_SIDE, MARCH_SKY_ROWS, sky_colours());
    u32 next = MARCH_SKY_TILES;

    for (int row = 0; row < MARCH_SKY_ROWS; row++) {
        for (int column = 0; column < SCENE_MAP_SIDE; column++) {
            Cell cell = march_sky_cells[row][column];

            scenery_art_cell(row, column, cell, &march_sky_art[cell.tile]);
        }
    }
    scenery_compose(art, SCENERY_LEFT, NULL, 0, TITLE_SIDE_COLUMNS, MARCH_SKY_ROWS);
    scenery_compose_more(hills_left, COUNT(hills_left), -TITLE_ROWS_ABOVE);
    put_side(&march_sky_map, &march_sky_tiles, &next, SCENERY_LEFT, HILLS_ROW, MARCH_SKY_ROWS, false);
    scenery_compose(art, SCENERY_RIGHT, NULL, 0, TITLE_SIDE_COLUMNS, MARCH_SKY_ROWS);
    scenery_compose_more(hills_right, COUNT(hills_right), -TITLE_ROWS_ABOVE);
    put_side(&march_sky_map, &march_sky_tiles, &next, SCENERY_RIGHT, HILLS_ROW, MARCH_SKY_ROWS, false);
}
