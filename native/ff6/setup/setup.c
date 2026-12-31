/* setup.c: the player's files checked, and the game's data made of them (setup.h). */
#include "setup.h"

#include <stdlib.h>
#include <string.h>

#include "convert/convert.h"
#include "convert/movies.h"
#include "files.h"
#include "places.h"
#include "sums.h"               /* made with a release: GAME_MD5, GAME_BONUS_MD5 (release/data.sh) */

enum { ROM_HEADER = 512, PART = 1 << 20 };

#define DISC_PROGRAM "SLUS_009.00"
#define MOVIES_MD5 "1866bc5e44301148955b1d1aaf953769"           /* of both, one behind the other */

/* The files of the data. */
#define GAME_DAT "game.dat"
#define STAMP "setup.txt"
#define WANTED "add-files.txt"          /* the player wants to add files */
static const char *const kept_name[SETUP_FILES] = {
    "american.rom", "japanese.rom", "american-advance.rom", "japanese-advance.rom", NULL
};

/* ---- the player's files ---- */

static const struct { const char *name, *title, *adds, *md5; uint32_t bytes; } k_file[SETUP_FILES] = {
    { "Final Fantasy III (USA) (Rev 1)", "Final Fantasy III (USA) (Rev 1): cartridge ROM",
      "Needed (.sfc or .smc): the game itself, and English.", "544311e104805e926083acf29ec664da", CARTRIDGE_BYTES },
    { "Final Fantasy VI (Japan)", "Final Fantasy VI (Japan): cartridge ROM",
      "Needed (.sfc or .smc): Japanese, which the pause screen switches to.", "97bf78e916b80f47cf35edf502be34dc", CARTRIDGE_BYTES },
    { "Final Fantasy VI Advance (USA)", "Final Fantasy VI Advance (USA): cartridge ROM",
      "If you have it and the next (.gba): adds the bonus content.", "d1c3d1798a3f347fbab41f151c99dece", ADVANCE_BYTES },
    { "Final Fantasy VI Advance (Japan)", "Final Fantasy VI Advance (Japan): cartridge ROM",
      "The bonus content is only added with both of them.", "09daf6531ded19b7921367084e439b2f", ADVANCE_BYTES },
    { "Final Fantasy Anthology: Final Fantasy VI (USA) (Rev 1)", "Final Fantasy Anthology (USA) (Rev 1): the Final Fantasy VI disc",
      "If you have it (.bin): adds the PlayStation version's two movies, 144 MB.", "5f5b379fb4e313923b89f8863c9d08a2", 0 },
};

const char *setup_file_title(int file) { return k_file[file].title; }
const char *setup_file_adds(int file) { return k_file[file].adds; }
const char *setup_file_md5(int file) { return k_file[file].md5; }
bool setup_file_needed(int file) { return file == SETUP_US || file == SETUP_JP; }

/* The MD5 of a whole file; false: it cannot be read, or this was cancelled. */
static bool md5_of_file(const char *path, char hex[33], void (*progress)(void *, double), void *ctx, volatile int *cancel)
{
    uint64_t size = su_file_size(path), at = 0;
    FILE *f = su_fopen(path, "rb");
    uint8_t *buf = malloc(PART), sum[16];
    su_md5 m;
    size_t n;
    bool ok = f != NULL && buf != NULL && size != 0;

    su_md5_init(&m);
    while (ok && (n = fread(buf, 1, PART, f)) > 0) {
        su_md5_update(&m, buf, n);
        at += n;
        if (progress != NULL) {
            progress(ctx, (double)at / (double)size);
        }
        ok = cancel == NULL || !*cancel;
    }
    ok = ok && at == size;
    if (f != NULL) {
        fclose(f);
    }
    free(buf);
    su_md5_final(&m, sum);
    su_md5_hex(sum, hex);
    return ok;
}

