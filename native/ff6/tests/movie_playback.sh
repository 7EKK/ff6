#!/bin/sh
# Run from native/ff6. The net is models/restored.bin, or the file that is given.
set -eu
model=${1:-"$PWD/models/restored.bin"}
out=$(mktemp -d)
trap 'rm -f "$out/gpu.o" "$out/play"; rmdir "$out"' EXIT
cc -O3 -fobjc-arc -Isrc "-DMOVIE_MODEL=\"$model\"" -c src/movie/movie_gpu.m -o "$out/gpu.o"
cc -O3 -Wall -Wextra -DFF6_MOVIE_GPU -Isrc -I../../../nativeshvc/include tests/movie_playback.c tools/movies/engine.c \
    src/movie/movie_frame.c src/movie/movie_net.c src/movie/movie_motion.c src/movie/movie_smooth.c \
    src/movie/movie_stream.c "$out/gpu.o" -framework Metal -framework MetalPerformanceShaders -framework MetalPerformanceShadersGraph \
    -framework Foundation -o "$out/play"
cd assets
"$out/play"
