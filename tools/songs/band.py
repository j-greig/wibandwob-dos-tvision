"""What every song here shares: heartbeat's tracker and the two voices, and the last step.

    from band import VX, Tune, finish
    tn = Tune(bpm=84); ...; finish(tn, 42.0)

    python3 tools/songs/NAME.py OUT.wav [HEARTBEAT]      # prints who starts when, for app/land/worlds/NAME.land

HEARTBEAT is that repo, next to this one when it is not given. Needs numpy, scipy, soundfile and praat-parselmouth.
"""
import sys
from pathlib import Path

import numpy as np
import soundfile as sf

HB = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parents[3] / "wibandwob-heartbeat"
sys.path.insert(0, str(HB / "scripts"))
from bricks3d import voice as VX  # noqa: E402
from bricks3d.tune import Tune  # noqa: E402

__all__ = ["VX", "Tune", "finish"]


def finish(tn, seconds):
    x, sr = tn.render(dur=seconds)
    x = np.asarray(x)
    sf.write(sys.argv[1], x if x.shape[0] > x.shape[-1] else x.T, sr)
    for v in tn.vox:
        print(f'{"sing" if v["kind"] == "sung" else "say"} {v["who"]} "{v["text"]}" at={v["t0"]:.2f} over={v["t1"] - v["t0"]:.2f}')
