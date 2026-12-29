/*
 * window_art.h: the art of the windows' eight designs, with corners that are see-through.
 *
 * Three designs have rounded corners. A window of the original was opaque to the last dot of its square, so the dots
 * outside the rounding had a colour of the window's ground or its outline, and stood out from what was behind it. Here
 * they are 0. What is seen there is up to whoever draws: behind a window on a layer of its own the layers below, and
 * where the lines of the screen are the window's own what they have at its sides (video/window_corners.h).
 */
#ifndef FF6_WINDOW_ART_H
#define FF6_WINDOW_ART_H

#include "data/field_frame_tables.h"

/* The corners, and their tiles among a design's WINDOW_ART_TILES. */
typedef enum WindowCorner {
    CORNER_ABOVE_LEFT, CORNER_ABOVE_RIGHT, CORNER_BELOW_LEFT, CORNER_BELOW_RIGHT, WINDOW_CORNERS
} WindowCorner;

/* A window that lies over another on the same layer shows that one at its corners. So there is a tile for each corner
   over each tile of the design: the corners' WINDOW_ART_TILES in turn. */
enum { WINDOW_JOINED_TILES = WINDOW_CORNERS * WINDOW_ART_TILES };

/* The designs' art with the corners cut; `art` is as the cartridge has it. */
const Tile (*window_art_cut(const Tile (*art)[WINDOW_ART_TILES]))[WINDOW_ART_TILES];

/* A design's tiles from `first` on in a set, and its joined ones from `joined` on. */
void window_art_write(TileSet *set, u32 first, u32 joined, u8 design);
void window_art_join(Tile tiles[WINDOW_JOINED_TILES], u8 design);

/* The tile of a corner that is put over a cell with tile `under`, all as they lie in a set. A tile that is not of this
   design's is no window, and the corner is see-through there. */
u16 window_corner_over(WindowCorner corner, u16 under, u16 first, u16 joined);

#endif
