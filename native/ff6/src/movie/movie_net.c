/*
 * movie_net.c: a frame drawn anew at four times its size, by a net that has learnt these two movies. It runs on the GPU
 * (movie_gpu.h); what goes in is made here, and the picture from what comes out.
 *
 * It has seven layers. In each, every number of every dot is a sum over the numbers that the dot and its eight
 * neighbours had in the layer before, each times a weight. Between the layers those below nothing become nothing; at the
 * end the first layer's are added. The last layer makes 24 for a dot: the brightness of the sixteen dots that take its
 * place, and how the colour, which is there for two by two of those, differs from the picture's evenly enlarged. The
 * weights are in models/restored.bin.
 */
#include <stdatomic.h>
#include <string.h>

#include "movie/movie.h"
#include "movie/movie_gpu.h"
#include "nshvc/nshvc.h"

#ifdef FF6_MOVIE_GPU

enum { LAST_NUMBERS = MOVIE_GPU_OUTPUTS };

static void *graph;
static const MovieDot *middle_dots;     /* the frame's own numbers */
/* What was drawn last, as the net made it: its brightness, and its colour at half the size, blue and red. */
static float drawn_bright[MOVIE_NET_HEIGHT][MOVIE_NET_WIDTH];
static float drawn_colour[MOVIE_NET_HEIGHT / 2][MOVIE_NET_WIDTH / 2][2];
static float drawn_frames[MOVIE_NET_HEIGHT / 2][MOVIE_NET_WIDTH / 2];  /* how many frames it stands for, at that size */
/* What the net made of a frame: its numbers, how much of the picture drawn last stays in each quarter of a dot, and the
   colour of that picture there. */
static float settled[PICTURE_HEIGHT * MOVIE_WIDTH][LAST_NUMBERS], stays[PICTURE_HEIGHT * MOVIE_WIDTH][4];
static float last_colour[PICTURE_HEIGHT * MOVIE_WIDTH][8];
/* The frame's colour at twice the disc's size, in levels of 255. */
static float wide_red[MOVIE_NET_HEIGHT / 2][MOVIE_NET_WIDTH / 2], wide_blue[MOVIE_NET_HEIGHT / 2][MOVIE_NET_WIDTH / 2];
static u32 texels[MOVIE_NET_HEIGHT * MOVIE_NET_WIDTH];
static nshvc_job_group in_work;

/* A frame's dots, each number a part of white. */
static void take_dots(const MovieParts *parts, MovieDot *dots)
{
    for (unsigned y = 0; y < PICTURE_HEIGHT; y++) {
        float red[MOVIE_WIDTH], blue[MOVIE_WIDTH];
        unsigned first, second;
        float part = movie_between(y, 2, COLOUR_HEIGHT, &first, &second);

        movie_enlarge_row(parts->red[first], parts->red[second], part, COLOUR_WIDTH, 2, red);
        movie_enlarge_row(parts->blue[first], parts->blue[second], part, COLOUR_WIDTH, 2, blue);
        for (unsigned x = 0; x < MOVIE_WIDTH; x++) {
            *dots++ = (MovieDot){ {
                parts->rough[y][x] / 255.0f, parts->bright[y][x] / 255.0f, blue[x] / 255.0f, red[x] / 255.0f
            } };
        }
    }
}

/* A row of the colour at twice the picture's size, from that of the dots: the net learnt to add to this one. */
static void enlarge_dots(unsigned row, unsigned part_of_dot, float *to)
{
    float rows[2][MOVIE_WIDTH];
    unsigned at[2];
    float part = movie_between(row, 2, PICTURE_HEIGHT, &at[0], &at[1]);

    for (unsigned n = 0; n < 2; n++) {
        for (unsigned x = 0; x < MOVIE_WIDTH; x++) {
            rows[n][x] = 255.0f * middle_dots[at[n] * MOVIE_WIDTH + x].part[part_of_dot];
        }
    }
    movie_enlarge_row(rows[0], rows[1], part, MOVIE_WIDTH, 2, to);
}

