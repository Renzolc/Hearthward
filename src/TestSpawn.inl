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

// 0.24.3: the test mode's temporary sites. Included at the end of Sites.cpp (after TestChecks.inl), inside HW::Sites.
// Nothing here runs unless the harness calls it, and the harness never saves: the sites exist in memory for one run.

namespace
{
    // the n-th (wrapping) entry of the candidates, or 0 (as built) when there are none
    std::uint8_t TPick(const std::vector<std::uint8_t>& a_c, int a_pass)
    {
        return a_c.empty() ? std::uint8_t{ 0 } : a_c[static_cast<std::size_t>(a_pass - 1) % a_c.size()];
    }
}

void TestForceClaims(bool a_on) { g_testForce = a_on; }

// a site of the ledger list stands and the player is within the distance Rebuild needs
bool TestSiteNear()
{
    for (std::size_t i = 0; i < kN; ++i) {
        Frame f;
        if (TNear(i, f)) {
            return true;
        }
    }
    return false;
}

// Applies one set of Customize choices to every standing site that has a ledger: pass 1 the first safe choice of each kind,
// pass 2 the second (so a re-apply really changes things). Pass 1 also builds every upgrade so there are pieces to vary.
std::vector<TestLine> TestApplyChoices(int a_pass)
{
    std::vector<TestLine> out;
    std::size_t           n = 0;
    for (std::size_t i = 0; i < kN; ++i) {
        Frame f;
        if (!TNear(i, f)) {
            continue;
        }
        const auto& d = kSites[i];
        auto&       s = g_s[i];
        const auto  key = d.key;
        const auto  ups = std::min<std::size_t>(d.upgrades.size(), s.pieceVar.size());
        if (a_pass == 1 && ups > 0) {
            s.mask |= static_cast<std::uint32_t>((1u << ups) - 1u);
        }
        std::vector<std::uint8_t> lights, boxes;
        for (std::uint8_t k = 1; k <= kLightSets; ++k) {
            if (SafeLight(key, k)) {
                lights.push_back(k);
            }
        }
        for (std::uint8_t k = 1; k <= kBoxSets; ++k) {
            if (SafeBox(key, k)) {
                boxes.push_back(k);
            }
        }
        s.lightSet = TPick(lights, a_pass);
        s.boxSet = TPick(boxes, a_pass);
        s.lookSet = static_cast<std::uint8_t>(std::min<std::size_t>(a_pass, std::size(kLooks)));
        s.banner = static_cast<std::uint8_t>(std::min<std::size_t>(a_pass, std::size(kBanners)));
        s.rug = static_cast<std::uint8_t>(std::min<std::size_t>(a_pass, std::size(kRugs)));
        if (d.host == 0) {
            s.dome = static_cast<std::uint8_t>(std::min<std::size_t>(a_pass, std::size(kDomeColours)));
        }
        std::vector<std::string> vars;
        for (std::size_t b = 0; b < ups; ++b) {
            s.pieceVar[b] = 0;
            if (!((s.mask >> b) & 1u)) {
                continue;
            }
            std::vector<std::uint8_t> ok;
            const auto                max = TMaxVar(d, d.upgrades[b]);
            for (std::uint8_t v = 1; v <= max; ++v) {
                if (SafeUp(key, b, v)) {
                    ok.push_back(v);
                }
            }
            if (!ok.empty()) {
                s.pieceVar[b] = TPick(ok, a_pass);
                vars.push_back(std::format("{}:{}", b, s.pieceVar[b]));
            }
        }
        // the pet: a chosen kind and a name; the old one goes and the new one comes at once (what the Customize menu does)
        s.petKind = static_cast<std::uint8_t>(a_pass);
        std::snprintf(s.petName.data(), s.petName.size(), "Tester%d", a_pass);
        Unplace(s.pet);
        s.pet = 0;
        s.petDay = -100;
        Rebuild(i);
        out.push_back(Mk("INFO", std::format("choices {} applied to {}", a_pass, d.key),
            std::format("mask {:03X}, lights {}, containers {}, look {}, banner {}, rug {}, dome {}, pet {} '{}', piece variants [{}]", s.mask, s.lightSet, s.boxSet, s.lookSet, s.banner,
                s.rug, s.dome, s.petKind, s.petName.data(), TJoin(vars))));
        ++n;
    }
    if (n == 0) {
        out.push_back(Mk("FAIL", std::format("choices {} applied", a_pass), "no standing site near the player to apply them to"));
    }
    return out;
}

// the neutral camp has no ledger, so TestRefs/TestCustomize skip it; check it and every lair dome here
std::vector<TestLine> TestSpawned()
{
    std::vector<TestLine> out;
    const bool            inst = InstOn();
    out.push_back(Mk(inst ? "PASS" : "FAIL", "site instances are on", inst ? "" : "bSiteInstances is 0: the test sites cannot be tracked"));
    for (const auto& in : g_inst) {
        out.push_back(Mk("INFO", std::format("spawned site '{}'", in.name), std::format("id {}, type {}, tier {}", in.id, in.type, in.tier)));
    }
    Bundles::CampInfo ci;
    if (Bundles::CampFrame(4, ci)) {
        const bool ok = ci.anchor && !ci.anchor->IsDeleted() && !ci.anchor->IsDisabled();
        out.push_back(Mk(ok ? "PASS" : "FAIL", "neutral camp is standing",
            ci.anchor ? std::format("a camp piece {:08X} is loaded, 3D {}", ci.anchor->GetFormID(), ci.anchor->Get3D() ? "attached" : "missing") : std::string("no loaded camp piece")));
    } else {
        out.push_back(Mk("FAIL", "neutral camp is standing", "the neutral camp is not up"));
    }
    return out;
}

// the dome of a standing lair: the dome reference has a loaded NIF in the scene
std::vector<TestLine> TestDomeNif()
{
    std::vector<TestLine> out;
    Lair::Frame           lf;
    if (!Lair::StandingFrame(lf)) {
        out.push_back(Mk("SKIP", "dome NIF attached", "no lair is standing"));
        return out;
    }
    if (!lf.anchor) {
        out.push_back(Mk("FAIL", "dome NIF attached", "the lair stands but its dome reference is not loaded"));
        return out;
    }
    auto*      nif = lf.anchor->Get3D();
    const auto id = Lair::StandingLair();
    if (!nif) {
        out.push_back(Mk("FAIL", "dome NIF attached", std::format("dome {:08X} of the {} lair has no loaded 3D", lf.anchor->GetFormID(), id)));
        return out;
    }
    auto*       node = nif->AsNode();
    const auto  kids = node ? node->GetChildren().size() : std::size_t{ 0 };
    const char* nm = nif->name.c_str();
    out.push_back(Mk(lf.anchor->Is3DLoaded() ? "PASS" : "FAIL", "dome NIF attached",
        std::format("dome {:08X} of the {} lair: root '{}', {} child node(s), parent cell {}", lf.anchor->GetFormID(), id, nm ? nm : "", kids,
            lf.anchor->GetParentCell() && lf.anchor->GetParentCell()->IsAttached() ? "attached" : "not attached")));
    return out;
}
