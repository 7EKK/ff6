/*
 * movie_quality.c: whether the movies play, and whether they are drawn anew. The net asks much of a GPU, so before the
 * first movie shows it is tried whether this device keeps up with it. That is done at each start of the game, until
 * something is chosen in the pause screen: only a choice is kept, in a file of its own beside the settings.
 */
#include "movie/movie.h"
#include "nshvc/nshvc.h"

/* The frames of the opening that are tried. The first only warms up. The net sees two frames on either side. */
enum { FIRST = 260, LAST = FIRST + 6, SEEN_BEYOND = 2 };
/* The time read for. The reader keeps ten frames around it: from FIRST - 1 to what the last one sees. */
enum { READ_FOR = FIRST + 2 };
/* Of the 67 ms that a frame shows. The rest is for the game and whatever else goes on. */
static const double most_ms = 50.0;
static const char preference[] = "cinematic.sav";

static MovieQuality quality = MOVIE_ORIGINAL;
static bool is_found;                   /* chosen, or tried */

MovieQuality movie_quality(void)
{
    return quality;
}

bool movie_quality_offered(void)
{
    static bool is_looked_for, any;

    if (!is_looked_for) {
        is_looked_for = true;
        any = movie_is_there(MOVIE_OPENING) || movie_is_there(MOVIE_ENDING);
    }
    return any;
}

void movie_quality_start(void)
{
    u8 saved;

    if (nshvc_save_read(preference, &saved, sizeof saved) == sizeof saved && saved < MOVIE_QUALITIES) {
        quality = (MovieQuality)saved;
        is_found = quality != MOVIE_RESTORED;
    }
}

/* Two frames may take longer: something else at work in that moment must not decide it. */
static bool keeps_up(void)
{
    unsigned late = 0;

    for (u32 number = FIRST; number <= LAST; number++) {
        double start = nshvc_seconds();

        if (movie_window_frame(MOVIE_OPENING, number) == NULL) {
            return false;
        }
        movie_net_begin(MOVIE_OPENING, number);
        if (movie_net_end() == NULL) {
            return false;
        }
        late += number > FIRST && (nshvc_seconds() - start) * 1000.0 > most_ms;
        if (late > 2) {                 /* a slow device is not kept waiting for the rest */
            return false;
        }
    }
    return true;
}

static bool sample_is_whole(void)
{
    movie_stream_to(MOVIE_OPENING, READ_FOR * UPDATES_A_FRAME);
    for (u32 number = FIRST; number <= LAST + SEEN_BEYOND; number++) {
        u32 size;

        if (movie_stream_frame(number, &size) == NULL) {
            return false;
        }
    }
    return true;
}

void movie_quality_find(void)
{
    if (is_found) {
        return;
    }
    is_found = true;
    if (quality == MOVIE_RESTORED) {    /* the player's choice holds, however long a frame takes */
        quality = movie_net_open() ? MOVIE_RESTORED : MOVIE_ORIGINAL;
        return;
    }
    /* Without a window nobody looks, and a file that is not whole says nothing about the device. */
    if (nshvc_display_info().width <= 0 || !movie_is_there(MOVIE_OPENING)) {
        return;
    }
    if (sample_is_whole() && movie_net_open()) {
        if (keeps_up()) {
            quality = MOVIE_RESTORED;
        } else {
            movie_net_close();
        }
    }
    movie_stream_close();
}

void movie_quality_next(void)
{
    u8 saved;

    movie_quality_find();
    if (quality == MOVIE_ORIGINAL && movie_net_open()) {
        quality = MOVIE_RESTORED;
    } else if (quality == MOVIE_OFF) {
        quality = MOVIE_ORIGINAL;
    } else {                            /* a GPU that has not the net has no picture restored */
        movie_net_close();
        quality = MOVIE_OFF;
    }
    saved = (u8)quality;
    nshvc_save_write(preference, &saved, sizeof saved);
}
