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

// 0.31.3 test mode (included in Sites.cpp's Sites namespace, before the home defense checks):
// - TestFlatSite: with bAutoTestFlatSite=1, find a spot where a base may be founded (fAutoTestFlatX/Y, or a search of
//   the loaded land around the camp with the same founding check normal play uses; nothing is loosened), pack the test
//   camp away and move the player there. The base build check then sets the camp up on that spot.
// - TestArrangeFlow: build a catalog piece into the stash, place it, turn, raise, lower, nearer, farther, set it down,
//   pick it up and cancel, pick it up and store it; pick up a camp layout piece, cancel, set it down arranged and put
//   it back. The keys go through Arrange's own key handler (no input is sent).

// a_hop 0 searches around the camp; when nothing there passes, the player is moved to a carriage stop on the open
// plains of Skyrim (test only) and the next call (a_hop 1..3) searches around the player there.
std::string TestFlatSite(int a_hop)
{
    constexpr RE::FormID kHops[] = { 0x108D8D, 0x0177B0, 0x01773A };  // the carriage markers at Whiterun, Morthal, Dawnstar
    const auto& st = Settings::Get();
    auto*       player = RE::PlayerCharacter::GetSingleton();
    if (!st.autoTest || !st.autoTestFlatSite || !player || !C2B()) {
        return {};
    }
    auto* ws = player->GetWorldspace();
    if (!ws) {
        return "INFO|the player is not outdoors";
    }
    Bundles::CampInfo ci;
    const bool        camp = Bundles::CampFrame(4, ci);
    const bool        atCamp = camp && a_hop == 0 && ci.worldspace == ws->GetFormID();
    const auto        from = atCamp ? ci.center : player->GetPosition();
    const float       heading = player->GetAngleZ();
    constexpr float   kFront = 330.0f;  // the neutral camp is set up this far in front of you
    std::vector<RE::NiPoint3> cands;
    if (st.autoTestFlatX != 0.0f || st.autoTestFlatY != 0.0f) {
        cands.push_back(RE::NiPoint3{ st.autoTestFlatX, st.autoTestFlatY, from.z });
    } else {
        cands.push_back(from);
        for (const float r : { 1200.0f, 2400.0f, 3600.0f, 4800.0f, 6000.0f, 7200.0f }) {
            for (int k = 0; k < 16; ++k) {
                const float a = static_cast<float>(k) * 0.392699f;
                cands.push_back(RE::NiPoint3{ from.x + r * std::cos(a), from.y + r * std::sin(a), from.z });
            }
        }
    }
    std::map<std::string, int> why;
    for (auto c : cands) {
        if (!GroundAt(c.x, c.y, from.z, c.z)) {
            ++why["the land here is not loaded"];
            continue;
        }
        const auto spot = CheckSpot(ws->GetFormID(), c, heading, 0, 2, nullptr, player, BD::kTypeTheme[2]);
        if (!spot.ok) {
            ++why[spot.why.substr(0, spot.why.find(" ("))];
            continue;
        }
        // you stand behind the spot, so the camp set up in front of you is centred on it
        RE::NiPoint3 at{ c.x - kFront * std::sin(heading), c.y - kFront * std::cos(heading), c.z };
        float        gz = c.z;
        if (GroundAt(at.x, at.y, c.z, gz)) {
            at.z = gz;
        }
        if (camp) {
            Bundles::PackUpNoReturn(4);
        }
        player->SetPosition(RE::NiPoint3{ at.x, at.y, at.z + 40.0f }, true);
        logger::info("Test: flat site at ({:.0f}, {:.0f}, {:.0f}) in {:08X}, {:.0f} units from the search centre (hop {})", c.x, c.y, c.z, ws->GetFormID(),
            Dist2D(c, from), a_hop);
        return std::format("PASS|a spot where a base may be founded: ({:.0f}, {:.0f}) in {:08X}, {:.0f} m from the search centre{}; the camp packed away, you moved there", c.x,
            c.y, ws->GetFormID(), Dist2D(c, from) / Settings::kUnitsPerMeter, a_hop ? std::format(" (after {} move(s) to open land)", a_hop) : std::string{});
    }
    std::string list;
    for (const auto& [w, n] : why) {
        list += std::format("{}{} x{}", list.empty() ? "" : "; ", w, n);
    }
    if (a_hop < static_cast<int>(std::size(kHops)) && st.autoTestFlatX == 0.0f && st.autoTestFlatY == 0.0f) {
        if (auto* m = Ref(kHops[a_hop])) {
            player->MoveTo(m);
            logger::info("Test: flat site: nothing here ({}); moving to {:08X}", list, kHops[a_hop]);
            return std::format("HOP|nothing near ({:.0f}, {:.0f}) in {:08X} ({}); moved to carriage marker {:08X}", from.x, from.y, ws->GetFormID(), list, kHops[a_hop]);
        }
    }
    return std::format("WARN|no spot among {} candidate(s): {}", cands.size(), list);
}

