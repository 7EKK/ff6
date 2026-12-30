"""pages.py CHECKPOINT:WIDTH: the pages of letters on black (PAGES in kit.py) as that net draws them, to pages/: the example for a
net that is taught detail. It has to be one that draws them clean."""
import sys

import mlx.core as mx
import numpy as np

from judge import loaded
from kit import FILMS, PAGES, WORK, Film, lay_around, motion_library
from net import carried, nothing_drawn


def main(name):
    path, width = name.rsplit(':', 1)
    net, lib, films = loaded(path, width), motion_library(), {film: Film(film) for film in FILMS}
    (WORK / 'pages').mkdir(exist_ok=True)
    for name, first, last in PAGES:
        film, drawn, bright, colour = films[name], None, [], []
        for number in range(first, last + 1):
            near = [n for n in range(number - 2, number + 3) if n in film.at]
            given, ways = lay_around(lib, {n: film.dots(n) for n in near},
                                     {n: np.ascontiguousarray(film.bright(n), np.float32) for n in near}, number)
            given = mx.array(given[None])
            drawn = net(given, nothing_drawn(given) if drawn is None else carried(*drawn, mx.array(ways[None]), given))
            mx.eval(drawn)
            bright.append(np.array(mx.clip(mx.round(drawn[0][0, ..., 0] * 255), 0, 255)).astype(np.uint8))
            planes = np.array(mx.round(drawn[1][0] * 255)).transpose(2, 0, 1) + 128
            colour.append(np.clip(planes, 0, 255).astype(np.uint8))
        out = WORK / f'pages/{name}-{first:04}'
        np.stack(bright).tofile(out.with_suffix('.y'))
        np.stack(colour).tofile(out.with_suffix('.c'))
        print(out.name, len(bright), 'frames')


if __name__ == '__main__':
    main(sys.argv[1])
