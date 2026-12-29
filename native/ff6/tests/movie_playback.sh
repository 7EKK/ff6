#!/bin/sh
# Run from native/ff6. An optional directory contains f96.bin and f160.bin.
set -eu
dir=${1:-"$PWD/models"}
out=$(mktemp -d)
trap 'rm -f "$out/gpu.o" "$out/play"; rmdir "$out"' EXIT
cc -O3 -fobjc-arc -Isrc "-DMODEL_DIR=\"$dir/\"" -c src/movie/movie_gpu.m -o "$out/gpu.o"
cc -O3 -Wall -Wextra -DFF6_MOVIE_GPU -Isrc -I../../../nativeshvc/include tests/movie_playback.c tools/movies/engine.c \
    src/movie/movie_frame.c src/movie/movie_net.c src/movie/movie_motion.c src/movie/movie_smooth.c \
    src/movie/movie_stream.c "$out/gpu.o" -framework Metal -framework MetalPerformanceShaders -framework MetalPerformanceShadersGraph \
    -framework Foundation -o "$out/play"
cd assets
for width in 160 96 16; do
    echo "width $width"
    "$out/play" "$width"
done
