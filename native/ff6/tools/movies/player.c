/*
 * player.c: the game's movies without the game: its reader, decoder, motion search, net and GPU as a library.
 *
 * judge.py calls it for whole pictures as the game would draw them. Frames are asked for in order, as in playback.
 */
#include <string.h>

#include "movie/movie.h"

int player_open(void)
{
    return movie_net_open();
}

/* A frame at four times its size, a word a dot. False when the movie has no such frame or the net failed. */
int player_frame(int movie, u32 number, u32 *out)
{
    const u32 *made;
    u32 size;

    movie_stream_to(movie, number * UPDATES_A_FRAME);
    if (movie_stream_frame(number, &size) == NULL) {
        return 0;
    }
    movie_net_begin(movie, number);
    made = movie_net_end();
    if (made == NULL) {
        return 0;
    }
    memcpy(out, made, sizeof(u32) * MOVIE_NET_WIDTH * MOVIE_NET_HEIGHT);
    return 1;
}
