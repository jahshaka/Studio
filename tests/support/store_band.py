"""THE STORE's BAND THROUGH A PICTURE (HISTORY-1 stage 4, the owner's word on ruling 1, 2026-11-30): the voxel store's rest
law (A) (irisgl/engine/src/FeedbackRestLaw.h): at rest every surface half x holds |x - x*(inputs)| <= B codes, a code q
1 % of the half's own radiance, so TWO HISTORIES that end at equal inputs differ by at most 2B q per half - a RELATIVE
difference of 2 B x 0.01. Every reader of the store (a reflection's hit, a surface's gather) reads a convex combination of
halves, and the store's light is a part of the pixel's radiance L (the direct term is the same on both paths), so the
pixel's L moves by at most that relative share: dL / L <= 2 B x 0.01. Through the display curve a relative change du / u
moves the code by at most g = max u c'(u) = 58.6 codes (the film-and-sRGB curve's log slope, its maximum at code 176:
spikes/photon-7-9a/r5/slope.txt), so THE STORE's DISPLAY TERM is zg = 2 B x 0.01 x g codes, with B the largest band the
engine PUBLISHES over its cascades (GiStatus::CascadeStatus::bandCodes, the lab's `status` "band").
"""
import re

G_MAX = 58.6          # codes per unit relative change: the display curve's largest log slope (slope.txt)
CODE_OF_VALUE = 0.01  # a store code: 1 % of the value (FeedbackRestLaw.h kCodeOfValue)


def published_band(log_text):
    """The largest band B (store codes) over the cascades of the LAST `LAB STATUS` line in a jahlab log, or None when no
    status line or no band is printed (a row must then FAIL: the law cannot be judged)."""
    lines = [l for l in log_text.splitlines() if l.startswith("LAB STATUS {")]
    if not lines:
        return None
    bands = [float(b) for b in re.findall(r'"band":(-?[0-9.eE+]+)', lines[-1])]
    return max(bands) if bands else None


def display_term(band):
    """The store's display term zg = 2 B x 0.01 x g codes (two histories at equal inputs, the module's derivation)."""
    return 2.0 * band * CODE_OF_VALUE * G_MAX