/* The colour at twice the picture's size: evenly enlarged, what the net has of it, and what stays of the last one. */
static void make_colour(unsigned row)
{
    float *red = wide_red[row], *blue = wide_blue[row];

    enlarge_dots(row, 2, blue);
    enlarge_dots(row, 3, red);
    for (unsigned x = 0; x < MOVIE_NET_WIDTH / 2; x++) {
        unsigned dot = row / 2 * MOVIE_WIDTH + x / 2, quarter = row % 2 * 2 + x % 2;
        const float *made = settled[dot] + NET_TIMES * NET_TIMES + 2 * quarter;

        blue[x] += 255.0f * made[0];
        red[x] += 255.0f * made[1];
        blue[x] += stays[dot][quarter] * (255.0f * last_colour[dot][2 * quarter] - blue[x]);
        red[x] += stays[dot][quarter] * (255.0f * last_colour[dot][2 * quarter + 1] - red[x]);
        drawn_colour[row][x][0] = blue[x] / 255.0f;
        drawn_colour[row][x][1] = red[x] / 255.0f;
    }
}

/* A row of the large picture. */
static void make_row(unsigned row)
{
    float bright[MOVIE_NET_WIDTH], red[MOVIE_NET_WIDTH], blue[MOVIE_NET_WIDTH];
    unsigned first, second;
    float part = movie_between(row, 2, MOVIE_NET_HEIGHT / 2, &first, &second);

    for (unsigned x = 0; x < MOVIE_NET_WIDTH; x++) {
        const float *made = settled[row / NET_TIMES * MOVIE_WIDTH + x / NET_TIMES];

        drawn_bright[row][x] = made[row % NET_TIMES * NET_TIMES + x % NET_TIMES];
        bright[x] = 255.0f * drawn_bright[row][x];
    }
    movie_enlarge_row(wide_red[first], wide_red[second], part, MOVIE_NET_WIDTH / 2, 2, red);
    movie_enlarge_row(wide_blue[first], wide_blue[second], part, MOVIE_NET_WIDTH / 2, 2, blue);
    movie_join_row(bright, red, blue, MOVIE_NET_WIDTH, texels + row * MOVIE_NET_WIDTH);
}

/*
 * The net sees more than a frame. Beside its own numbers a dot gets those of the two frames before and the two
 * after, each laid over this one along its motion (movie_motion.c), and the picture that was drawn last, laid over it in
 * the same way: sixteen of brightness and four times two of colour. So what the packing did to one frame alone is
 * outvoted, and an outline is drawn where it was drawn before.
 *
 * With the picture drawn last goes, for each quarter of a dot, how many frames it stands for. What is shown is the mean
 * of it and what the net draws, each for as many frames as it stands for, where the frames are so alike that it still
 * holds (likeness). So a drawing that stands becomes the mean of all its frames, and one that changes begins anew at
 * once. The net was taught with this. Where neighbouring cells moved differently the picture drawn last is torn: the
 * net still sees it, but it stands for nothing, because its steps would show along every outline there.
 */
enum { AROUND = 2, WINDOW = 2 * AROUND + 1, NEIGHBOURS = 2 * AROUND, CELLS = MOVIE_WIDTH / MOVIE_CELL
       * ((PICTURE_HEIGHT + MOVIE_CELL - 1) / MOVIE_CELL) };
enum { FRAMES_IN = WINDOW * MOVIE_DOT_PARTS, DOT_INPUTS = FRAMES_IN + LAST_NUMBERS + 4 };
_Static_assert((int)NEIGHBOURS == (int)MOVIE_DESKS && (int)DOT_INPUTS == (int)MOVIE_GPU_INPUTS
               && (int)LAST_NUMBERS == (int)MOVIE_GPU_OUTPUTS, "a desk for each neighbour, and the net's numbers");
enum { MOST_FRAMES = 16 };              /* that the picture drawn last can stand for; tools/movies/net.py has it too */
/* The neighbours in the order the net was taught; the first is the frame that was drawn last. */
static const int neighbours[NEIGHBOURS] = { -1, 1, -2, 2 };

