# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.52.0 a small BC1 (DXT1) DDS writer with a full mip chain, for Hearthward's own textures (numpy only).
Endpoints per 4x4 block: the colours' principal axis through their mean, clamped to the extreme projections; 4-colour mode."""
import struct
import numpy as np


def _mips(rgb):
    out = [rgb.astype(np.float32)]
    while min(out[-1].shape[:2]) > 1:
        m = out[-1]
        if m.shape[0] < 2 or m.shape[1] < 2: break
        out.append((m[0::2, 0::2] + m[1::2, 0::2] + m[0::2, 1::2] + m[1::2, 1::2]) / 4)
    return out


def _q565(c):
    r = np.clip(np.round(c[..., 0] * 31 / 255), 0, 31).astype(np.uint32)
    g = np.clip(np.round(c[..., 1] * 63 / 255), 0, 63).astype(np.uint32)
    b = np.clip(np.round(c[..., 2] * 31 / 255), 0, 31).astype(np.uint32)
    return (r << 11) | (g << 5) | b


def _d565(v):
    r = ((v >> 11) & 31) * 255 / 31; g = ((v >> 5) & 63) * 255 / 63; b = (v & 31) * 255 / 31
    return np.stack([r, g, b], -1).astype(np.float32)


def encode(rgb):
    h, w, _ = rgb.shape
    ph, pw = max(4, (h + 3) // 4 * 4), max(4, (w + 3) // 4 * 4)
    a = np.zeros((ph, pw, 3), np.float32); a[:h, :w] = rgb
    if h < ph: a[h:, :w] = rgb[-1:, :]
    if w < pw: a[:, w:] = a[:, w - 1:w]
    B = a.reshape(ph // 4, 4, pw // 4, 4, 3).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 3)
    mean = B.mean(1, keepdims=True); X = B - mean
    C = np.einsum('nki,nkj->nij', X, X)
    v = np.ones((len(B), 3), np.float32)
    for _ in range(8):
        v = np.einsum('nij,nj->ni', C, v); v /= np.maximum(np.linalg.norm(v, axis=1, keepdims=True), 1e-6)
    t = np.einsum('nki,ni->nk', X, v)
    e0 = mean[:, 0] + v * t.max(1, keepdims=True); e1 = mean[:, 0] + v * t.min(1, keepdims=True)
    c0 = _q565(np.clip(e0, 0, 255)); c1 = _q565(np.clip(e1, 0, 255))
    c0, c1 = np.maximum(c0, c1), np.minimum(c0, c1)
    p0, p1 = _d565(c0), _d565(c1)
    pal = np.stack([p0, p1, (2 * p0 + p1) / 3, (p0 + 2 * p1) / 3], 1)  # n,4,3
    d = ((B[:, :, None, :] - pal[:, None, :, :]) ** 2).sum(-1)
    idx = d.argmin(-1).astype(np.uint32)
    idx[c0 == c1] = 0
    bits = np.zeros(len(B), np.uint32)
    for i in range(16): bits |= idx[:, i] << (2 * i)
    return (np.stack([c0.astype(np.uint16), c1.astype(np.uint16)], 1).view(np.uint32)[:, 0].astype('<u4').tobytes(), bits), len(B)


def write_dds(path, rgb):
    """rgb: HxWx3 uint8/float 0..255, power-of-two sides"""
    rgb = np.asarray(rgb, np.float32)[..., :3]
    h, w, _ = rgb.shape
    levels = _mips(rgb)
    data = b''
    for m in levels:
        (cc, bits), n = encode(m)
        cc = np.frombuffer(cc, '<u4')
        blk = np.stack([cc, bits], 1).astype('<u4')
        data += blk.tobytes()
    flags = 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | 0x80000
    hdr = struct.pack('<4s7I44x', b'DDS ', 124, flags, h, w, max(1, w // 4) * max(1, h // 4) * 8, 0, len(levels))
    pf = struct.pack('<2I4s5I', 32, 0x4, b'DXT1', 0, 0, 0, 0, 0)
    caps = struct.pack('<4I4x', 0x1000 | 0x8 | 0x400000, 0, 0, 0)
    with open(path, 'wb') as f:
        f.write(hdr + pf + caps + data)


def read_dds(path):
    """decode level 0 of a BC1 DDS written above (for checks)"""
    b = open(path, 'rb').read()
    h, w = struct.unpack_from('<II', b, 12); assert b[84:88] == b'DXT1'
    nb = (h // 4) * (w // 4); blk = np.frombuffer(b, '<u4', nb * 2, 128).reshape(nb, 2)
    c0 = blk[:, 0] & 0xFFFF; c1 = blk[:, 0] >> 16
    p0, p1 = _d565(c0), _d565(c1)
    pal = np.stack([p0, p1, (2 * p0 + p1) / 3, (p0 + 2 * p1) / 3], 1)
    idx = np.stack([(blk[:, 1] >> (2 * i)) & 3 for i in range(16)], 1)
    px = np.take_along_axis(pal, idx[..., None].astype(int).repeat(3, -1), 1)
    return px.reshape(h // 4, w // 4, 4, 4, 3).transpose(0, 2, 1, 3, 4).reshape(h, w, 3)
