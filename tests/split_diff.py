#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Two renders of the same notes, the voices summed in another order: they may differ in the last bits of a float sum,
nothing more. Fails when any sample (Q15, full scale 32768) is off by more than LIMIT."""
import sys
import numpy as np

LIMIT = 8                                                        # -72 dB of full scale
a, b = (np.fromfile(p, dtype="<i4").astype(np.int64) for p in sys.argv[1:3])
if len(a) != len(b) or not len(a):
    sys.exit(f"split_diff: {len(a)} and {len(b)} samples")
d = np.abs(a - b)
print(f"split_diff: {len(a)} samples, {np.count_nonzero(d)} differ, the most by {d.max()} (signal peak {np.abs(a).max()})")
sys.exit(int(d.max() > LIMIT))
