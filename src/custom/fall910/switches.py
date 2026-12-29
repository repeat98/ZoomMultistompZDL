"""Exercise the compiled effect while playing, then compare it with the C host."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

import numpy as np
from scipy.io import wavfile

from check import DEFAULT, FS, run


def compare(host, zdl, work):
    controls = 'RATIO FDBK RTN DELAY FINE DRIVE MODE TIME AMT'.split()
    events = [
        (6, 1, 90), (7, 3, 150), (7, 0, 211), (7, 15, 243),
        (6, 2, 290), (8, 92, 317), (3, 0, 340), (5, 65, 386),
        (6, 3, 432), (0, 150, 475), (8, 61, 519), (1, 93, 551),
        (6, 0, 610), (4, 12, 663), (9, 0, 724), (9, 1, 858),
        (1, 0, 922), (2, 0, 966)
    ]
    n = 8 * 6300
    x = np.random.default_rng(925).uniform(-.14, .14, (n, 2)).astype('f')
    wavfile.write(work/'in.wav', FS, x)
    args = [os.environ.get('Z', 'ziddle'), 'effect', 'render', zdl,
            work/'in.wav', work/'out.wav', '--model', 'ms-70cdr',
            '--firmware', os.environ['FW']]
    edits = []
    rounded_up = []
    for index, value, ms in events:
        # Ziddle event_frame rounds to the nearest sample, then dispatches
        # on the following block boundary. 724 ms is sample 31928.4.
        at = (ms*FS+500)//1000
        rounded_up.append(f'{(ms*FS+999)//1000}:{index}={value}')
        edits.append(f'{at}:{index}={value}')
        action = ('on' if value else 'off') if index == 9 else f'{controls[index]}={value}'
        args.extend(('--event', f'{ms/1000:.3f}:{action}'))
    expected = run(host, 8, x, DEFAULT, *edits)
    # A one-block offset at bypass should be audible to this comparison.
    late = run(host, 8, x, DEFAULT, *rounded_up)
    assert np.max(abs(late-expected)) > .001
    subprocess.run(args, check=True)
    rate, actual = wavfile.read(work/'out.wav')
    assert rate == FS and actual.shape == expected.shape
    diff = abs(actual-expected)
    print('Maximum error', diff.max(), 'at frame', diff.argmax()//2)
    assert diff.max() < 1e-6
    assert np.max(abs(actual[-1000:]-x[-1000:])) < 1e-6


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        compare(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), Path(tmp))
