"""Hearthward's own force-field texture (procedural, no third-party pixels): a near-white, softly banded
field with a gentle alpha, so the per-lair colour the DLL puts in the effect material comes through as-is.
Writes an uncompressed A8R8G8B8 DDS with a full mip chain."""
import struct, sys, numpy as np

def field(n=512, seed=7):
    rng = np.random.default_rng(seed)
    y, x = np.mgrid[0:n, 0:n] / n
    v = np.zeros((n, n))
    for k in range(1, 7):  # tileable sum of waves
        for _ in range(3):
            fx, fy = rng.integers(-k * 2, k * 2 + 1, 2)
            ph = rng.uniform(0, 2 * np.pi)
            v += np.sin(2 * np.pi * (fx * x + fy * y) + ph) / k
    v = (v - v.min()) / (v.max() - v.min())
    bands = 0.5 + 0.5 * np.sin(2 * np.pi * (6 * v))
    lum = 0.80 + 0.20 * bands
    alpha = 0.18 + 0.32 * bands ** 2 + 0.10 * v
    return lum, np.clip(alpha, 0, 1)

def write_dds(path, rgba):
    h, w, _ = rgba.shape
    mips = [rgba]
    while mips[-1].shape[0] > 1 and mips[-1].shape[1] > 1:
        m = mips[-1].astype(np.float32)
        # 0.26.1: a [1 3 3 1]/8 binomial prefilter (wrapping, the textures tile) before every decimation, instead of a plain
        # 2x2 box: far-away levels melt into a steady glow rather than aliasing and crawling under TAA/DLSS.
        for ax in (0, 1):
            if m.shape[ax] >= 4:
                m = (np.roll(m, 1, ax) + 3 * m + 3 * np.roll(m, -1, ax) + np.roll(m, -2, ax)) / 8
        mips.append(((m[0::2, 0::2] + m[1::2, 0::2] + m[0::2, 1::2] + m[1::2, 1::2]) / 4).round().astype(np.uint8))
    flags = 0x1 | 0x2 | 0x4 | 0x1000 | 0x8 | 0x20000
    hdr = struct.pack('<4s7I44x', b'DDS ', 124, flags, h, w, w * 4, 0, len(mips))
    pf = struct.pack('<2I4s5I', 32, 0x41, b'\0\0\0\0', 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
    caps = struct.pack('<4I4x', 0x1000 | 0x8 | 0x400000, 0, 0, 0)
    with open(path, 'wb') as f:
        f.write(hdr + pf + caps)
        for m in mips:
            f.write(m[..., [2, 1, 0, 3]].tobytes())  # BGRA

if __name__ == '__main__':
    lum, a = field()
    rgba = np.dstack([lum, lum, lum, a])
    write_dds(sys.argv[1], (rgba * 255).round().astype(np.uint8))
