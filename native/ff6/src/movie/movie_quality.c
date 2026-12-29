/*
 * movie_quality.c: which net draws the movies. The wide ones ask much of a GPU, so before the first movie shows it is
 * tried which of them this device can keep up with. What was found, or chosen in the pause screen since, is kept in a
 * file of its own beside the settings.
 */
#include "movie/movie.h"
#include "nshvc/nshvc.h"

static unsigned quality = MOVIE_LOW;

unsigned movie_quality(void)
{
    return quality;
}

#ifdef FF6_MOVIE_GPU
/* The frames of the opening that are tried. The first only warms up. The nets see two frames on either side. */
enum { FIRST = 260, LAST = FIRST + 6, SEEN_BEYOND = 2 };
/* The time read for. The reader keeps ten frames around it: from FIRST - 1 to what the last one sees. */
enum { READ_FOR = FIRST + 2 };
/* Of the 67 ms that a frame shows. The rest is for the game and whatever else goes on. */
static const double most_ms = 50.0;
static const char preference[] = "cinematic.sav";
static bool is_found;

static void keep(void)
{
    u8 saved = (u8)quality;

    nshvc_save_write(preference, &saved, sizeof saved);
}

/* One frame may take longer: the choice is kept, so something else at work in that moment must not decide it. */
static bool keeps_up(unsigned width)
{
    unsigned late = 0;

    if (!movie_net_select(width)) {
        return false;
    }
    for (u32 number = FIRST; number <= LAST; number++) {
        double start = nshvc_seconds();
        const MovieParts *parts = movie_window_frame(MOVIE_OPENING, number);

        if (parts == NULL) {
            return false;
        }
        movie_net_begin(parts, MOVIE_OPENING, number);
        if (movie_net_end() == NULL) {
            return false;
        }
        late += number > FIRST && (nshvc_seconds() - start) * 1000.0 > most_ms;
    }
    return late <= 1;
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

static bool is_a_quality(u8 saved)
{
    return saved == MOVIE_ORIGINAL || saved == MOVIE_LOW || saved == MOVIE_MEDIUM || saved == MOVIE_HIGH;
}

bool movie_quality_offered(void)
{
    return movie_shows();
}

void movie_quality_find(void)
{
    u8 saved;

    if (is_found) {
        return;
    }
    is_found = true;
    if (nshvc_save_read(preference, &saved, sizeof saved) == sizeof saved && is_a_quality(saved)) {
        quality = movie_net_select(saved) ? saved : MOVIE_LOW;
        return;
    }
    /* Without a window nobody looks, and a file that is not whole says nothing about the device. */
    if (nshvc_display_info().width <= 0 || !movie_is_there(MOVIE_OPENING)) {
        return;
    }
    if (sample_is_whole()) {
        quality = keeps_up(MOVIE_HIGH) ? MOVIE_HIGH : keeps_up(MOVIE_MEDIUM) ? MOVIE_MEDIUM : MOVIE_LOW;
        keep();
    }
    if (quality == MOVIE_LOW) {
        movie_net_select(MOVIE_LOW);
    }
    movie_stream_close();
}

void movie_quality_next(void)
{
    static const u8 order[] = { MOVIE_ORIGINAL, MOVIE_LOW, MOVIE_MEDIUM, MOVIE_HIGH };
    unsigned at = 0;

    while (order[at] != quality) {
        at++;
    }
    is_found = true;
    do {                                /* one that the GPU has not is passed over */
        at = (at + 1) % sizeof order;
    } while (!movie_net_select(order[at]));
    quality = order[at];
    keep();
}
#else
bool movie_quality_offered(void)
{
    return false;
}

void movie_quality_find(void)
{
}

void movie_quality_next(void)
{
}
#endif
