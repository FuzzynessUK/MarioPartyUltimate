"""voicecheck.py RECORDING.raw [rate]: which of the supplied Daisy / Waluigi sounds are in a recording (MPU_DUMP_AUDIO),
by matched filter: where each fits best and how well (1 = all of that stretch; music round it lowers it; ~0.1 = not there)"""
import sys, glob, os, wave
import numpy as np
from numpy.fft import rfft, irfft
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rate = int(sys.argv[2]) if len(sys.argv) > 2 else 32000
x = np.fromfile(sys.argv[1], "<i2").astype(np.float64); x = x[: len(x) // 2 * 2].reshape(-1, 2).mean(1)
n = 1 << int(np.ceil(np.log2(len(x) + rate * 4))); X = rfft(x, n); c2 = np.concatenate([[0], np.cumsum(x * x)])
for f in sorted(glob.glob(R + "/game/assets/*Sounds/*.wav")):
    w = wave.open(f); s = np.frombuffer(w.readframes(w.getnframes()), "<i2").astype(float); s = s[: int(w.getframerate() * 0.9)]
    t = np.interp(np.arange(0, len(s) - 1, w.getframerate() / rate), np.arange(len(s)), s); t -= t.mean()
    c = irfft(X * np.conj(rfft(t, n)), n)[: max(1, len(x) - len(t))]
    e = np.sqrt(np.maximum(c2[len(t): len(t) + len(c)] - c2[: len(c)], 1e6 * len(t) / 100)) * np.sqrt((t * t).sum())
    q = np.abs(c / e); i = int(q.argmax()); print(f"{q[i]:.2f} at {i / rate:6.2f} s  {os.path.basename(f)[27:-4]}")
