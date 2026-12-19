// Regression test for Camp Wayshrine off-origin collision centring (NocturnalBasin.nif).
// Verifies that syncing both position AND rotation keeps the off-origin collision shape
// (+4.75, +91.0) aligned with the visible pedestal across all yaw/pitch/roll orientations.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

namespace {
struct Vec3 { float x, y, z; };
struct Mat3 { float e[3][3]; };
struct Quat { float w, x, y, z; };

Vec3 mul(const Mat3& m, const Vec3& v) {
    return {
        m.e[0][0]*v.x + m.e[0][1]*v.y + m.e[0][2]*v.z,
        m.e[1][0]*v.x + m.e[1][1]*v.y + m.e[1][2]*v.z,
        m.e[2][0]*v.x + m.e[2][1]*v.y + m.e[2][2]*v.z,
    };
}
Vec3 add(const Vec3& a, const Vec3& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
float dist(const Vec3& a, const Vec3& b) {
    return std::sqrt((a.x-b.x)*(a.x-b.x) + (a.y-b.y)*(a.y-b.y) + (a.z-b.z)*(a.z-b.z));
}

Mat3 rotXYZ(float rx, float ry, float rz) {
    float cx = std::cos(rx), sx = std::sin(rx);
    float cy = std::cos(ry), sy = std::sin(ry);
    float cz = std::cos(rz), sz = std::sin(rz);
    // Rz * Ry * Rx
    Mat3 m{};
    m.e[0][0] = cz*cy;  m.e[0][1] = cz*sy*sx - sz*cx;  m.e[0][2] = cz*sy*cx + sz*sx;
    m.e[1][0] = sz*cy;  m.e[1][1] = sz*sy*sx + cz*cx;  m.e[1][2] = sz*sy*cx - cz*sx;
    m.e[2][0] = -sy;    m.e[2][1] = cy*sx;             m.e[2][2] = cy*cx;
    return m;
}

// Mirrors RE::NiQuaternion::SetRotation(const NiMatrix3&)
Quat matToQuat(const Mat3& a) {
    static constexpr int next[3] = { 1, 2, 0 };
    float X = a.e[0][0], Y = a.e[1][1], Z = a.e[2][2];
    float Tr = X + Y + Z;
    Quat q{};
    if (Tr <= 0.0f) {
        int argmax = (Y > X) ? 1 : 0;
        const float* ptr = &a.e[0][0];
        if (Z > *(ptr + 4 * argmax)) argmax = 2;
        int ind2 = next[argmax];
        int ind3 = next[ind2];
        float S = *(ptr + 4 * argmax) - *(ptr + 4 * ind2) - *(ptr + 4 * ind3);
        float* ans[3] = { &q.x, &q.y, &q.z };
        S = std::sqrt(S + 1.0f);
        *ans[argmax] = S * 0.5f;
        S = 0.5f / S;
        q.w = (*(ptr + 3 * ind3 + ind2) - *(ptr + 3 * ind2 + ind3)) * S;
        *ans[ind2] = (*(ptr + 3 * argmax + ind2) + *(ptr + 3 * ind2 + argmax)) * S;
        *ans[ind3] = (*(ptr + 3 * argmax + ind3) + *(ptr + 3 * ind3 + argmax)) * S;
    } else {
        float S = std::sqrt(Tr + 1.0f);
        q.w = S * 0.5f;
        S = 0.5f / S;
        q.x = (a.e[2][1] - a.e[1][2]) * S;
        q.y = (a.e[0][2] - a.e[2][0]) * S;
        q.z = (a.e[1][0] - a.e[0][1]) * S;
    }
    float len = std::sqrt(q.w*q.w + q.x*q.x + q.y*q.y + q.z*q.z);
    return { q.w/len, q.x/len, q.y/len, q.z/len };
}

// Havok hkQuaternion (x,y,z,w) vector rotation: v' = q * v * q^-1
Vec3 rotQuat(const Quat& q, const Vec3& v) {
    Vec3 t{
        2.0f * (q.y * v.z - q.z * v.y),
        2.0f * (q.z * v.x - q.x * v.z),
        2.0f * (q.x * v.y - q.y * v.x),
    };
    return {
        v.x + q.w * t.x + (q.y * t.z - q.z * t.y),
        v.y + q.w * t.y + (q.z * t.x - q.x * t.z),
        v.z + q.w * t.z + (q.x * t.y - q.y * t.x),
    };
}
}  // namespace

int main() {
    constexpr float kBasinCX = 4.75f, kBasinCY = 91.0f;
    const Vec3 refPos{ 10045.0f, -70357.0f, 5331.0f };
    const Vec3 off{ -kBasinCX, -kBasinCY, 0.0f };
    const Vec3 shapeLocalCenter{ kBasinCX, kBasinCY, 30.43f };
    constexpr float kDeg = 3.14159265358979323846f / 180.0f;

    // 1. Verify full 360-degree yaw sweep + pitch/roll lean aligns collision with visual pedestal.
    for (int yawDeg = -180; yawDeg <= 360; yawDeg += 13) {
        for (int pitchDeg : { -15, 0, 12 }) {
            for (int rollDeg : { -10, 0, 10 }) {
                Mat3 R = rotXYZ(pitchDeg * kDeg, rollDeg * kDeg, yawDeg * kDeg);
                Vec3 visualCenter = add(refPos, mul(R, add(off, shapeLocalCenter)));
                Vec3 wantBodyPos = add(refPos, mul(R, off));
                Quat wantBodyRot = matToQuat(R);
                Vec3 collCenter = add(wantBodyPos, rotQuat(wantBodyRot, shapeLocalCenter));
                float err = dist(visualCenter, collCenter);
                assert(err < 0.01f);
            }
        }
    }

    // 2. Reproduce the exact in-game bug (spawn yaw -9 deg, placed yaw 219 deg) without rotation sync:
    // collision ended up ~178 units away from the visible pedestal.
    Mat3 Rspawn = rotXYZ(0.0f, 0.0f, -9.0f * kDeg);
    Mat3 Rplaced = rotXYZ(0.0f, 0.0f, 219.0f * kDeg);
    Vec3 visualPlaced = add(refPos, mul(Rplaced, add(off, shapeLocalCenter)));
    Vec3 buggyColl = add(add(refPos, mul(Rplaced, off)), rotQuat(matToQuat(Rspawn), shapeLocalCenter));
    float buggyErr = dist(visualPlaced, buggyColl);
    assert(buggyErr > 150.0f && buggyErr < 180.0f);

    std::printf("wayshrine centre ok (buggy displacement was %.1f u, fixed < 0.01 u)\n", buggyErr);
    return 0;
}