struct ArrangeTestState
{
    bool         pending{ false };
    RE::FormID   ref{ 0 };
    RE::NiPoint3 center{};
    std::size_t  n0{ 0 };
};
ArrangeTestState g_arrTest;

std::vector<TestLine> TestArrangeFinish()
{
    std::vector<TestLine> out;
    if (!g_arrTest.pending) {
        return out;
    }
    g_arrTest.pending = false;
    const auto& st = Settings::Get();
    Arrange::TestKey(static_cast<std::uint32_t>(st.arrangeKey));
    RE::FormID x = 0;
    float      a = 0, b = 0, c = 0;
    const bool still = Arrange::TestHeld(x, a, b, c);
    const auto n1 = Arrange::CountWithin(g_arrTest.center, 3000.0f);
    const auto reset = Arrange::ResetWithin(g_arrTest.center, 3000.0f);
    const auto n2 = Arrange::CountWithin(g_arrTest.center, 3000.0f);
    out.push_back(Mk(!still && n1 == g_arrTest.n0 + 1 && reset >= 1 && n2 == 0 ? "PASS" : "FAIL", "a camp piece arranged, then reset to its spot",
        std::format("{:08X}: holding after G {}, arranged {} -> {}, {} put back, {} left", g_arrTest.ref, still, g_arrTest.n0, n1, reset, n2)));
    return out;
}

// 0.31.6: the camp is packed away and pitched again where the player stands (clearing and ground placement run on the real spot)
std::vector<TestLine> TestCampReplace()
{
    std::vector<TestLine> out;
    for (const auto& l : Bundles::TestReplaceCamp()) {
        out.push_back(Mk(l[0].c_str(), l[1], l[2]));
    }
    return out;
}

