/*
 * window_corners.h: what is behind the corners of a window that has lines of the picture for itself.
 *
 * Where a window of text lies over a map or a battle, the middle of its lines is the window's alone: the layers show
 * its cells there and not the map's (picture_lines_beside). So there is nothing behind it that could show through. The
 * middle of such a line is therefore cut open where a corner is see-through, and has there what the line has at its
 * sides: the map or the battle as it goes on behind the window, with its figures and its light. In a menu that is the
 * pattern round the windows.
 */
#ifndef FF6_WINDOW_CORNERS_H
#define FF6_WINDOW_CORNERS_H

#include "video/picture.h"

/* The openings of a line, from the left to the right: from column `from` up to `end`. */
enum { OPENINGS_MOST = 16 };
typedef struct Opening { s16 from, end; } Opening;
typedef struct LineOpenings { u8 count; Opening at[OPENINGS_MOST]; } LineOpenings;

void window_corners_find(void);         /* once a picture, before it is drawn */
const LineOpenings *window_corners_on(int line);

#endif