/* A cartridge's ROM of so many bytes, without a copier's header: free() it. NULL: the file is none of this size. */
static uint8_t *read_rom(const char *path, uint32_t bytes, bool *header)
{
    uint64_t size = su_file_size(path);
    size_t n = 0;
    uint8_t *p;

    *header = bytes == CARTRIDGE_BYTES && size == (uint64_t)bytes + ROM_HEADER;
    if ((size != bytes && !*header) || (p = su_read_file(path, &n)) == NULL) {
        return NULL;
    }
    if (n != size) {
        free(p);
        return NULL;
    }
    if (*header) {
        memmove(p, p + ROM_HEADER, bytes);
    }
    return p;
}

static bool rom_md5(const char *path, uint32_t bytes, char hex[33], bool *header)
{
    uint8_t *rom = read_rom(path, bytes, header);

    if (rom != NULL) {
        su_md5_of(rom, bytes, hex);
    }
    free(rom);
    return rom != NULL;
}

/* The PlayStation program on a disc's image; "": it is none. */
static void disc_program(const char *path, char out[64])
{
    FILE *f = su_fopen(path, "rb");

    if (f == NULL || !movies_disc_program(f, out, 64)) {
        out[0] = 0;
    }
    if (f != NULL) {
        fclose(f);
    }
}

int setup_file_of(const char *path)
{
    static const uint32_t sizes[] = { CARTRIDGE_BYTES, ADVANCE_BYTES };
    char is[64];
    bool header;
    int file;
    size_t i;

    for (i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        if (!rom_md5(path, sizes[i], is, &header)) {
            continue;
        }
        for (file = 0; file < SETUP_FILES; file++) {
            if (strcmp(is, k_file[file].md5) == 0) {
                return file;
            }
        }
        return -1;
    }
    disc_program(path, is);
    return strcmp(is, DISC_PROGRAM) == 0 ? SETUP_DISC : -1;
}

/* A version of the game, by the name that its cartridge has in its head: a changed copy, or one that is not supported. */
static bool is_a_version(const char *path, int file)
{
    static const struct { uint32_t at; const char *name; } title[] = {
        { 0xFFC0, "FINAL FANTASY 3" }, { 0xFFC0, "FINAL FANTASY 6" }, { 0xA0, "FF6ADVANCE" }
    };
    bool header, is = false;
    uint8_t *rom = file == SETUP_DISC ? NULL : read_rom(path, k_file[file].bytes, &header);
    size_t i;

    for (i = 0; rom != NULL && i < sizeof title / sizeof title[0]; i++) {
        is |= memcmp(rom + title[i].at, title[i].name, strlen(title[i].name)) == 0;
    }
    free(rom);
    return is;
}

/* The movies of a disc read through, a piece at a time, to files in `folder` ("<name>.new"), or to none if it is NULL; and
 * the sum of all. */
static bool read_movies(const char *path, const char *folder, char hex[33], void (*progress)(void *, double), void *ctx,
                        volatile int *cancel, char *error, size_t bytes)
{
    enum { SECTORS = 512 };
    FILE *disc = su_fopen(path, "rb"), *to = NULL;
    uint8_t *buf = malloc((size_t)SECTORS * MOVIE_SECTOR), sum[16];
    Movie movie[MOVIES];
    uint64_t total = 0, done = 0;
    bool ok = disc != NULL && buf != NULL && movies_find(disc, movie);
    su_md5 m;
    int i;

    su_md5_init(&m);
    if (ok) {
        total = movies_bytes(movie);
    } else {
        su_err(error, bytes, "The disc image has no movies that can be read.");
    }
    for (i = 0; ok && i < MOVIES; i++) {
        uint32_t left = movie[i].sectors;
        char name[SU_PATH], file[64];

        if (folder != NULL) {
            snprintf(file, sizeof file, "%s.new", movie[i].name);
            su_join(name, sizeof name, folder, file);
            to = su_fopen(name, "wb");
            if (to == NULL) {
                su_err(error, bytes, "%s cannot be written.", name);
                ok = false;
            }
        }
        ok = ok && su_seek(disc, (uint64_t)movie[i].first * MOVIE_SECTOR);
        while (ok && left != 0) {
            size_t n = (size_t)(left < SECTORS ? left : SECTORS) * MOVIE_SECTOR;

            if (cancel != NULL && *cancel) {
                ok = false;
            } else if (fread(buf, 1, n, disc) != n) {
                su_err(error, bytes, "The disc image ends too early, or cannot be read.");
                ok = false;
            } else if (to != NULL && fwrite(buf, 1, n, to) != n) {
                su_err(error, bytes, "%s cannot be written. Is there room left?", name);
                ok = false;
            } else {
                su_md5_update(&m, buf, n);
                left -= (uint32_t)(n / MOVIE_SECTOR);
                done += n;
                if (progress != NULL) {
                    progress(ctx, (double)done / (double)total);
                }
            }
        }
        if (to != NULL && fclose(to) != 0 && ok) {
            su_err(error, bytes, "%s cannot be written. Is there room left?", name);
            ok = false;
        }
        to = NULL;
    }
    if (disc != NULL) {
        fclose(disc);
    }
    free(buf);
    su_md5_final(&m, sum);
    su_md5_hex(sum, hex);
    return ok;
}

