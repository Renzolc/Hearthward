# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.44.4 collision for Hearthward's generated statics, built only from the block chain vanilla stairs use
(meshes/architecture/highhrothgar/hhsteps05.nif):
    bhkBoxShape -> bhkConvexTransformShape (x N) -> bhkListShape -> bhkRigidBody -> bhkCollisionObject
0.44.0-0.44.2 used bhkConvexVerticesShape hulls of up to 96 points and the engine crashed while building them (0.44.3 without
collision did not crash). Boxes have no hull data at all: a box is its half extents and a convex radius; the transform shape
places and turns it.
Layouts (SSE, nif.xml), every field checked against hhsteps05 by tools/art/collision_check.py:
  bhkBoxShape 32: material u32, radius f32, 8 unused, half extents Vector3, unused f32 (vanilla repeats half z)
  bhkConvexTransformShape 84: shape ref, material, radius, 8 unused, hkTransform 64 (three rotation columns, each w 0,
      then translation, w 0)
  bhkListShape 4+4n+4+24+4+4n: n, refs, material, child shape property and child filter property (0,0,0x80000000 each),
      n filters (all 0)
  bhkRigidBody 250: hhsteps05's own block, verbatim except its shape ref (layer 1 STATIC, mass 0, MO_SYS_FIXED)
  bhkCollisionObject 10: target (the root), flags 0x81, body ref
Units: game units in, havok units (/ 69.99125) out."""
import math, struct
import numpy as np

HAVOK = 69.99125
M_STONE, M_WOOD, M_DIRT = 3741512247, 500811281, 3106094762
M_STAIRS_STONE, M_STAIRS_WOOD = 899511101, 1461712277

# hhsteps05.nif block 10, all 250 bytes (shape ref at offset 0 is patched)
RIGID_HEX = ('090000000100000010252201013a2a39000000000000000000000080019dfffff0686e41010000001025220100000000017fffff0000'
             '0000000000000000000000000000000000000000000000000000ffff7f3f000000000000000000000000000000000000000000000000'
             '000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000'
             '000000000000000000000000000000000000000000000000cc3d00004c3d0000803f0000803f0000003f00000000cdcccc3ecdccd042'
             '5c8ffc419a99193e05010100000003006ef87fbf0532d938817dfe7f000000000000')
assert len(bytes.fromhex(RIGID_HEX)) == 250
VANILLA_RADIUS = 0.1  # hhsteps05's boxes and transforms (havok units)


class Box:
    """a solid box: centre c, half extents h (game units), turned by rz about Z after rx about X (radians)"""
    def __init__(self, c, h, mat, rx=0.0, rz=0.0):
        self.c = np.array(c, float); self.h = np.array(h, float); self.mat = mat; self.rx = rx; self.rz = rz

    def R(self):
        cx, sx, cz, sz = math.cos(self.rx), math.sin(self.rx), math.cos(self.rz), math.sin(self.rz)
        Rx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]]); Rz = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
        return Rz @ Rx

    def corners(self):
        R = self.R()
        return [self.c + R @ (self.h * np.array(s)) for s in
                [(a, b, d) for a in (-1, 1) for b in (-1, 1) for d in (-1, 1)]]


def slab(x0, x1, a, b, thick, mat):
    """a box whose top face runs from a=(y,z) to b=(y,z) between x0 and x1, `thick` deep under that line"""
    (ya, za), (yb, zb) = a, b
    assert yb > ya, 'slab: give the end with the smaller y first (the box hangs under the line)'
    L = math.hypot(yb - ya, zb - za); rx = math.atan2(zb - za, yb - ya)
    nrm = np.array([0.0, -math.sin(rx), math.cos(rx)])
    top_mid = np.array([(x0 + x1) / 2, (ya + yb) / 2, (za + zb) / 2])
    return Box(top_mid - nrm * thick / 2, ((x1 - x0) / 2, L / 2, thick / 2), mat, rx=rx)


def drum(radius, z0, z1, mat, k=12, theta=0.13):
    """a round solid of `radius` between z0 and z1: k boxes, each with its four corners on the circle, turned by pi/k; for
    k=12, theta=0.13 every direction is covered to at least 0.9915 x radius and nothing sticks out past the circle"""
    a, b = radius * math.cos(theta), radius * math.sin(theta)
    return [Box((0, 0, (z0 + z1) / 2), (a, b, (z1 - z0) / 2), mat, rz=math.pi * i / k) for i in range(k)]


def aabb(lo, hi, mat):
    lo, hi = np.array(lo, float), np.array(hi, float)
    return Box((lo + hi) / 2, (hi - lo) / 2, mat)


def _radius(box):
    # the box's surface is its half extents plus the convex radius: keep the vanilla 0.1 where the box is big enough
    return min(VANILLA_RADIUS, float(box.h.min()) / HAVOK / 2)


def box_bytes(box):
    r = _radius(box); he = box.h / HAVOK - r
    assert (he > 0).all(), box.h
    return struct.pack('<If', box.mat, r) + b'\0' * 8 + struct.pack('<4f', *he, he[2])


def cts_bytes(box, child):
    r = _radius(box); R = box.R(); t = box.c / HAVOK
    m = b''.join(struct.pack('<4f', *R[:, j], 0.0) for j in range(3)) + struct.pack('<4f', *t, 0.0)
    return struct.pack('<iIf', child, box.mat, r) + b'\0' * 8 + m


def chain(first, boxes, list_mat=M_STONE):
    """the collision blocks, numbered from `first`, in vanilla order; returns [(type, bytes)] and the collision object's index"""
    out = []; subs = []
    for bx in boxes:
        bi = first + len(out); out.append(('bhkBoxShape', box_bytes(bx)))
        subs.append(first + len(out)); out.append(('bhkConvexTransformShape', cts_bytes(bx, bi)))
    li = first + len(out)
    ls = struct.pack('<I', len(subs)) + b''.join(struct.pack('<i', s) for s in subs) + struct.pack('<I', list_mat)
    ls += struct.pack('<III', 0, 0, 0x80000000) * 2 + struct.pack('<I', len(subs)) + b'\0' * (4 * len(subs))
    out.append(('bhkListShape', ls))
    rb = bytearray(bytes.fromhex(RIGID_HEX)); struct.pack_into('<i', rb, 0, li)
    ri = first + len(out); out.append(('bhkRigidBody', bytes(rb)))
    ci = first + len(out); out.append(('bhkCollisionObject', struct.pack('<iHi', 0, 0x81, ri)))
    return out, ci


def read(blocks, b):
    """world boxes back from a parsed NIF's blocks (nif.parse): [(corners, R, c, half incl. radius, mat)]"""
    res = []
    for t, o, sz in blocks:
        if t != 'bhkConvexTransformShape': continue
        child, mat, r = struct.unpack_from('<iIf', b, o)
        f = struct.unpack_from('<16f', b, o + 20)
        R = np.array([f[0:3], f[4:7], f[8:11]]).T; c = np.array(f[12:15]) * HAVOK
        ct, co, cs = blocks[child]; bm, br = struct.unpack_from('<If', b, co); he = np.array(struct.unpack_from('<3f', b, co + 16))
        res.append((R, c, (he + br) * HAVOK, bm))
    return res
