/* Built with -DFF6_MOVIE_GPU; movie_quality.c is included, so that each case begins as the program does. Simulate slow and missing devices without a GPU. */
#include <assert.h>
#include "movie/movie.h"
#include "nshvc/nshvc.h"
#include "movie/movie_quality.c"
#include <stdio.h>

static int saved = -1, selected, limit, frames, hiccup;
static bool available = true, present = true;
static int window = 1280;
static double now;

int nshvc_save_read(const char *name, void *data, u32 size)
{
    if (saved < 0) return -1;
    *(u8 *)data = saved;
    return 1;
}

int nshvc_save_write(const char *name, const void *data, u32 size)
{
    saved = *(const u8 *)data;
    return 1;
}

bool movie_is_there(Movie movie) { return present; }
bool movie_shows(void) { return true; }
nshvc_display nshvc_display_info(void) { return (nshvc_display){ .width = window }; }
/* As movie_stream.c: ten sectors a frame, of which it keeps those from 40 before the time asked for to 60 after. */
static u32 read_for;
void movie_stream_to(Movie movie, u32 at) { read_for = at * 150 / 60; }
void movie_stream_close(void) {}
const u8 *movie_stream_frame(u32 n, u32 *size)
{
    static u8 sample[8];

    if ((n - 1) * 10 + 40 < read_for || n * 10 > read_for + 60) return NULL;
    *size = sizeof sample;
    return sample;
}
const MovieParts *movie_window_frame(Movie movie, u32 n)
{
    static MovieParts parts;
    return &parts;
}
double nshvc_seconds(void) { return now; }

bool movie_net_select(unsigned width)
{
    selected = width;
    return width < MOVIE_MEDIUM || available;
}
void movie_net_begin(const MovieParts *parts, Movie movie, u32 n)
{
    frames++;
    now += n == 260 || (int)n == hiccup || (n >= 265 && selected > limit) ? 0.060 : 0.020;
}
const u32 *movie_net_end(void)
{
    static u32 pixel;
    return &pixel;
}

/* The program starts. */
static unsigned begins(void)
{
    quality = MOVIE_LOW;
    is_found = false;
    frames = 0;
    movie_quality_find();
    return movie_quality();
}

int main(void)
{
    static const int tiers[] = { MOVIE_HIGH, MOVIE_MEDIUM, MOVIE_LOW };

    /* Without the movies, or a window, nothing is tried and nothing kept. */
    present = false;
    assert(begins() == MOVIE_LOW && saved == -1 && frames == 0);
    present = true;
    window = 0;
    assert(begins() == MOVIE_LOW && saved == -1 && frames == 0);
    window = 1280;
    for (unsigned i = 0; i < 3; i++) {
        saved = -1;
        limit = tiers[i];
        assert(begins() == (unsigned)limit && saved == limit && selected == limit);
    }
    /* Once found it is not looked for again. */
    frames = 0;
    movie_quality_find();
    assert(frames == 0);
    /* One slow frame does not cost a tier. */
    saved = -1;
    limit = MOVIE_HIGH;
    hiccup = 262;
    assert(begins() == MOVIE_HIGH);
    hiccup = 0;
    /* What was chosen holds, without a trial. */
    saved = MOVIE_ORIGINAL;
    assert(begins() == MOVIE_ORIGINAL && frames == 0);
    for (unsigned i = 0; i < 4; i++) {
        static const int next[] = { MOVIE_LOW, MOVIE_MEDIUM, MOVIE_HIGH, MOVIE_ORIGINAL };

        movie_quality_next();
        assert(movie_quality() == (unsigned)next[i] && saved == next[i] && selected == next[i]);
    }
    /* A GPU that has gone: the small net, what was chosen is kept, and the wide ones are passed over. */
    available = false;
    saved = MOVIE_HIGH;
    assert(begins() == MOVIE_LOW && saved == MOVIE_HIGH);
    movie_quality_next();
    assert(movie_quality() == MOVIE_ORIGINAL);
    movie_quality_next();
    assert(movie_quality() == MOVIE_LOW);
    /* A file with something else in it. */
    available = true;
    saved = 7;
    limit = MOVIE_MEDIUM;
    assert(begins() == MOVIE_MEDIUM);
    puts("movie quality: good");
    return 0;
}