typedef struct Seen { Movie movie; u32 number; MovieParts parts; MovieDot dots[PICTURE_HEIGHT * MOVIE_WIDTH]; } Seen;
static Seen seen[WINDOW];
static const Seen *around[NEIGHBOURS], *middle;
static MovieWay ways[CELLS];                            /* to the frame before */
static float *input;
static atomic_uint neighbours_left;
static bool failed, goes_on;
static Movie drawn_movie;
static u32 drawn_number;

static Seen *seen_frame(Movie movie, u32 number)
{
    static u32 pixels[MOVIE_WIDTH * MOVIE_HEIGHT];
    Seen *frame = &seen[number % WINDOW];
    const u8 *data;
    u32 size;

    if (frame->movie == movie && frame->number == number) {
        return frame;
    }
    data = movie_stream_frame(number, &size);
    if (data == NULL || size < 8) {
        return NULL;
    }
    movie_frame_unpack(data, size, pixels);
    movie_smooth(pixels + movie_picture_top(movie, number) * MOVIE_WIDTH, movie_frame_coarse(data, size), &frame->parts);
    take_dots(&frame->parts, frame->dots);
    frame->movie = movie;
    frame->number = number;
    return frame;
}

/* Only the game's thread reads the stream. The frames are the workers' until movie_net_end. A movie that goes on
   unpacks one new frame a time. */
const MovieParts *movie_window_frame(Movie movie, u32 number)
{
    const Seen *frame = seen_frame(movie, number);

    return frame == NULL ? NULL : &frame->parts;
}

static bool look_around(Movie movie, u32 number)
{
    middle = seen_frame(movie, number);
    if (middle == NULL) {
        return false;
    }
    middle_dots = middle->dots;
    for (unsigned n = 0; n < NEIGHBOURS; n++) {
        s32 there = (s32)number + neighbours[n];

        around[n] = there < 1 ? NULL : seen_frame(movie, (u32)there);
    }
    goes_on = !failed && around[0] != NULL && drawn_movie == movie && drawn_number + 1 == number;
    drawn_movie = movie;
    drawn_number = number;
    return true;
}

static int within(int at, int most)
{
    return at < 0 ? 0 : at > most ? most : at;
}

/* Each number becomes the mean of those round it, `near` to each side. */
static void mean_round(float *plane, int near)
{
    static float rows[PICTURE_HEIGHT][MOVIE_WIDTH];
    const float share = 1.0f / ((2 * near + 1) * (2 * near + 1));

    for (int y = 0; y < PICTURE_HEIGHT; y++) {
        memset(rows[y], 0, sizeof rows[y]);
        for (int from = y - near; from <= y + near; from++) {
            const float *row = plane + within(from, PICTURE_HEIGHT - 1) * MOVIE_WIDTH;

            for (int x = 0; x < MOVIE_WIDTH; x++) {
                rows[y][x] += row[x];
            }
        }
    }
    for (int y = 0; y < PICTURE_HEIGHT; y++) {
        float *to = plane + y * MOVIE_WIDTH;

        memset(to, 0, MOVIE_WIDTH * sizeof *to);
        for (int from = -near; from <= near; from++) {
            for (int x = 0; x < MOVIE_WIDTH; x++) {
                to[x] += share * rows[y][within(x + from, MOVIE_WIDTH - 1)];
            }
        }
    }
}

/* Where a cell has moved and one round it has not moved with it. And where a cell seems to stand but several round it
   drift, for then it most likely does too. */
static void find_tears(bool *torn)
{
    enum { ACROSS = MOVIE_WIDTH / MOVIE_CELL, DOWN = CELLS / ACROSS, DRIFT = 4, DRIFTING = 3 };

    for (int row = 0; row < DOWN; row++) {
        for (int column = 0; column < ACROSS; column++) {
            MovieWay way = ways[row * ACROSS + column];
            unsigned drifting = 0;
            bool apart = false;

            for (int n = 0; n < 9; n++) {
                MovieWay other = ways[within(row + n / 3 - 1, DOWN - 1) * ACROSS + within(column + n % 3 - 1, ACROSS - 1)];

                apart |= other.x != way.x || other.y != way.y;
                drifting += (other.x != 0 || other.y != 0) && other.x >= -DRIFT && other.x <= DRIFT
                            && other.y >= -DRIFT && other.y <= DRIFT;
            }
            torn[row * ACROSS + column] = apart && (way.x != 0 || way.y != 0 || drifting >= DRIFTING);
        }
    }
}

