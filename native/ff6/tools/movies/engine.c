/*
 * engine.c: what the game's movie code asks of the engine, for the tools here: files, and jobs that are done at once.
 * There is no sound.
 */
#include <stdio.h>

#include "movie/movie.h"
#include "nshvc/nshvc.h"
#include "data/own_files.c"               /* which reads the movies by the files below */

#ifndef ASSETS
#define ASSETS ""
#endif

static FILE *stream;

nshvc_asset nshvc_asset_open(const char *name)
{
    char path[1024];

    snprintf(path, sizeof path, ASSETS "%s", name);
    stream = fopen(path, "rb");
    return (nshvc_asset){ stream != NULL };
}

u32 nshvc_asset_read(nshvc_asset asset, void *to, u32 size)
{
    (void)asset;
    return (u32)fread(to, 1, size, stream);
}

void nshvc_asset_close(nshvc_asset asset)
{
    (void)asset;
    fclose(stream);
}

void movie_sound_begin(void) {}
void movie_sound_off(void) {}
void movie_sound_add(u32 number, const u8 *sector)
{
    (void)number;
    (void)sector;
}

nshvc_job_group nshvc_jobs_begin(nshvc_job_fn job, void *context, u32 count)
{
    for (u32 n = 0; n < count; n++) {
        job(context, n);
    }
    return (nshvc_job_group){ 1 };
}

void nshvc_jobs_wait(nshvc_job_group group)
{
    (void)group;
}
