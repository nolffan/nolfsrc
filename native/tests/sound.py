#!/usr/bin/env python3
"""What tests/sound.cpp played: the level of each ear every tenth of a second,
and how well each file it streamed matches ffmpeg's decoding of it.

  sound.py <out.raw> [file.wav...]      (each with 100 bytes before the .wav)
"""
import subprocess
import sys

import numpy as np
from scipy.signal import fftconvolve

d = np.fromfile(sys.argv[1], "<i2")
d = d[:len(d) // 2 * 2].reshape(-1, 2) / 32768.0
n = 4410
rm = np.sqrt((d[:len(d) // n * n] ** 2).reshape(-1, n, 2).mean(1))
for i in range(0, len(rm), 10):
    print("%5.1fs L" % (i / 10), " ".join("%.2f" % x for x in rm[i:i + 10, 0]),
          "  R", " ".join("%.2f" % x for x in rm[i:i + 10, 1]))
m = d.mean(1)
for k in sys.argv[2:]:
    b = open(k, "rb").read()[100:]
    a = np.frombuffer(subprocess.run(["ffmpeg", "-v", "error", "-i", "-", "-f", "f32le", "-ac", "1", "-ar", "44100", "-"],
                                     input=b, capture_output=True).stdout, "<f4")[:66150]
    c = fftconvolve(m, a[::-1], "valid")
    j = c.argmax()
    s = m[j:j + len(a)]
    print(k, "match %.4f" % (s @ a / np.sqrt((s @ s) * (a @ a))), "at %.2fs" % (j / 44100),
          "level %.3f" % (np.std(s) / np.std(a)))
