#!/bin/sh
# data.sh TREE OUT: what a release needs so that its setup can tell whether the data it made of the player's own copies is
# right, and none of that data itself (native/ff6/setup):
#
#   OUT/sums.h     the MD5 of game.dat, without the bonus content and with it: the setup checks its own by them
#   OUT/made/      both game.dat, for the tests and for check_payload.py. They are never packed
#
# The setup's converter makes them here, from your ROMs, and what it made is compared with what the Python one
# (native/ff6/tools/convert.py) makes, byte for byte. It is kept in OUT, and made again only when a file it is made with has
# changed.
#   env: FF6_REFERENCES   the folder with the ROMs (default: TREE/references)
set -eu
TREE=$(cd "$1" && pwd)
mkdir -p "$2"
OUT=$(cd "$2" && pwd)
REF=${FF6_REFERENCES:-$TREE/references}
GAME=$TREE/native/ff6
export PYTHONDONTWRITEBYTECODE=1
rom() {                                 # by its MD5, whatever it is called
    for f in "$REF"/*; do
        [ ! -f "$f" ] || [ "$(md5 -q "$f")" != "$1" ] || { printf '%s\n' "$f"; return 0; }
    done
    echo "data.sh: there is no ROM with the MD5 $1 in $REF" >&2
    return 1
}
US=$(rom 544311e104805e926083acf29ec664da)
JP=$(rom 97bf78e916b80f47cf35edf502be34dc)
ADVANCE_US=$(rom d1c3d1798a3f347fbab41f151c99dece)
ADVANCE_JP=$(rom 09daf6531ded19b7921367084e439b2f)
IS=$({ cat "$0"; cd "$GAME" && find setup/convert setup/files.[ch] setup/md5.c setup/tools tools/convert.py tools/convert \
       -type f ! -name '*.pyc' | LC_ALL=C sort | while IFS= read -r f; do echo "$f"; cat "$f"; done; } | md5 -q)
if [ -f "$OUT/of" ] && [ "$(cat "$OUT/of")" = "$IS" ]; then
    echo "the data's MD5s: as they were"
    exit 0
fi
rm -rf "$OUT/of" "$OUT/made" "$OUT/python"
mkdir -p "$OUT/made"
clang -std=gnu11 -O2 -Wall -Wextra -I"$GAME/setup" "$GAME/setup/tools/data_main.c" "$GAME/setup/files.c" "$GAME/setup/md5.c" \
    "$GAME"/setup/convert/*.c -o "$OUT/data"
make_data() {                           # its name, the GBA ROMs if any: made both ways, and its MD5 in python/NAME.md5
    name=$1
    shift
    W=$OUT/python/$name                 # (convert.py finds the ROMs and puts its files by where it is itself)
    mkdir -p "$W/native/ff6" "$W/references"
    cp -R "$GAME/tools" "$W/native/ff6/"
    ln -s "$US" "$JP" "$@" "$W/references/"
    "$OUT/data" "$US" "$JP" "$OUT/made/$name.dat" "$@" > "$W.md5"
    python3 "$W/native/ff6/tools/convert.py" >/dev/null
    cmp "$OUT/made/$name.dat" "$W/native/ff6/assets/game.dat" || { echo "data.sh: the two converters differ ($name)" >&2; exit 1; }
}
make_data game &                        # (both at the same time)
PLAIN=$!
make_data game-bonus "$ADVANCE_US" "$ADVANCE_JP" &
wait $!
wait $PLAIN
printf '#define GAME_MD5 "%s"\n#define GAME_BONUS_MD5 "%s"\n' "$(cat "$OUT/python/game.md5")" "$(cat "$OUT/python/game-bonus.md5")" \
    > "$OUT/sums.h"
rm -rf "$OUT/python" "$OUT/data"
echo "$IS" > "$OUT/of"
echo "the data's MD5s: made, and game.dat is as convert.py makes it, without the bonus content and with it"