// 0.32.0: live placement on the real camp. The chest is held and aimed (from above, straight down) at spots around the
// camp; it must rest on the surface there, fit somewhere, be refused on top of the workbench's spot and on the player,
// turn with the wheel, snap to the camp's grid, set down only where it fits, and go back with Esc and Delete.
std::vector<TestLine> TestLivePlacement(RE::FormID a_chest, RE::FormID a_bench)
{
    std::vector<TestLine> out;
    const auto&           st = Settings::Get();
    auto*                 player = RE::PlayerCharacter::GetSingleton();
    auto*                 chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(a_chest);
    auto*                 bench = RE::TESForm::LookupByID<RE::TESObjectREFR>(a_bench);
    Bundles::CampInfo     ci;
    if (!player || !chest || !bench || !Bundles::CampFrame(4, ci)) {
        out.push_back(Mk("SKIP", "live placement", "no camp, chest or workbench"));
        return out;
    }
    const auto from = chest->GetPosition();
    if (!Arrange::HoldRef(a_chest)) {
        out.push_back(Mk("FAIL", "live placement: the chest can be held", ""));
        return out;
    }
    const auto pp = player->GetPosition();
    const RE::NiPoint3 down{ 0.0f, 0.0f, -1.0f };
    // a spot around the camp where it fits: 8 directions at 1.1x the camp's radius
    RE::NiPoint3          good{};
    Arrange::LiveProbe    gp;
    std::string           tried;
    bool                  found = false;
    for (int k = 0; k < 8 && !found; ++k) {
        const float a = ci.heading + k * 0.785398f;
        const float r = std::max(ci.radius * 1.1f, 260.0f);
        const RE::NiPoint3 spot{ ci.center.x + std::sin(a) * r, ci.center.y + std::cos(a) * r, ci.groundZ + 400.0f };
        Arrange::TestAim(&spot, &down);
        Arrange::TestSetHeld(1500.0f, 0.0f, 0.0f);
        const auto p = Arrange::TestLiveFrame();
        tried += std::format("{}{}: {}", tried.empty() ? "" : "; ", k, Arrange::TestFitText(p.fit));
        if (p.holding && p.fit == 0) {
            found = true;
            good = spot;
            gp = p;
        }
    }
    out.push_back(Mk(gp.hook ? "PASS" : "WARN", "live placement: the input dispatch hook is in (wheel, clicks, Esc)", gp.hook ? "installed" : "not installed: keys and G only"));
    out.push_back(Mk(found ? "PASS" : "FAIL", "live placement: the chest fits on a free spot around the camp", found ? tried : "no spot fits: " + tried));
    if (found) {
        out.push_back(Mk(std::abs(gp.bottomGap) <= 6.0f ? "PASS" : "FAIL", "live placement: the held chest rests on the surface under the crosshair",
            std::format("bottom {:+.1f} units from the surface, lean {:.1f}/{:.1f} deg, collision while held {} (lean signs: {})", gp.bottomGap, gp.tiltX * 57.2958f,
                gp.tiltY * 57.2958f, gp.collision, gp.leanSigns)));
        out.push_back(Mk(!gp.collision || !st.arrangeNoCollision ? "PASS" : "FAIL", "live placement: no collision while held", std::format("collision {}", gp.collision)));
        out.push_back(Mk(gp.drawnGap >= 0.0f && gp.drawnGap <= 2.0f ? "PASS" : "FAIL", "live placement (0.32.1): the chest's drawn 3D moves with it",
            gp.drawnGap < 0.0f ? std::string("no 3D") : std::format("3D {:.1f} units from its position", gp.drawnGap)));
        // looking straight ahead from 400 up, the hold distance 150: it floats in front of the eye, red (nothing to stand on)
        const RE::NiPoint3 ahead{ std::sin(ci.heading), std::cos(ci.heading), 0.0f };
        Arrange::TestAim(&good, &ahead);
        Arrange::TestSetHeld(150.0f, 0.0f, 0.0f);
        const auto fp = Arrange::TestLiveFrame();
        const float along = (fp.pos.x - good.x) * ahead.x + (fp.pos.y - good.y) * ahead.y;
        out.push_back(Mk(fp.fit == 1 && std::abs(along - 150.0f) < 40.0f && fp.pos.z > ci.groundZ + 250.0f ? "PASS" : "FAIL",
            "live placement (0.32.1): held up in the air it floats on the crosshair and shows red",
            std::format("{:.0f} units ahead, {:.0f} above the ground, {}", along, fp.pos.z - ci.groundZ, Arrange::TestFitText(fp.fit))));
        Arrange::TestAim(&good, &down);
        Arrange::TestSetHeld(1500.0f, 0.0f, 0.0f);
        Arrange::TestLiveFrame();
    }
    {
        std::string why;
        const auto  bp = bench->GetPosition();
        const int   f = Arrange::TestFitAt({ bp.x, bp.y, bp.z }, bench->GetAngle().z, why);
        out.push_back(Mk(f == 6 ? "PASS" : "FAIL", "live placement: red on the workbench's spot (overlap)", std::format("{} ({})", Arrange::TestFitText(f), why)));
        why.clear();
        const int fp = Arrange::TestFitAt({ pp.x, pp.y, pp.z + 2.0f }, 0.0f, why);
        out.push_back(Mk(fp == 5 ? "PASS" : "FAIL", "live placement: red where the player stands", std::format("{} ({})", Arrange::TestFitText(fp), why)));
    }
    if (found) {
        // the wheel turns it by the step
        RE::FormID h = 0;
        float      y0 = 0, r0 = 0, d0 = 0, y1 = 0, r1 = 0, d1 = 0;
        Arrange::TestAim(&good, &down);
        Arrange::TestHeld(h, y0, r0, d0);
        Arrange::TestAct(2);
        Arrange::TestHeld(h, y1, r1, d1);
        const float turned = (y1 - y0) * 57.2958f;
        out.push_back(Mk(std::abs(turned - st.arrangeTurnStep) < 0.1f ? "PASS" : "FAIL", "live placement: a wheel notch turns it", std::format("{:.1f} degrees", turned)));
        // snap: the camp's grid
        Arrange::TestToggleSnap();
        const auto  sp = Arrange::TestLiveFrame();
        Arrange::TestToggleSnap();
        auto        l = PlacementMath::ToLocalFrame(ci.heading, sp.pos.x - ci.center.x, sp.pos.y - ci.center.y);
        const float g = std::max(1.0f, st.arrangeGrid);
        const float ex = std::abs(l.x - std::round(l.x / g) * g), ey = std::abs(l.y - std::round(l.y / g) * g);
        out.push_back(Mk(ex < 0.5f && ey < 0.5f ? "PASS" : "FAIL", "live placement: snap puts it on the camp's grid", std::format("local {:.1f},{:.1f} (grid {:.0f})", l.x, l.y, g)));
        // set down with a click where it fits
        Arrange::TestLiveFrame();
        Arrange::TestAct(0);
        float      a = 0, b = 0, c = 0;
        const bool still = Arrange::TestHeld(h, a, b, c);
        const auto at = chest->GetPosition();
        out.push_back(Mk(!still && Arrange::IsArranged(a_chest) && Dist2D(at, from) > 50.0f ? "PASS" : "FAIL", "live placement: a click sets it down where it fits",
            std::format("holding {}, arranged {}, moved {:.0f} units", still, Arrange::IsArranged(a_chest), Dist2D(at, from))));
        // picked up again, aimed onto the workbench's spot at floor level is refused; Esc puts it back
        Arrange::HoldRef(a_chest);
        Arrange::TestAct(1);
        const bool still2 = Arrange::TestHeld(h, a, b, c);
        out.push_back(Mk(!still2 && Dist2D(chest->GetPosition(), at) < 2.0f ? "PASS" : "FAIL", "live placement: Esc puts it back where it was picked up",
            std::format("holding {}, moved {:.1f}", still2, Dist2D(chest->GetPosition(), at))));
        // Delete: back on its own layout spot
        Arrange::HoldRef(a_chest);
        Arrange::TestKey(static_cast<std::uint32_t>(st.arrangeReset));
        out.push_back(Mk(!Arrange::IsArranged(a_chest) && Dist2D(chest->GetPosition(), from) < 2.0f ? "PASS" : "FAIL", "live placement: Delete puts it back on its own spot",
            std::format("arranged {}, {:.1f} from its spot", Arrange::IsArranged(a_chest), Dist2D(chest->GetPosition(), from))));
        auto* root = chest->Get3D();
        const auto layer = root ? static_cast<int>(root->GetCollisionLayer()) : -1;
        out.push_back(Mk(layer != static_cast<int>(RE::COL_LAYER::kNonCollidable) ? "PASS" : "FAIL", "live placement: collision is back after the set-down", std::format("root layer {}", layer)));
    } else {
        Arrange::TestAct(1);
    }
    Arrange::TestAim(nullptr, nullptr);
    return out;
}