/* What a file that is neither a ROM nor a plain image of a disc is, when that can be told. */
static const char *other_kind(const char *path)
{
    static const struct { const char *is; size_t n; bool archive; } kind[] = {
        { "CISO", 4, false }, { "ZISO", 4, false }, { "MComprHD", 8, false }, { "ECM", 4, false }, { "\0PBP", 4, false },
        { "PK\3\4", 4, true }, { "7z\xbc\xaf", 4, true }, { "Rar!", 4, true }
    };
    uint8_t head[64] = { 0 };
    FILE *f = su_fopen(path, "rb");
    size_t n = f != NULL ? fread(head, 1, sizeof head - 1, f) : 0, i;

    if (f != NULL) {
        fclose(f);
    }
    for (i = 0; i < sizeof kind / sizeof kind[0]; i++) {
        if (n > 8 && memcmp(head, kind[i].is, kind[i].n) == 0) {
            return kind[i].archive ? "This is an archive. Unpack it and choose the file that is in it."
                                   : "This is a compressed disc image. Expand it to a .bin with the tool that made it, and choose that.";
        }
    }
    if (su_file_size(path) < 1 << 20 && strstr((char *)head, "FILE") != NULL && strstr((char *)head, "BINARY") != NULL) {
        return "This only says what is on the disc. Choose the .bin beside it.";
    }
    return NULL;
}

bool setup_check(const char *path, int file, SetupCheck *out, void (*progress)(void *, double), void *ctx, volatile int *cancel)
{
    char is[64] = "", why[256];
    const char *kind;
    bool header = false;
    int other;

    memset(out, 0, sizeof *out);
    if (!md5_of_file(path, out->md5, progress, ctx, cancel)) {
        out->md5[0] = 0;
        snprintf(out->note, sizeof out->note, "%s", cancel != NULL && *cancel ? "Not checked." : "The file could not be read.");
        return false;
    }
    if (strcmp(out->md5, k_file[file].md5) == 0) {
        return out->ok = true;
    }
    if (setup_file_needed(file) && rom_md5(path, k_file[file].bytes, is, &header) && strcmp(is, k_file[file].md5) == 0) {
        snprintf(out->note, sizeof out->note, "It has a copier's header, which is left out.");
        return out->ok = true;
    }
    if ((kind = other_kind(path)) != NULL) {
        snprintf(out->note, sizeof out->note, "%s", kind);
        return false;
    }
    other = setup_file_of(path);
    if (file == SETUP_DISC && (other < 0 || other == SETUP_DISC)
        && read_movies(path, NULL, is, NULL, NULL, cancel, why, sizeof why) && strcmp(is, MOVIES_MD5) == 0) {
        snprintf(out->note, sizeof out->note, "It is another image of the disc, with the same movies on it.");
        return out->ok = true;
    }
    if (other >= 0 && other != file) {
        snprintf(out->note, sizeof out->note, "This is %s, which has a place of its own.", k_file[other].name);
    } else if (other == SETUP_DISC) {
        snprintf(out->note, sizeof out->note, "This is the right disc, but the image is damaged or was changed.");
    } else if (is_a_version(path, file)) {
        snprintf(out->note, sizeof out->note, "This is another version of the game (the first American one, Rev 0, say), or a changed copy.");
    } else {
        disc_program(path, is);
        if (is[0]) {
            snprintf(out->note, sizeof out->note, "This is another PlayStation disc (%s).", is);
        } else {
            snprintf(out->note, sizeof out->note, file == SETUP_DISC ? "This is not %s, or no raw image of it (.bin)."
                                                                     : "This is not %s, or it is a changed copy.", k_file[file].name);
        }
    }
    return false;
}

