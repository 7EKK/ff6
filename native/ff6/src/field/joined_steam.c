/* joined_steam.c: the steam of two chimneys in Narshe that stand close together.
 *
 * A place of layer 3 holds one tile, and so the original broke the left chimney's steam off where the right one's
 * begins: it ended on a straight edge. The steam is there whole here. Where the two lie over each other, a tile has the
 * dots of both, joined from the original's tiles in each phase of their movement.
 */
#include "field/field_map.h"

enum { STEAM_LAYOUT = 157 };            /* layer 3's in the two maps of Narshe with the steam */

/* A place where both are, and the kind that has their tile: two that the map's layer 3 has no use for, of the steam's
   palette. */
typedef struct Joined { u8 kind, front, behind; } Joined;
static const Joined joined[] = { { 8, 9, 5 }, { 15, 10, 6 } };

static bool has_steam(void)
{
    return map_properties.layers[LAYER_3].layout == STEAM_LAYOUT;
}

void joined_steam_place(void)
{
    static const struct { u8 row, column, kind; } places[] = {
        { 27, 42, 4 }, { 27, 43, 8 }, { 27, 44, 15 },
        { 28, 42, 12 }, { 28, 43, 13 }, { 28, 44, 14 }
    };

    if (has_steam()) {
        for (unsigned i = 0; i < COUNT(places); i++) {
            layer_layouts[LAYER_3][places[i].row][places[i].column] = places[i].kind;
        }
    }
}

void joined_steam_tiles(void)
{
    if (!has_steam()) {
        return;
    }
    for (unsigned i = 0; i < COUNT(joined); i++) {
        for (unsigned corner = 0; corner < CORNERS; corner++) {
            const Tile *front = tile_at(&field_layer3_tiles, joined[i].front * CORNERS + corner);
            const Tile *behind = tile_at(&field_layer3_tiles, joined[i].behind * CORNERS + corner);
            Tile both;

            for (unsigned dot = 0; dot < sizeof both.dots; dot++) {
                u8 of_front = front->dots[dot / 8][dot % 8];

                both.dots[dot / 8][dot % 8] = of_front != 0 ? of_front : behind->dots[dot / 8][dot % 8];
            }
            tiles_write(&field_layer3_tiles, joined[i].kind * CORNERS + corner, &both, 1);
        }
    }
}