/* How much of its count each dot of the picture drawn last keeps: nothing in a torn cell, and less than all beside one,
   or its square edge would show in an even sky. */
static void find_whole(float *whole)
{
    static float round[PICTURE_HEIGHT * MOVIE_WIDTH];
    static bool torn[CELLS];

    find_tears(torn);
    for (unsigned dot = 0; dot < PICTURE_HEIGHT * MOVIE_WIDTH; dot++) {
        unsigned x = dot % MOVIE_WIDTH, y = dot / MOVIE_WIDTH;

        whole[dot] = torn[y / MOVIE_CELL * (MOVIE_WIDTH / MOVIE_CELL) + x / MOVIE_CELL] ? 0.0f : 1.0f;
    }
    memcpy(round, whole, sizeof round);
    mean_round(round, 2);
    for (unsigned dot = 0; dot < PICTURE_HEIGHT * MOVIE_WIDTH; dot++) {
        whole[dot] *= round[dot] > 0.5f ? 2.0f * round[dot] - 1.0f : 0.0f;
    }
}

/* The picture drawn last, laid over this frame. A way is in quarters of a dot, so in whole dots of the large picture.
   Where there is none, the frame itself stands for it. */
static void carry_on(void)
{
    static float whole[PICTURE_HEIGHT * MOVIE_WIDTH];

    if (goes_on) {
        find_whole(whole);
    }
    for (int y = 0; y < PICTURE_HEIGHT; y++) {
        for (int x = 0; x < MOVIE_WIDTH; x++) {
            const MovieDot *dot = &middle->dots[y * MOVIE_WIDTH + x];
            MovieWay way = ways[y / MOVIE_CELL * (MOVIE_WIDTH / MOVIE_CELL) + x / MOVIE_CELL];
            float *to = input + (y * MOVIE_WIDTH + x) * DOT_INPUTS + FRAMES_IN;

            if (!goes_on || way.x == MOVIE_NOWHERE) {
                for (int n = 0; n < NET_TIMES * NET_TIMES; n++) {
                    *to++ = dot->part[1];
                }
                for (int n = 0; n < 4; n++) {
                    *to++ = dot->part[2];
                    *to++ = dot->part[3];
                }
                memset(to, 0, 4 * sizeof *to);
                continue;
            }
            for (int j = 0; j < NET_TIMES; j++) {
                const float *row = drawn_bright[within(NET_TIMES * y + j + way.y, MOVIE_NET_HEIGHT - 1)];

                for (int i = 0; i < NET_TIMES; i++) {
                    *to++ = row[within(NET_TIMES * x + i + way.x, MOVIE_NET_WIDTH - 1)];
                }
            }
            for (int j = 0; j < 2; j++) {
                const float (*row)[2] = drawn_colour[within(2 * y + j + ((way.y + 1) >> 1), MOVIE_NET_HEIGHT / 2 - 1)];

                for (int i = 0; i < 2; i++) {
                    const float *colour = row[within(2 * x + i + ((way.x + 1) >> 1), MOVIE_NET_WIDTH / 2 - 1)];

                    *to++ = colour[0];
                    *to++ = colour[1];
                }
            }
            for (int j = 0; j < 2; j++) {
                const float *row = drawn_frames[within(2 * y + j + ((way.y + 1) >> 1), MOVIE_NET_HEIGHT / 2 - 1)];

                for (int i = 0; i < 2; i++) {
                    *to++ = whole[y * MOVIE_WIDTH + x] / MOST_FRAMES
                            * row[within(2 * x + i + ((way.x + 1) >> 1), MOVIE_NET_WIDTH / 2 - 1)];
                }
            }
        }
    }
}

