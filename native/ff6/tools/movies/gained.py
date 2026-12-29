"""gained.py CHECKPOINT:WIDTH...: how much of the taught shots' detail a net draws by itself.

It is asked of the shots kept for checking; with USE=train, of some that it was taught with. fine: the picture's finest part (all that a blur of 1.5 dots takes away), as
a part of the taught shot's. finest: the same of a blur of .7. right: how far that part is the taught shot's own, 1 being
all of it; detail of its own making lowers it. apart: how far light is from the taught shot's, in levels of 255.
flicker: how much the finest part changes back and forth over three frames, as a part of how much the taught shot's does.
"""
import os
import sys

import numpy as np
from scipy.ndimage import gaussian_filter

from judge import LIGHT, draw
from kit import taught_shots

MOST = 12       # frames of a shot


def fine(light, blur):
    return light - gaussian_filter(light, (0, blur, blur))


def main(*nets):
    shots = [(film, first, bright[:MOST].astype(np.float32)) for film, first, bright, _ in
             (taught_shots(('valid',)) if os.environ.get('USE') != 'train' else taught_shots(('train',))[::7])]
    print(f'{"":44} fine finest right apart flicker')
    for name in nets:
        rows = []
        for film, first, true in shots:
            light = draw(name, film, first, len(true)).astype(np.float32) @ LIGHT
            ours, asked, bits, whole = fine(light, 1.5), fine(true, 1.5), fine(light, .7), fine(true, .7)
            back, forth = (a[1:-1] - (a[:-2] + a[2:]) / 2 for a in (ours, asked))
            rows.append((ours.std() / asked.std(), bits.std() / whole.std(),
                         (ours * asked).mean() / (ours.std() * asked.std()), abs(light - true).mean(),
                         back.std() / forth.std()))
        print(f'{name[-44:]:44} ' + ' '.join(f'{v:.3f}' for v in np.mean(rows, 0)), flush=True)


if __name__ == '__main__':
    main(*sys.argv[1:])