void setup_check_text(int file, const char *name, const SetupCheck *check, char *out, size_t bytes)
{
    snprintf(out, bytes, "Expected MD5     %s\nYour file's MD5  %s\n%s %s %s%s%s", k_file[file].md5,
             check->md5[0] ? check->md5 : "unknown", check->ok ? "\xE2\x9C\x93" : "\xE2\x9C\x97", name,
             check->ok ? "matches" : setup_file_needed(file) ? "does not match" : "does not match and is left out",
             check->note[0] ? ". " : "", check->note);
}

/* ---- what is there ---- */

/* The movies, as movies_find puts them (the game has the names in src/movie/movie_stream.c). */
static const struct { const char *name; uint32_t sectors; } k_movie[MOVIES] = { { "opening.str", 29464 }, { "ending.str", 31800 } };

typedef struct Found {
    bool ready;                         /* it is whole, and this version's */
    bool game, bonus;                   /* game.dat is this version's; with the bonus content */
    bool has[SETUP_FILES];              /* what each of the player's files gave, whole */
    bool had[SETUP_FILES];              /* it was there, whole or not */
} Found;

static Found own;                       /* setup_look's */
static char other_data[SU_PATH];        /* another copy's data that is to be taken, "" */
static bool wanted;

static const char *stamp_text(bool bonus, bool movies, char out[256])
{
    snprintf(out, 256, "ff6 1\ngame.dat %s\nbonus %s\nmovies %s\n", bonus ? GAME_BONUS_MD5 : GAME_MD5,
             bonus ? "yes" : "no", movies ? "yes" : "no");
    return out;
}

static bool md5_is(const char *folder, const char *name, const char *md5)
{
    char path[SU_PATH], is[33];

    su_join(path, sizeof path, folder, name);
    return su_file_size(path) != 0 && md5_of_file(path, is, NULL, NULL, NULL) && strcmp(is, md5) == 0;
}

/* Both, one behind the other. */
static bool movies_are_right(const char *folder)
{
    uint8_t *buf = malloc(PART), sum[16];
    char path[SU_PATH], hex[33];
    bool ok = buf != NULL;
    su_md5 m;
    int i;

    su_md5_init(&m);
    for (i = 0; ok && i < MOVIES; i++) {
        FILE *f;
        size_t n;

        su_join(path, sizeof path, folder, k_movie[i].name);
        f = su_fopen(path, "rb");
        while (f != NULL && (n = fread(buf, 1, PART, f)) > 0) {
            su_md5_update(&m, buf, n);
        }
        ok = f != NULL && fclose(f) == 0;
    }
    free(buf);
    su_md5_final(&m, sum);
    su_md5_hex(sum, hex);
    return ok && strcmp(hex, MOVIES_MD5) == 0;
}