/* How well the picture drawn last fits this frame, for each dot: SURE where nothing differs, less the more it does, and
   -SURE at most. Two things tell, brightness and colour together: the frame before, laid over this one, in the mean of
   five by five dots; and the picture itself beside what the net now draws, in that of three by three. The second finds
   a drift too slow to show between two frames, before it adds up to a slip. */
enum { KINDS = 3 };
static const float sure_most = 20.0f, frames_apart = 4.0f, slipped = 6.0f;
static float likeness[PICTURE_HEIGHT * MOVIE_WIDTH];

/* The mean of the four dots that evenly enlarging the colour makes of one: three quarters of its own, and an eighth of
   each neighbour's, across and down. */
static float even_colour(unsigned x, unsigned y, unsigned part)
{
    static const float weights[3] = { 0.125f, 0.75f, 0.125f };
    float sum = 0.0f;

    for (int j = 0; j < 3; j++) {
        const MovieDot *row = middle->dots + within((int)y + j - 1, PICTURE_HEIGHT - 1) * MOVIE_WIDTH;

        for (int i = 0; i < 3; i++) {
            sum += weights[j] * weights[i] * row[within((int)x + i - 1, MOVIE_WIDTH - 1)].part[part];
        }
    }
    return sum;
}

static void find_likeness(const float *output)
{
    enum { BRIGHT = NET_TIMES * NET_TIMES };
    static float frames[KINDS][PICTURE_HEIGHT * MOVIE_WIDTH], slip[KINDS][PICTURE_HEIGHT * MOVIE_WIDTH];

    for (unsigned dot = 0; dot < PICTURE_HEIGHT * MOVIE_WIDTH; dot++) {
        const float *now = input + dot * DOT_INPUTS + 1, *before = now + MOVIE_DOT_PARTS;
        const float *last = input + dot * DOT_INPUTS + FRAMES_IN, *made = output + dot * LAST_NUMBERS;
        float bright = 0.0f, colour[2] = { 0.0f, 0.0f };

        for (unsigned n = 0; n < BRIGHT; n++) {
            bright += last[n] - made[n];
        }
        for (unsigned n = 0; n < 8; n++) {
            colour[n % 2] += last[BRIGHT + n] - made[BRIGHT + n];
        }
        slip[0][dot] = bright / BRIGHT;
        for (unsigned n = 0; n < 2; n++) {
            slip[1 + n][dot] = 0.25f * colour[n] - even_colour(dot % MOVIE_WIDTH, dot / MOVIE_WIDTH, 2 + n);
        }
        for (unsigned kind = 0; kind < KINDS; kind++) {
            frames[kind][dot] = before[kind] - now[kind];
        }
    }
    for (unsigned kind = 0; kind < KINDS; kind++) {
        mean_round(frames[kind], 2);
        mean_round(slip[kind], 1);
    }
    for (unsigned dot = 0; dot < PICTURE_HEIGHT * MOVIE_WIDTH; dot++) {
        float between = 0.0f, from_drawn = 0.0f, apart;

        for (unsigned kind = 0; kind < KINDS; kind++) {
            between += __builtin_fabsf(frames[kind][dot]);
            from_drawn += __builtin_fabsf(slip[kind][dot]);
        }
        between *= 255.0f / frames_apart;
        from_drawn *= 255.0f / slipped;
        apart = between > from_drawn ? between : from_drawn;
        likeness[dot] = sure_most * (apart > 2.0f ? -1.0f : 1.0f - apart);
    }
}