// 0.31.5: the camp's props stand once each, each on its own spot, on the ground; and the arrange key finds them
std::vector<TestLine> TestCampPlacement()
{
    std::vector<TestLine> out;
    const auto            pieces = Bundles::TestCampPieces(4);
    if (pieces.empty()) {
        out.push_back(Mk("SKIP", "camp placement", "no camp standing"));
        return out;
    }
    for (const auto& l : Bundles::TestPlacement(4)) {
        out.push_back(Mk(l[0].c_str(), l[1], l[2]));
    }
    for (const auto& l : Bundles::TestKitHandback()) {  // 0.31.6
        out.push_back(Mk(l[0].c_str(), l[1], l[2]));
    }
    {
        bool       ok = false;
        const auto detail = Arrange::TestKeyPoll(ok);
        out.push_back(Mk(ok ? "PASS" : "FAIL", "the arrange key can be read from the keyboard (poll fallback)", detail));
    }
    const auto& st = Settings::Get();
    RE::FormID  chest = 0, bench = 0;
    for (const auto& p : pieces) {
        if (p.editor == "HW_NeutralChest") {
            chest = p.ref;
        }
        if (p.bench) {
            bench = p.ref;
        }
    }
    const bool reg = chest && bench && Arrange::TestRegistered(chest) && Arrange::TestRegistered(bench);
    out.push_back(Mk(reg ? "PASS" : "FAIL", "the arrange key finds the camp's chest and workbench", std::format("chest {:08X}, workbench {:08X}", chest, bench)));
    if (chest) {  // G on the chest right after the set-down picks it up; Backspace puts it back
        Arrange::TestLook(chest);
        Arrange::TestKey(static_cast<std::uint32_t>(st.arrangeKey));
        RE::FormID h = 0;
        float      a = 0, b = 0, c = 0;
        const bool held = Arrange::TestHeld(h, a, b, c);
        Arrange::TestKey(static_cast<std::uint32_t>(st.arrangeCancel));
        const bool after = Arrange::TestHeld(h, a, b, c);
        Arrange::TestLook(0);
        out.push_back(Mk(held && !after ? "PASS" : "FAIL", "G after the set-down picks up the chest", std::format("holding after G {}, after Backspace {}", held, after)));
    }
    if (chest && bench && Settings::Get().arrangeLive) {
        for (const auto& l : TestLivePlacement(chest, bench)) {
            out.push_back(l);
        }
    }
    return out;
}

