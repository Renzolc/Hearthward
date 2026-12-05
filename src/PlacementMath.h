// Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// 0.31.6: the pure parts of clearing, ground placement, key delivery and kit hand-back (no game types), so
// tests/test_placement_math.cpp checks them on the host.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace PlacementMath
{
    // ---- footprint of a placed object against the lair's disk ----
    // Skyrim's yaw runs clockwise from north: local -> world is x' = x cos + y sin, y' = -x sin + y cos. A world offset
    // from the object's origin goes back to its own frame with the inverse turn. (0.5.x to 0.31.5 applied the forward
    // turn here, which mirrors the footprint of a rotated object.)
    struct Local
    {
        float x{ 0.0f }, y{ 0.0f };
    };
    inline Local ToLocalFrame(float a_yaw, float a_dx, float a_dy)
    {
        const float c = std::cos(a_yaw), s = std::sin(a_yaw);
        return { a_dx * c - a_dy * s, a_dx * s + a_dy * c };
    }
    inline Local ToWorldOffset(float a_yaw, float a_lx, float a_ly)
    {
        const float c = std::cos(a_yaw), s = std::sin(a_yaw);
        return { a_lx * c + a_ly * s, -a_lx * s + a_ly * c };
    }
    // does the object's bound box (in its own frame, already scaled) touch the disk of a_radius around the world point
    // (a_cx, a_cy)? The object stands at (a_px, a_py) with yaw a_yaw. a_slack widens the disk (tilted objects).
    inline bool FootprintTouchesDisk(float a_px, float a_py, float a_yaw, float a_minX, float a_maxX, float a_minY, float a_maxY, float a_cx, float a_cy, float a_radius,
        float a_slack = 0.0f)
    {
        const auto  l = ToLocalFrame(a_yaw, a_cx - a_px, a_cy - a_py);
        const float qx = std::clamp(l.x, a_minX, a_maxX) - l.x, qy = std::clamp(l.y, a_minY, a_maxY) - l.y;
        const float r = a_radius + a_slack;
        return qx * qx + qy * qy <= r * r;
    }

    // ---- what a model path is ----
    inline std::string Lower(std::string_view a_s)
    {
        std::string m(a_s);
        std::transform(m.begin(), m.end(), m.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return m;
    }
    inline bool Has(const std::string& a_m, std::initializer_list<const char*> a_keys)
    {
        for (const char* k : a_keys) {
            if (a_m.find(k) != std::string::npos) {
                return true;
            }
        }
        return false;
    }
    // cliffs, mountains, roads, glaciers, rock walls: protected at any size (the model path, never the base FormID)
    inline bool IsLandscapeScale(std::string_view a_model)
    {
        return Has(Lower(a_model), { "mountains\\", "cliff", "roads\\", "road", "glacier", "icewall", "rockwall", "mountain", "canyon", "riverbed", "waterfall" });
    }
    inline bool IsMarkerOrFx(std::string_view a_model)
    {
        return Has(Lower(a_model), { "marker", "water\\", "effects\\", "fxs\\" });
    }
    // rocks, boulders, shelves, stumps, plants, clutter: the scenery a camp may stand on and clear (a base swapped by a
    // seasonal or object-swap mod keeps its model path, so this survives it); buildings and dungeon pieces are not
    inline bool IsRockLike(std::string_view a_model)
    {
        const auto m = Lower(a_model);
        if (Has(m, { "architecture\\", "dungeons\\", "markers\\", "effects\\", "fxs\\", "water\\", "roads\\", "mountains\\", "cliff" })) {
            return false;
        }
        return Has(m, { "landscape\\", "rock", "boulder", "plants\\", "plant", "bush", "shrub", "fern", "stump", "log", "clutter\\", "trees\\", "tree", "debris", "skull", "bones" });
    }

    // ---- the arrange keys: a DirectInput scan code to the scan code Windows maps (extended keys carry E0) ----
    inline std::uint32_t WindowsScanCode(std::uint32_t a_dik) { return a_dik >= 0x80 ? (0xE000u | (a_dik - 0x80u)) : a_dik; }

    // A press can arrive by the input sink and by the keyboard poll. It goes through once: a press the sink delivered
    // blocks a poll edge within the window, and a press the poll already sent blocks a late sink event. Times in ms.
    class KeyDedupe
    {
    public:
        explicit KeyDedupe(std::int64_t a_windowMs = 300) : _window(a_windowMs) {}
        bool SinkAccept(std::uint32_t a_code, std::int64_t a_nowMs)
        {
            _sink[a_code] = a_nowMs;
            const auto it = _poll.find(a_code);
            return it == _poll.end() || a_nowMs - it->second >= _window;
        }
        bool PollAccept(std::uint32_t a_code, std::int64_t a_nowMs)
        {
            if (const auto it = _sink.find(a_code); it != _sink.end() && a_nowMs - it->second < _window) {
                return false;
            }
            _poll[a_code] = a_nowMs;
            return true;
        }
        void Clear()
        {
            _sink.clear();
            _poll.clear();
        }

    private:
        std::int64_t                                    _window;
        std::unordered_map<std::uint32_t, std::int64_t> _sink, _poll;
    };

    // ---- camp kits lying in the world ----
    struct KitRef
    {
        std::uint32_t id{ 0 };
        float         dist{ 0.0f };  // from the player
    };
    // The kit the player just dropped: the nearest kit ref not handled before, close to the player. -1 when there is none
    // (a second event for the same drop, or only old kits lying around: nothing is set up and nothing handed back).
    inline int PickFreshKit(const std::vector<KitRef>& a_refs, const std::unordered_set<std::uint32_t>& a_handled, float a_maxDist = 450.0f)
    {
        int best = -1;
        for (std::size_t i = 0; i < a_refs.size(); ++i) {
            if (a_handled.contains(a_refs[i].id) || a_refs[i].dist > a_maxDist) {
                continue;
            }
            if (best < 0 || a_refs[i].dist < a_refs[static_cast<std::size_t>(best)].dist) {
                best = static_cast<int>(i);
            }
        }
        return best;
    }
    // A dropped kit goes back into the pack only for a camp that already stands AND a fresh kit that was dropped.
    inline int KitsToHandBack(bool a_refused, bool a_freshDrop, int a_stackCount)
    {
        return a_refused && a_freshDrop ? std::max(1, a_stackCount) : 0;
    }
}
