/*
 * player.c: the game's movies without the game: its reader, decoder, motion search, net and GPU as a library.
 *
 * judge.py calls it for whole pictures as the game would draw them. Frames are asked for in order, as in playback.
 */
#include <string.h>

#include "movie/movie.h"

int player_width(int width)
{
    return movie_net_select(width);
}

/* A frame at four times its size, a word a dot. False when the movie has no such frame or the net failed. */
int player_frame(int movie, u32 number, u32 *out)
{
    static MovieParts parts;
    const MovieParts *seen;
    const u32 *made;
    u32 size;

    movie_stream_to(movie, number * UPDATES_A_FRAME);
    if (movie_stream_frame(number, &size) == NULL || (seen = movie_window_frame(movie, number)) == NULL) {
        return 0;
    }
    parts = *seen;
    movie_net_begin(&parts, movie, number);
    made = movie_net_end();
    if (made == NULL) {
        return 0;
    }
    memcpy(out, made, sizeof(u32) * MOVIE_NET_WIDTH * MOVIE_NET_HEIGHT);
    return 1;
}