/* What the net made of a frame, and the picture drawn last with it for as many frames as that still stands for. */
static void settle(const float *output)
{
    enum { BRIGHT = NET_TIMES * NET_TIMES };

    find_likeness(output);
    for (unsigned dot = 0; dot < PICTURE_HEIGHT * MOVIE_WIDTH; dot++) {
        const float *made = output + dot * LAST_NUMBERS, *last = input + dot * DOT_INPUTS + FRAMES_IN;
        unsigned x = dot % MOVIE_WIDTH, y = dot / MOVIE_WIDTH;

        for (unsigned n = 0; n < 4; n++) {
            float sure = likeness[dot];
            float holds = 0.5f + 0.5f * sure / (1.0f + (sure < 0.0f ? -sure : sure));
            float frames = holds * MOST_FRAMES * last[LAST_NUMBERS + n];

            stays[dot][n] = frames / (frames + 1.0f);
            drawn_frames[2 * y + n / 2][2 * x + n % 2] = frames + 1.0f < MOST_FRAMES ? frames + 1.0f : MOST_FRAMES;
        }
        for (unsigned n = 0; n < BRIGHT; n++) {
            settled[dot][n] = made[n] + stays[dot][n / 8 * 2 + n % 4 / 2] * (last[n] - made[n]);
        }
        memcpy(settled[dot] + BRIGHT, made + BRIGHT, 8 * sizeof(float));
        memcpy(last_colour[dot], last + BRIGHT, sizeof last_colour[dot]);
    }
}

static void lay_neighbour(unsigned n)
{
    MovieWay found[CELLS];
    float *to = input + (n + 1) * MOVIE_DOT_PARTS;

    if (around[n] == NULL) {
        for (unsigned dot = 0; dot < PICTURE_HEIGHT * MOVIE_WIDTH; dot++) {
            memcpy(to + dot * DOT_INPUTS, &middle->dots[dot], sizeof(MovieDot));
        }
        return;
    }
    movie_motion(n, middle->parts.bright[0], around[n]->parts.bright[0], MOVIE_WIDTH, PICTURE_HEIGHT, found);
    movie_lay_over(middle->dots, around[n]->dots, found, MOVIE_WIDTH, PICTURE_HEIGHT, to, DOT_INPUTS);
    if (n == 0) {
        memcpy(ways, found, sizeof ways);
    }
}

/* A job for each neighbour. The one that is done last goes on alone, with the net and the picture. */
static void make_frame(void *context, u32 number)
{
    const float *output;

    (void)context;
    lay_neighbour(number);
    if (atomic_fetch_sub(&neighbours_left, 1) != 1) {
        return;
    }
    for (unsigned dot = 0; dot < PICTURE_HEIGHT * MOVIE_WIDTH; dot++) {
        memcpy(input + dot * DOT_INPUTS, &middle->dots[dot], sizeof(MovieDot));
    }
    carry_on();
    output = movie_gpu_run(graph);
    failed = output == NULL;
    if (failed) {
        return;
    }
    settle(output);
    for (unsigned row = 0; row < MOVIE_NET_HEIGHT / 2; row++) {
        make_colour(row);
    }
    for (unsigned row = 0; row < MOVIE_NET_HEIGHT; row++) {
        make_row(row);
    }
}

void movie_net_close(void)
{
    movie_net_end();
    movie_gpu_free(graph);
    graph = NULL;
}

bool movie_net_open(void)
{
    if (graph == NULL) {
        drawn_movie = MOVIE_NONE;
        failed = false;
        graph = movie_gpu_new(MOVIE_WIDTH, PICTURE_HEIGHT, &input);
    }
    return graph != NULL;
}

void movie_net_begin(Movie movie, u32 number)
{
    movie_net_end();
    failed = graph == NULL || !look_around(movie, number);
    if (!failed) {
        atomic_store(&neighbours_left, NEIGHBOURS);
        in_work = nshvc_jobs_begin(make_frame, NULL, NEIGHBOURS);
    }
}

const u32 *movie_net_end(void)
{
    nshvc_jobs_wait(in_work);
    in_work.id = 0;
    return failed ? NULL : texels;
}
#else
/* A build without a picture. */
bool movie_net_open(void)
{
    return false;
}

void movie_net_close(void)
{
}

const MovieParts *movie_window_frame(Movie movie, u32 number)
{
    (void)movie;
    (void)number;
    return NULL;
}

void movie_net_begin(Movie movie, u32 number)
{
    (void)movie;
    (void)number;
}

const u32 *movie_net_end(void)
{
    return NULL;
}
#endif