/* Custom imports use the native format, not the original asset fingerprint. */
static uint32_t custom_word(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static bool custom_game(const char *folder, bool *bonus)
{
    char path[SU_PATH];
    size_t n = 0;
    uint8_t *p;
    bool ok = false, has_bonus = false;
    uint32_t count, i;

    su_join(path, sizeof path, folder, GAME_DAT);
    if (su_file_size(path) < 24 || su_file_size(path) > 256u * 1024u * 1024u) {
        return false;
    }
    p = su_read_file(path, &n);
    if (p == NULL) {
        return false;
    }
    if (n < 24 || memcmp(p, "FF6DATA", 8) != 0 || custom_word(p + 8) != 2 || custom_word(p + 20) != n) {
        goto done;
    }
    count = custom_word(p + 16);
    if (count == 0 || count > (n - 24) / 60) {
        goto done;
    }
    for (i = 0; i < count; ++i) {
        const uint8_t *s = p + 24 + 60 * i;
        uint32_t lang = custom_word(s + 40), element = custom_word(s + 44);
        uint32_t items = custom_word(s + 48), at = custom_word(s + 52), bytes = custom_word(s + 56);
        if (memchr(s, 0, 40) == NULL || lang > 2 || element == 0 ||
            (uint64_t)element * items != bytes || at % 16 != 0 ||
            at < 24 + 60 * count || at > n || bytes > n - at) {
            goto done;
        }
        if (strcmp((const char *)s, "bonus_places") == 0 && lang != 2 && element == 4 && items == 2) {
            *bonus = custom_word(p + at) != 0;
            has_bonus = true;
        }
    }
    ok = has_bonus;
done:
    free(p);
    return ok;
}

static Found examine(const char *folder)
{
    char path[SU_PATH], said[256] = "", text[256], *stamp;
    Found f = { 0 };
    bool stamped;
    size_t n = 0;
    int i, there = 0, right = 0;

    if (!su_is_dir(folder)) {
        return f;
    }
    su_join(path, sizeof path, folder, STAMP);
    stamp = su_file_size(path) < sizeof said ? su_read_file(path, &n) : NULL;
    if (stamp != NULL) {
        memcpy(said, stamp, n);
        said[n] = 0;
        free(stamp);
    }
    stamped = strncmp(said, "ff6 ", 4) == 0;

    for (i = 0; i < SETUP_FILES; i++) {
        if (kept_name[i] != NULL) {
            su_join(path, sizeof path, folder, kept_name[i]);
            f.had[i] = su_exists(path);
            f.has[i] = f.had[i] && md5_is(folder, kept_name[i], k_file[i].md5);
        }
    }
    if (strstr(said, "bonus yes") != NULL) {
        f.had[SETUP_ADVANCE_US] = f.had[SETUP_ADVANCE_JP] = true;
    }
    for (i = 0; i < MOVIES; i++) {
        su_join(path, sizeof path, folder, k_movie[i].name);
        there += su_exists(path);
        right += su_file_size(path) == (uint64_t)k_movie[i].sectors * MOVIE_SECTOR;
    }
    f.had[SETUP_DISC] = there != 0 || strstr(said, "movies yes") != NULL;
    f.has[SETUP_DISC] = right == MOVIES && (strstr(said, "movies yes") != NULL || movies_are_right(folder));

    f.bonus = md5_is(folder, GAME_DAT, GAME_BONUS_MD5);
    f.game = f.bonus || md5_is(folder, GAME_DAT, GAME_MD5);
    f.ready = stamped && f.game && strcmp(said, stamp_text(f.bonus, f.has[SETUP_DISC], text)) == 0;
    /* Accept locally imported assets without a matching official MD5 or stamp. */
    if (!f.ready && custom_game(folder, &f.bonus)) {
        f.game = f.ready = true;
    }
    return f;
}

/* Data can be made of it, with all that it had. */
static bool makes_all(const Found *f)
{
    bool bonus = f->had[SETUP_ADVANCE_US] || f->had[SETUP_ADVANCE_JP];

    return f->has[SETUP_US] && f->has[SETUP_JP] && (f->has[SETUP_DISC] || !f->had[SETUP_DISC])
        && (!bonus || (f->has[SETUP_ADVANCE_US] && f->has[SETUP_ADVANCE_JP]));
}

int setup_look(void)
{
    char path[SU_PATH];
    const char *other;
    int i;

    if (setup_trouble() != NULL) {
        return SETUP_STUCK;
    }
    places_tidy_data();
    other_data[0] = 0;
    own = examine(setup_data());
    setup_data_path(WANTED, path, sizeof path);
    wanted = su_exists(path);
    if (own.ready) {
        return wanted ? SETUP_ASK : SETUP_READY;
    }
    if (makes_all(&own)) {
        return SETUP_RENEW;
    }
    for (i = 0; (other = places_other(i)) != NULL; i++) {
        Found f;

        su_join(path, sizeof path, other, "data");
        f = examine(path);
        if (f.ready || makes_all(&f)) {
            snprintf(other_data, sizeof other_data, "%s", path);
            return SETUP_RENEW;
        }
    }
    return SETUP_ASK;
}

bool setup_has(int file) { return own.has[file]; }

bool setup_has_all(void)
{
    int file;

    for (file = 0; file < SETUP_FILES && own.has[file]; file++) {
    }
    return file == SETUP_FILES;
}

bool setup_lost(int file) { return own.had[file] && !own.has[file]; }
bool setup_asked_for(void) { return wanted && own.ready; }

bool setup_can_go(const SetupChoice *choice)
{
    bool enough = true, good[SETUP_FILES], there[SETUP_FILES], any = false;
    int file;

    for (file = 0; file < SETUP_FILES; file++) {
        if (choice->checking[file]) {
            return false;
        }
        good[file] = choice->chosen[file] && choice->check[file].ok;
        there[file] = good[file] || own.has[file];
        enough &= there[file] || !setup_file_needed(file);
    }
    for (file = 0; file < SETUP_FILES; file++) {        /* (one of the two with the bonus content alone adds nothing) */
        any |= good[file] && ((file != SETUP_ADVANCE_US && file != SETUP_ADVANCE_JP)
                              || (there[SETUP_ADVANCE_US] && there[SETUP_ADVANCE_JP]));
    }
    return enough && (any || !own.ready);       /* (what is whole already is only added to) */
}

bool setup_want_files(void)
{
    char path[SU_PATH];

    setup_data_path(WANTED, path, sizeof path);
    return su_write_file(path, "The next start asks for more files.\n", 36);
}

void setup_want_no_files(void)
{
    char path[SU_PATH];

    setup_data_path(WANTED, path, sizeof path);
    su_rmtree(path);
    wanted = false;
}

/* ---- the work ---- */
typedef struct Job {
    SetupProgress progress;
    void *ctx;
    volatile int *cancel;
    char *error;
    size_t bytes;
    double from, to;                    /* the part of the whole that is under way */
} Job;

static void say(Job *job, double from, double to, const char *what)
{
    job->from = from;
    job->to = to;
    if (job->progress != NULL) {
        job->progress(job->ctx, from, what);
    }
}

static void further(void *ctx, double f)
{
    Job *job = ctx;

    if (job->progress != NULL) {
        job->progress(job->ctx, job->from + (job->to - job->from) * f, NULL);
    }
}

static bool cancelled(const Job *job) { return job->cancel != NULL && *job->cancel; }

/* "<name>.new" in the data's folder. */
static bool write_new(Job *job, const char *name, const void *p, size_t n)
{
    char path[SU_PATH], file[64];

    snprintf(file, sizeof file, "%s.new", name);
    setup_data_path(file, path, sizeof path);
    if (su_write_file(path, p, n) && su_file_size(path) == n) {
        return true;
    }
    su_err(job->error, job->bytes, "%s cannot be written. Is there room left?", path);
    return false;
}

/* What was written takes its place; one that was not written stays as it is. */
static bool put_in_place(Job *job, const char *name)
{
    char path[SU_PATH], made[SU_PATH], file[64];

    snprintf(file, sizeof file, "%s.new", name);
    setup_data_path(file, made, sizeof made);
    setup_data_path(name, path, sizeof path);
    if (!su_exists(made) || su_rename(made, path)) {
        return true;
    }
    su_err(job->error, job->bytes, "%s cannot be put in place.", path);
    return false;
}

static int drop_new(void *ctx, const char *path, const char *name)
{
    size_t n = strlen(name);

    (void)ctx;
    if (n > 4 && strcmp(name + n - 4, ".new") == 0) {
        su_rmtree(path);
    }
    return 1;
}

static bool finish(Job *job, bool bonus, bool movies)
{
    char path[SU_PATH], text[256];
    int i;

    setup_data_path(STAMP, path, sizeof path);
    su_rmtree(path);
    for (i = 0; i < SETUP_FILES; i++) {
        if (kept_name[i] != NULL && !put_in_place(job, kept_name[i])) {
            return false;
        }
    }
    for (i = 0; i < MOVIES; i++) {
        if (!put_in_place(job, k_movie[i].name)) {
            return false;
        }
    }
    if (!put_in_place(job, GAME_DAT)) {
        return false;
    }
    /* What is not whole and was not given again goes: the stamp says no more of it. */
    for (i = 0; !movies && i < MOVIES; i++) {
        setup_data_path(k_movie[i].name, path, sizeof path);
        su_rmtree(path);
    }
    for (i = SETUP_ADVANCE_US; !bonus && i <= SETUP_ADVANCE_JP; i++) {
        setup_data_path(kept_name[i], path, sizeof path);
        su_rmtree(path);
    }
    setup_want_no_files();
    stamp_text(bonus, movies, text);
    return write_new(job, STAMP, text, strlen(text)) && put_in_place(job, STAMP);
}

/* One of the cartridges, from the file that was chosen, which is then kept, or from what is here. */
static uint8_t *source(Job *job, const char *const *files, int file)
{
    const char *chosen = files != NULL && files[file] != NULL && files[file][0] ? files[file] : NULL;
    uint32_t bytes = k_file[file].bytes;
    char path[SU_PATH], is[33];
    uint8_t *p = NULL;
    bool header;

    if (chosen == NULL) {
        setup_data_path(kept_name[file], path, sizeof path);
        p = own.has[file] ? read_rom(path, bytes, &header) : NULL;
        if (p == NULL) {
            su_err(job->error, job->bytes, "%s has to be chosen.", k_file[file].name);
        }
        return p;
    }
    p = read_rom(chosen, bytes, &header);
    if (p != NULL) {
        su_md5_of(p, bytes, is);
    }
    if (p == NULL || strcmp(is, k_file[file].md5) != 0) {
        su_err(job->error, job->bytes, "The file chosen for %s is not the right one any more, or cannot be read.", k_file[file].name);
        free(p);
        return NULL;
    }
    if (!write_new(job, kept_name[file], p, bytes)) {
        free(p);
        return NULL;
    }
    return p;
}

static bool make_game(Job *job, const Cartridges *of)
{
    size_t n = 0;
    uint8_t *data = convert_cartridges(of, &n, further, job, job->error, job->bytes);
    char is[33];
    bool ok = false;

    if (data == NULL) {
        return false;
    }
    su_md5_of(data, n, is);
    if (strcmp(is, of->english_advance != NULL ? GAME_BONUS_MD5 : GAME_MD5) != 0) {
        su_err(job->error, job->bytes, "The data came out wrong (%s). Please report this.", is);
    } else {
        ok = write_new(job, GAME_DAT, data, n);
    }
    free(data);
    return ok;
}

static bool room_for(Job *job, uint64_t bytes)
{
    uint64_t there = su_free_space(setup_data());

    if (there == 0 || there >= bytes) {
        return true;
    }
    su_err(job->error, job->bytes, "There is not enough room: %lu MB are needed, and %lu MB are free.",
           (unsigned long)(bytes >> 20), (unsigned long)(there >> 20));
    return false;
}

/* Whether a file was chosen, or is here. */
static bool is_given(const char *const *files, int file)
{
    return own.has[file] || (files != NULL && files[file] != NULL && files[file][0]);
}

static bool make(Job *job, const char *const *files, double from)
{
    const char *disc = files != NULL && files[SETUP_DISC] != NULL && files[SETUP_DISC][0] ? files[SETUP_DISC] : NULL;
    double most = disc != NULL ? from + (1 - from) * 0.4 : 1;
    bool bonus = is_given(files, SETUP_ADVANCE_US) && is_given(files, SETUP_ADVANCE_JP), ok = true;
    uint8_t *rom[SETUP_DISC] = { NULL };
    char is[33];
    int file;

    if (!su_mkdirs(setup_data())) {
        su_err(job->error, job->bytes, "The folder %s cannot be made.", setup_data());
        return false;
    }
    su_each_file(setup_data(), "", drop_new, NULL);
    if (!room_for(job, (disc != NULL ? (uint64_t)200 : 50) << 20)) {
        return false;
    }
    say(job, from, most, "Making the game's data from the ROMs");
    for (file = SETUP_US; ok && file < SETUP_DISC; file++) {
        if (setup_file_needed(file) || bonus) {
            ok = (rom[file] = source(job, files, file)) != NULL;
        }
    }
    if (ok && !(own.game && own.bonus == bonus)) {
        ok = make_game(job, &(Cartridges){ rom[SETUP_US], rom[SETUP_JP], rom[SETUP_ADVANCE_US], rom[SETUP_ADVANCE_JP] });
    }
    for (file = SETUP_US; file < SETUP_DISC; file++) {
        free(rom[file]);
    }
    if (ok && disc != NULL) {
        say(job, most, 1, "Copying the movies from the disc");
        ok = read_movies(disc, setup_data(), is, further, job, job->cancel, job->error, job->bytes);
        if (ok && strcmp(is, MOVIES_MD5) != 0) {
            su_err(job->error, job->bytes, "The movies on the disc image are not as they should be.");
            ok = false;
        }
    }
    return ok && !cancelled(job) && finish(job, bonus, disc != NULL || own.has[SETUP_DISC]);
}

bool setup_work(const char *const files[SETUP_FILES], SetupProgress progress, void *ctx, volatile int *cancel, char *error,
                size_t bytes)
{
    Job job = { progress, ctx, cancel, error, bytes, 0, 1 };
    bool there = su_is_dir(setup_data());
    double from = 0;
    bool ok = true;

    error[0] = 0;
    if (files == NULL && other_data[0]) {
        say(&job, 0, 0.9, "Copying the game's data from the version played last");
        ok = places_take_data(other_data, further, &job, cancel, error, bytes);
        if (ok) {
            own = examine(setup_data());
            from = 0.9;
            other_data[0] = 0;
        }
    }
    if (ok && (files != NULL || !own.ready)) {
        ok = make(&job, files, from);
    }
    if (ok) {
        own = examine(setup_data());
        ok = own.ready;
        if (!ok) {
            su_err(error, bytes, "The data in %s is not as it was written. Is the disk in order?", setup_data());
        }
    }
    if (!ok) {
        su_each_file(setup_data(), "", drop_new, NULL);
        if (!there) {
            su_rmtree(setup_data());
        }
        if (cancelled(&job)) {
            error[0] = 0;
        } else if (error[0] == 0) {
            su_err(error, bytes, "It could not be done.");
        }
    } else if (progress != NULL) {
        progress(ctx, 1, NULL);
    }
    return ok;
}

/* ---- what the screens say ---- */
const char *setup_ask_title(void) { return setup_asked_for() ? SETUP_ADD_TITLE : SETUP_ASK_TITLE; }

const char *setup_ask_text(void)
{
    int file;

    if (setup_asked_for()) {
        return SETUP_ADD_TEXT;
    }
    for (file = 0; file < SETUP_FILES; file++) {
        if (setup_lost(file)) {
            return SETUP_LOST_TEXT;
        }
    }
    return SETUP_ASK_TEXT;
}

void setup_saves_text(char *out, size_t bytes)
{
    if (setup_folder()[0] == 0) {
        snprintf(out, bytes, "Your saved games and the game's data are inside the app: deleting the app deletes them. Updates keep them.");
    } else if (setup_is_beside()) {
        snprintf(out, bytes, "Your saved games are in %s. Deleting the game's folder deletes them and the game's data, so keep a copy "
#ifdef __APPLE__
                 "of \"" SETUP_GAME " Data\" if you do.", setup_saves());
#else
                 "of \"saves\" if you do.", setup_saves());
#endif
    } else {
        snprintf(out, bytes, "The game's own folder cannot be written, so your saved games are in %s. Once the game is in a folder that can "
                 "be, they are copied there.", setup_saves());
    }
}