std::vector<TestLine> TestArrangeFlow()
{
    std::vector<TestLine> out;
    auto*                 player = RE::PlayerCharacter::GetSingleton();
    Bundles::CampInfo     ci;
    if (!player || !C2B() || !Bundles::CampFrame(4, ci)) {
        out.push_back(Mk("SKIP", "arrange and build flow", "no camp standing"));
        return out;
    }
    const auto& st = Settings::Get();
    // build: the first camp-rank piece that is not a structure
    std::size_t piece = Arrange::Catalog::kPieces.size();
    for (std::size_t i = 0; i < Arrange::Catalog::kPieces.size(); ++i) {
        const auto& p = Arrange::Catalog::kPieces[i];
        if (Arrange::Catalog::kCats[p.cat].rank <= CampRank() && p.role == 0) {
            piece = i;
            break;
        }
    }
    if (piece >= Arrange::Catalog::kPieces.size()) {
        out.push_back(Mk("FAIL", "a piece to build", "none at this rank"));
        return out;
    }
    const auto& p = Arrange::Catalog::kPieces[piece];
    for (const auto& c : p.cost) {
        if (auto* f = c.n ? CatForm(c.id) : nullptr) {
            player->AddObjectToContainer(f, nullptr, c.n, nullptr);
        }
    }
    std::vector<std::int32_t> have;
    for (const auto& c : p.cost) {
        have.push_back(c.n ? CountItem(player, CatForm(c.id)) : 0);
    }
    const auto  stash0 = Arrange::StashCount();
    std::string missing;
    const bool  paid = PayPiece(p, true, missing);
    if (paid) {
        Arrange::AddToStash(static_cast<std::uint16_t>(piece));
    }
    bool spent = true;
    for (std::size_t k = 0; k < p.cost.size(); ++k) {
        if (p.cost[k].n) {
            spent = spent && CountItem(player, CatForm(p.cost[k].id)) == have[k] - p.cost[k].n;
        }
    }
    out.push_back(Mk(paid && spent && Arrange::StashCount() == stash0 + 1 ? "PASS" : "FAIL", "a piece built into the stash (materials, no gold)",
        std::format("{} ({}): stash {} -> {}{}", p.label, CostText(p), stash0, Arrange::StashCount(), missing.empty() ? "" : ", short " + missing)));
    // place it: held in front of you
    const auto free0 = Arrange::FreeCount();
    const bool placed = Arrange::PlaceFromStash(static_cast<std::uint16_t>(piece));
    RE::FormID held = 0;
    float      yaw0 = 0.0f, raise0 = 0.0f, dist0 = 0.0f;
    const bool holding = Arrange::TestHeld(held, yaw0, raise0, dist0);
    out.push_back(Mk(placed && holding && held && Arrange::StashCount() == stash0 ? "PASS" : "FAIL", "placing it from the stash holds it",
        std::format("ref {:08X}, stash {}", held, Arrange::StashCount())));
    if (!holding) {
        return out;
    }
    // the keys
    struct K
    {
        int         code;
        const char* name;
    };
    std::string keys;
    bool        keysOk = true;
    auto        press = [&](int a_code, const char* a_name, auto a_ok) {
        float y0 = 0, r0 = 0, d0 = 0, y1 = 0, r1 = 0, d1 = 0;
        RE::FormID id = 0;
        Arrange::TestHeld(id, y0, r0, d0);
        Arrange::TestKey(static_cast<std::uint32_t>(a_code));
        Arrange::TestHeld(id, y1, r1, d1);
        const bool ok = a_ok(y1 - y0, r1 - r0, d1 - d0);
        keysOk = keysOk && ok;
        keys += std::format("{}{} {}", keys.empty() ? "" : ", ", a_name, ok ? "ok" : "NO");
    };
    press(st.arrangeTurnRight, "turn right", [](float y, float, float) { return y > 0.0f; });
    press(st.arrangeTurnLeft, "turn left", [](float y, float, float) { return y < 0.0f; });
    press(st.arrangeRaise, "raise", [](float, float r, float) { return r > 0.0f; });
    press(st.arrangeLower, "lower", [](float, float r, float) { return r < 0.0f; });
    press(st.arrangeFarther, "farther", [](float, float, float d) { return d > 0.0f; });
    press(st.arrangeNearer, "nearer", [](float, float, float d) { return d < 0.0f; });
    out.push_back(Mk(keysOk ? "PASS" : "FAIL", "arrange keys move the held piece", keys));
    // set it down (G)
    Arrange::TestKey(static_cast<std::uint32_t>(st.arrangeKey));
    RE::FormID x = 0;
    float      a = 0, b = 0, c = 0;
    const bool still = Arrange::TestHeld(x, a, b, c);
    out.push_back(Mk(!still && Arrange::IsFree(held) && Arrange::FreeCount() == free0 + 1 ? "PASS" : "FAIL", "set down (G)",
        std::format("holding {}, built pieces standing {} -> {}", still, free0, Arrange::FreeCount())));
    if (still) {
        Arrange::TestKey(static_cast<std::uint32_t>(st.arrangeReset));
        return out;
    }
    // pick up and cancel (Backspace): it stays a standing piece where it was
    auto*      r = Ref(held);
    const auto at = r ? r->GetPosition() : RE::NiPoint3{};
    Arrange::HoldRef(held);
    const bool h2 = Arrange::TestHeld(x, a, b, c);
    Arrange::TestKey(static_cast<std::uint32_t>(st.arrangeCancel));
    const bool still2 = Arrange::TestHeld(x, a, b, c);
    const auto at2 = r ? r->GetPosition() : RE::NiPoint3{};
    out.push_back(Mk(h2 && !still2 && Arrange::IsFree(held) && Dist2D(at, at2) < 2.0f ? "PASS" : "FAIL", "picked up again and cancelled (Backspace)",
        std::format("held {}, then holding {}, moved {:.1f} units", h2, still2, Dist2D(at, at2))));
    // pick up and store (Delete): back into the stash
    Arrange::HoldRef(held);
    Arrange::TestKey(static_cast<std::uint32_t>(st.arrangeReset));
    const bool still3 = Arrange::TestHeld(x, a, b, c);
    out.push_back(Mk(!still3 && !Arrange::IsFree(held) && Arrange::StashCount() == stash0 + 1 && Arrange::FreeCount() == free0 ? "PASS" : "FAIL",
        "stored back in the stash (Delete)", std::format("stash {}, built pieces standing {}", Arrange::StashCount(), Arrange::FreeCount())));
    // a camp layout piece: pick up, cancel; pick up, raise, set down (arranged); put back
    if (auto* lay = ci.anchor; lay && !Arrange::IsFree(lay->GetFormID())) {
        const auto lp = lay->GetPosition();
        const bool l1 = Arrange::HoldRef(lay->GetFormID());
        Arrange::TestKey(static_cast<std::uint32_t>(st.arrangeTurnRight));
        Arrange::TestKey(static_cast<std::uint32_t>(st.arrangeCancel));
        const bool lh = Arrange::TestHeld(x, a, b, c);
        out.push_back(Mk(l1 && !lh && Dist2D(lp, lay->GetPosition()) < 2.0f ? "PASS" : "FAIL", "a camp piece picked up and put back (Backspace)",
            std::format("{:08X}: held {}, holding after {}", lay->GetFormID(), l1, lh)));
        // picked up, raised and turned now; set down by TestArrangeFinish after the held piece has followed for a while
        g_arrTest.n0 = Arrange::CountWithin(ci.center, 3000.0f);
        g_arrTest.center = ci.center;
        g_arrTest.ref = lay->GetFormID();
        g_arrTest.pending = Arrange::HoldRef(lay->GetFormID());
        for (int k = 0; k < 3; ++k) {
            Arrange::TestKey(static_cast<std::uint32_t>(st.arrangeRaise));
            Arrange::TestKey(static_cast<std::uint32_t>(st.arrangeTurnLeft));
            Arrange::TestKey(static_cast<std::uint32_t>(st.arrangeFarther));
        }
    } else {
        out.push_back(Mk("SKIP", "a camp piece arranged", "the camp's anchor is not loaded"));
    }
    return out;
}
