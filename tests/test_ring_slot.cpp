// Hearthward 0.53.3: the camp's outer ring (src/RingSlotMath.h). Built and run by tools/ring_diagram.py, which writes the fixed spots
// (src/Slots.inl's groups that are not on the ring, radii as Foundation.inl TotemPieceR) to ring_fixed.inc first.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/PlinthMath.h"
#include "../src/RingSlotMath.h"
#include "../src/TotemSlotMath.h"
#include <cstdio>
using namespace HW;
static const std::vector<TotemSlot::Circle> kFixed{
#include "ring_fixed.inc"
};
int main()
{
    int fails = 0;
    std::printf("[");
    for (int sz = 0; sz < 3; ++sz) {
        const float R = std::array<float, 3>{ 435.0f, 696.0f, 1044.0f }[sz];
        const float side = Plinth::StairHalfW(R) + Plinth::kCheekW, foot = Plinth::FootDist(R);
        // 0.53.5: the Missive Board on the foundation's west edge (stairs at 180). 0.53.10: the totem on the GROUND just north of the
        // foundation (0.53.5-0.53.9 had it on the floor's north edge): its dais fully outside the wall, kNorthGap past it, and the ring
        // makes room for it again
        const auto  tp = TotemSlot::NorthTotem(R, 180.0f);
        const auto  bp = TotemSlot::EdgeBoard(Plinth::InnerRadius(R), 180.0f);
        const float tin = std::hypot(tp.x, tp.y) - TotemSlot::kDaisR;  // the dais' nearest point to the camp centre
        if (tp.deg != 0.0f || std::abs(tp.x) > 0.01f || tin < Plinth::OuterRadius(R) + TotemSlot::kNorthGap - 0.01f || tin > Plinth::OuterRadius(R) + 24.0f ||
            bp.deg != 270.0f || std::hypot(TotemSlot::kBoardHalfLen, std::hypot(bp.x, bp.y) + TotemSlot::kBoardBack) > Plinth::InnerRadius(R) - TotemSlot::kBoardEdgeMargin + 0.5f || std::abs(bp.y) > 0.5f || bp.x >= 0.0f) {
            ++fails;
        }
        // the stairs (yaw 180) run the other way: the dais stands straight behind the camp from them
        if (tp.y < Plinth::OuterRadius(R) + TotemSlot::kNorthGap) {
            ++fails;
        }
        auto        fixed = kFixed;
        fixed.push_back({ tp.x, tp.y, TotemSlot::kDressR });  // as Foundation.inl RingLayoutFor
        const auto  v = RingSlot::Layout(R, 180.0f, side, foot, fixed);
        const auto  sp = TotemSlot::StairPieces(180.0f, side, foot);
        std::printf("%s{\"R\":%.0f,\"side\":%.1f,\"foot\":%.1f,\"totem\":[%.1f,%.1f,%.1f,%.1f,%d],\"board\":[%.1f,%.1f,%.1f],\"stairPieces\":[[%.1f,%.1f,%.1f],[%.1f,%.1f,%.1f]],\"ring\":[", sz ? "," : "", R, side, foot,
            tp.x, tp.y, tp.deg, tp.clear, tp.ok ? 1 : 0, bp.x, bp.y, bp.deg, sp[0].x, sp[0].y, sp[0].r, sp[1].x, sp[1].y, sp[1].r);
        for (std::size_t i = 0; i < v.size(); ++i) {
            const auto& p = v[i];
            std::printf("%s{\"g\":\"%s\",\"ok\":%d,\"row\":%d,\"deg\":%.1f,\"x\":%.1f,\"y\":%.1f,\"d\":%.1f,\"half\":%.0f,\"clear\":%.1f}", i ? "," : "", RingSlot::kEntries[i].group, p.ok ? 1 : 0, p.row, p.deg, p.x, p.y, p.d, p.half, p.clear);
            if (!p.ok) {
                ++fails;
            }
            if (RingSlot::AngDiff(p.deg, 180.0f) < RingSlot::kStairClearDeg) {
                ++fails;
            }
            if (std::hypot(p.x, p.y) - p.half < Plinth::OuterRadius(R) + RingSlot::kGap - 0.5f) {
                ++fails;  // off the foundation, kGap clear of its wall
            }
            if (std::hypot(p.x - tp.x, p.y - tp.y) - p.half - TotemSlot::kDressR < RingSlot::kMinClear - 0.5f) {
                ++fails;  // 0.53.10: clear of the totem's dais
            }
        }
        std::printf("]}");
    }
    std::printf("]\n");
    std::fprintf(stderr, "ring slot test: %d failure(s)\n", fails);
    return fails ? 1 : 0;
}
