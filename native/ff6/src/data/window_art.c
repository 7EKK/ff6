/* window_art.c: the windows' art with see-through corners (window_art.h). */
#include <string.h>

#include "data/window_art.h"

enum { TILE = 8, CUT_ROWS = 2 };

static const u8 corner_tiles[WINDOW_CORNERS] = { 16, 19, 24, 27 };

/* How many dots are outside the frame in a corner's outermost row and in the one next to it. */
typedef struct Cut { u8 dots[CUT_ROWS]; } Cut;

/* The blue design and the brown stone are round. The one with the moogle has a frame with its corners off, and a shadow
   to the right of it and below. The other five are square. */
static const Cut cuts[WINDOW_DESIGNS][WINDOW_CORNERS] = {
    [0] = { { { 2, 1 } }, { { 2, 1 } }, { { 2, 1 } }, { { 2, 1 } } },
    [4] = { { { 2, 1 } }, { { 2, 1 } }, { { 2, 1 } }, { { 2, 1 } } },
    [7] = { { { 1, 0 } }, { { 2, 1 } }, { { 2, 1 } }, { { 1, 0 } } }
};

static void cut_corner(Tile *tile, WindowCorner corner, const Cut *cut)
{
    bool below = corner == CORNER_BELOW_LEFT || corner == CORNER_BELOW_RIGHT;
    bool right = corner == CORNER_ABOVE_RIGHT || corner == CORNER_BELOW_RIGHT;

    for (unsigned row = 0; row < CUT_ROWS; row++) {
        for (unsigned dot = 0; dot < cut->dots[row]; dot++) {
            tile->dots[below ? TILE - 1 - row : row][right ? TILE - 1 - dot : dot] = 0;
        }
    }
}

const Tile (*window_art_cut(const Tile (*art)[WINDOW_ART_TILES]))[WINDOW_ART_TILES]
{
    static Tile all[WINDOW_DESIGNS][WINDOW_ART_TILES];

    memcpy(all, art, sizeof all);
    for (unsigned design = 0; design < WINDOW_DESIGNS; design++) {
        for (unsigned corner = 0; corner < WINDOW_CORNERS; corner++) {
            cut_corner(&all[design][corner_tiles[corner]], (WindowCorner)corner, &cuts[design][corner]);
        }
    }
    return all;
}

void window_art_join(Tile tiles[WINDOW_JOINED_TILES], u8 design)
{
    const Tile *art = window_graphics[design];

    for (unsigned n = 0; n < WINDOW_JOINED_TILES; n++) {
        const Tile *corner = &art[corner_tiles[n / WINDOW_ART_TILES]], *under = &art[n % WINDOW_ART_TILES];

        for (unsigned row = 0; row < TILE; row++) {
            for (unsigned column = 0; column < TILE; column++) {
                u8 dot = corner->dots[row][column];

                tiles[n].dots[row][column] = dot != 0 ? dot : under->dots[row][column];
            }
        }
    }
}

void window_art_write(TileSet *set, u32 first, u32 joined, u8 design)
{
    tiles_write(set, first, window_graphics[design], WINDOW_ART_TILES);
    window_art_join(tile_at(set, joined), design);
    tiles_changed(set, joined, WINDOW_JOINED_TILES);
}

u16 window_corner_over(WindowCorner corner, u16 under, u16 first, u16 joined)
{
    unsigned below;

    if (under >= joined && under < joined + WINDOW_JOINED_TILES) {      /* a corner that lies over something itself */
        unsigned other = (under - joined) / WINDOW_ART_TILES;

        if (other == corner) {
            return under;
        }
        below = corner_tiles[other];
    } else if (under >= first && under < first + WINDOW_ART_TILES) {
        below = under - first;
    } else {
        below = corner_tiles[corner];
    }
    if (below == corner_tiles[corner]) {
        return (u16)(first + below);
    }
    return (u16)(joined + corner * WINDOW_ART_TILES + below);
}
