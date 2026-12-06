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


// 0.36.0 camp crafting, Hearthfire style (docs/plans/camp-crafting.md): every catalog piece has its own spot in the
// camp layout, as Hearthfire builds into fixed slots. Crafting a piece at the Builder Workbench builds it there; nothing
// is carried or placed by hand. Pieces that share a group (the bedroll and the bed, the lean-to and the tents, the
// chests...) swap: a group with one spot holds one of them, a group with more spots fills the next free one.
//
// The one rule when a group is full: the new piece takes the first spot that holds a different piece, and that piece
// is taken down with its full materials back into your pack (its contents too). If every spot already holds the same
// piece, nothing is built and the materials come back.
//
// Spots are in the camp's frame (units, y forward; the fire at 0,-60), the same frame the camp layout uses; a founded
// base keeps the camp's frame, so the same table serves both. Built pieces remember their spot as before, so packing up
// and pitching again puts every piece back. Included in Arrange.cpp's private namespace after BuildKits.inl.

constexpr float kSlotFace = 9999.0f;  // turn to face the fire
struct SlotSpot
{
    float x{ 0 }, y{ 0 }, yaw{ kSlotFace };  // yaw in degrees in the camp's frame
};
struct SlotGroup
{
    const char*                   name;
    const char*                   where;
    std::vector<const char*>      labels;
    std::vector<SlotSpot>         spots;
};
std::vector<SlotSpot> SlotRing(float a_r, int a_n, float a_offDeg, bool a_skipFront)
{
    std::vector<SlotSpot> v;
    for (int k = 0; k < a_n; ++k) {
        const float deg = a_offDeg + 360.0f * static_cast<float>(k) / static_cast<float>(a_n);
        if (a_skipFront && std::abs(std::remainder(deg - 180.0f, 360.0f)) < 1.0f) {
            continue;  // the gate's spot
        }
        const float a = deg * kPi / 180.0f;
        v.push_back(SlotSpot{ a_r * std::sin(a), a_r * std::cos(a), deg + 90.0f });  // along the ring
    }
    return v;
}
const std::vector<SlotGroup>& SlotGroups()
{
    static const std::vector<SlotGroup> g{
        // the camp (the fire at 0,-60; the basic camp's bench at 235,20 and its hides at 0,185 / -150,-140 / 150,-140)
        { "workbench", "by the fire, on the right", { "Builder workbench" }, { { 235, 20, 270 } } },
        { "shelter", "behind the fire", { "Hide lean-to", "Nordic tent", "Imperial tent" }, { { 0, 190, 180 } } },
        { "beds", "under the shelter, then either side of it", { "Bedroll", "Bed" }, { { 0, 200, 180 }, { -300, 330 }, { 300, 330 } } },
        // 0.36.2: the basic camp lays three hides (under the shelter spot (0,185) and either side of the fire at (-150,-140) and
        // (150,-140), about 145 wide), so crafted floors go farther out: the camp's flanks, then in front of the fire
        { "floors", "out on either side of the camp, then in front of the fire", { "Small rug", "Rug", "Long runner", "Round rug", "Fur rug", "Fur rug, dark", "Fur rug, large", "Plank floor", "Plank floor, worn" },
            { { -320, -90 }, { 320, -90 }, { 0, -300, 0 } } },
        { "foundation", "on the left of the camp", { "Wooden platform", "Wooden platform, open", "Stone platform" }, { { -520, 120, 90 } } },
        { "storage", "left of the fire, then by the workbench", { "Storage chest", "Hunter's chest", "Caravan trunk", "Chest of drawers" }, { { -190, 110, 90 }, { -230, -30, 90 }, { 330, 170, 270 } } },
        { "cooking", "at the fire", { "Cooking pot" }, { { 0, -98, 0 } } },
        { "woodpile", "beside the fire", { "Firewood pile" }, { { -120, 30 } } },
        { "trophy board", "by the workbench", { "Trophy board" }, { { 330, -120 } } },
        { "wall trophy", "beside the trophy board", { "Cat's Eye charm" }, { { 390, -20, 270 } } },
        { "lights", "at the corners of the camp", { "Lantern", "Candle stand", "Brazier", "Standing brazier" }, { { -330, -300, 0 }, { 330, -300, 0 }, { -380, 300, 0 }, { 380, 300, 0 } } },
        { "seats", "around the fire", { "Chair", "Bench", "Jarl's chair" }, { { 150, -150 }, { -150, -150 }, { 0, -240 } } },
        { "table", "on the left, by the storage", { "Square table", "Round table", "Fine table", "Long hall table" }, { { -420, -120, 90 } } },
        { "shelf", "behind the storage", { "Tall shelf" }, { { -330, 240, 90 } } },
        { "decor", "around the camp", { "Crate", "Planter", "Banner post", "Imperial banner", "Stormcloak banner" }, { { -480, -330 }, { 480, -330 }, { -150, 480 } } },
        { "hitching post", "at the edge of the camp", { "Hitching post" }, { { -560, -500, 45 } } },
        // the crafting stations, each its own spot in a ring around the camp
        { "tanning rack", "back left", { "Tanning rack" }, { { -450, 320 } } },
        { "drying rack", "on the left", { "Drying rack" }, { { -620, 60, 90 } } },
        { "grindstone", "front left", { "Grindstone" }, { { -560, -160 } } },
        { "smithing workbench", "front right", { "Workbench" }, { { 560, -160 } } },
        { "anvil", "on the right", { "Anvil" }, { { 620, 60, 270 } } },
        { "smelter", "back right", { "Smelter" }, { { 640, 320 } } },
        { "alchemy lab", "at the back, left", { "Alchemy lab" }, { { -260, 560 } } },
        { "arcane enchanter", "at the back, right", { "Arcane enchanter" }, { { 260, 560 } } },
        { "arcane altar", "at the back", { "Arcane altar" }, { { 0, 640, 180 } } },
        { "blood chalice", "back left corner", { "Blood chalice" }, { { -480, 560 } } },
        { "fletching bench", "front left corner", { "Fletching bench" }, { { -640, -420 } } },
        { "bow rack", "on the far left", { "Bow rack" }, { { -760, -200 } } },
        { "weapon rack", "front right corner", { "Weapon rack" }, { { 700, -420 } } },
        { "training dummy", "in front of the camp", { "Training dummy" }, { { 0, -700, 0 } } },
        // add-ons
        { "ward totem", "back right corner", { "Ward totem" }, { { 560, 560 } } },
        { "lair heart", "behind the shelter", { "Heart of Mercy", "Heart of Stone", "Heart of Sigils", "Tonal Heart", "Heart of Flame", "Heart of Veils" }, { { 120, 480, 180 } } },
        // a base (camp rank III and up): halls, the palisade, walls, a gate, towers and the keep
        { "halls", "behind the camp, then either side", { "Large Imperial tent (hall)", "Large Nordic tent (hall)" }, { { 0, 1150, 180 }, { -1150, 500 }, { 1150, 500 } } },
        { "fence", "a ring around the camp", { "Plank fence", "Woven fence", "Stake fence" }, SlotRing(1500.0f, 12, 0.0f, true) },
        { "stakes", "outside the fence", { "Stake" }, SlotRing(1800.0f, 12, 15.0f, false) },
        { "walls", "the outer ring", { "Imperial wall", "Stockade wall", "Stockade corner", "Timber wall" }, SlotRing(2600.0f, 12, 0.0f, true) },
        { "gate", "the front of the outer ring", { "Plank fence gate", "Imperial wall gate" }, { { 0, -2600, 270 } } },
        { "towers", "the corners of the outer ring", { "Stockade tower", "Imperial gate tower" }, SlotRing(2700.0f, 4, 45.0f, false) },
        { "keep", "at the back of the base", { "Imperial keep tower" }, { { 0, 1900, 180 } } },
    };
    return g;
}
const SlotGroup* SlotGroupOf(std::uint16_t a_piece)
{
    if (!IsCat(a_piece)) {
        return nullptr;
    }
    const std::string_view label = Catalog::kPieces[a_piece].label;
    for (const auto& g : SlotGroups()) {
        if (std::ranges::any_of(g.labels, [&](const char* l) { return label == l; })) {
            return &g;
        }
    }
    return nullptr;
}
float SlotYaw(const SlotSpot& a_s)
{
    if (a_s.yaw != kSlotFace) {
        return a_s.yaw * kPi / 180.0f;
    }
    return std::atan2(-a_s.x, -60.0f - a_s.y);  // face the fire
}
RE::TESBoundObject* SlotMat(std::uint32_t a_id)
{
    auto* dh = RE::TESDataHandler::GetSingleton();
    return dh ? dh->LookupForm<RE::TESBoundObject>(a_id, "Skyrim.esm") : nullptr;
}
// a piece's full materials back into your pack (none under debug free crafting: it cost nothing)
std::string SlotRefund(std::uint16_t a_piece)
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    if (!p || !IsCat(a_piece) || Debug().freeCost) {
        return {};
    }
    std::string out;
    for (const auto& c : Catalog::kPieces[a_piece].cost) {
        if (auto* m = c.id && c.n ? SlotMat(c.id) : nullptr) {
            p->AddObjectToContainer(m, nullptr, c.n, nullptr);
            out += std::format("{}{} {}", out.empty() ? "" : ", ", c.n, m->GetName());
        }
    }
    return out;
}
// the built pieces standing in a group's spots at this home (0: empty)
std::vector<RE::FormID> SlotOccupants(const SlotGroup& a_g, std::uint32_t a_owner)
{
    std::vector<RE::FormID> occ(a_g.spots.size(), 0);
    for (const auto& [id, f] : g_free) {
        if (!f.placed || f.spot.owner != a_owner || SlotGroupOf(f.piece) != &a_g || !Ref(id)) {
            continue;  // only this group's pieces hold its spots (a rug under a chair, a bedroll under the lean-to)
        }
        for (std::size_t k = 0; k < a_g.spots.size(); ++k) {
            if (!occ[k] && std::hypot(f.spot.x - a_g.spots[k].x, f.spot.y - a_g.spots[k].y) < 60.0f) {
                occ[k] = id;
                break;
            }
        }
    }
    return occ;
}
// the home you stand at and its frame (seen by the scan)
bool SlotHome(RE::PlayerCharacter* a_p, Sites::CraftHome& a_h, Frame& a_f)
{
    auto* ws = a_p ? a_p->GetWorldspace() : nullptr;
    if (!ws || !Sites::CraftHomeAt(a_p->GetPosition(), ws->GetFormID(), a_h)) {
        return false;
    }
    auto it = g_frames.find(a_h.owner);
    if (it == g_frames.end() || clock::now() - it->second.seen > 10s) {
        Scan();
        it = g_frames.find(a_h.owner);
    }
    if (it == g_frames.end()) {
        return false;
    }
    a_f = it->second;
    return true;
}
std::string SlotText(std::uint16_t a_piece)
{
    const auto* g = SlotGroupOf(a_piece);
    if (!g) {
        return {};
    }
    if (g->spots.size() == 1) {
        return std::format("Built {}. Crafting another piece for this spot swaps it in; the old one's materials come back to you.", g->where);
    }
    return std::format("Built {} ({} spots). When all are full, a new piece takes the place of a different one; its materials come back to you.", g->where,
        g->spots.size());
}
// build a crafted piece into its spot at the home you stand at; false: not built (the materials came back)
bool SlotBuild(std::uint16_t a_piece, bool a_crafted)
{
    auto*       p = RE::PlayerCharacter::GetSingleton();
    const auto  label = LabelOf(a_piece, 0);
    const auto* g = SlotGroupOf(a_piece);
    Sites::CraftHome h;
    Frame       fr;
    const auto  giveBack = [&](std::string_view a_why) {
        const auto back = SlotRefund(a_piece);
        Notify(std::format("The {} is not built: {}.{}", label, a_why, back.empty() ? "" : std::format(" Back in your pack: {}.", back)));
        logger::info("Camp crafting: {} not built ({}); refunded {}", label, a_why, back.empty() ? "nothing" : back);
        return false;
    };
    if (!p || !g) {
        return giveBack("it has no spot in the camp layout");
    }
    if (!SlotHome(p, h, fr)) {
        return giveBack("camp pieces are built at your camp or base");
    }
    const auto occ = SlotOccupants(*g, h.owner);
    std::size_t k = occ.size();
    for (std::size_t i = 0; i < occ.size() && k == occ.size(); ++i) {
        if (!occ[i]) {
            k = i;
        }
    }
    for (std::size_t i = 0; i < occ.size() && k == occ.size(); ++i) {
        if (const auto it = g_free.find(occ[i]); it != g_free.end() && it->second.piece != a_piece) {
            k = i;
        }
    }
    if (k == occ.size()) {
        return giveBack(occ.size() == 1 ? std::format("a {} already stands {}", label, g->where) : std::format("all {} spots {} already hold one", occ.size(), g->where));
    }
    std::string swapped;
    if (const auto old = occ[k]) {
        const auto it = g_free.find(old);
        const auto oldPiece = it != g_free.end() ? it->second.piece : kFormPiece;
        swapped = LabelOf(oldPiece, it != g_free.end() ? it->second.form : 0);
        ToStash(old, nullptr, false);  // its contents into your pack
        if (IsCat(oldPiece) && TakeFromStash(oldPiece)) {
            const auto back = SlotRefund(oldPiece);
            swapped += back.empty() ? "" : std::format(" (back in your pack: {})", back);
        }
    }
    const auto& s = g->spots[k];
    float       wx = 0.0f, wy = 0.0f;
    ToWorld(fr.heading, s.x, s.y, wx, wy);
    const RE::NiPoint3 at{ fr.center.x + wx, fr.center.y + wy, fr.center.z };
    auto*              r = Spawn(a_piece, 0, at, fr.heading + SlotYaw(s));
    if (!r) {
        return giveBack("the game could not place it");
    }
    const float floor = FloorAt(r, at.x, at.y, at.z);
    r->SetPosition(RE::NiPoint3{ at.x, at.y, floor + BottomOffset(r) });
    Sync3D(r);
    auto& f = g_free[r->GetFormID()];
    f.placed = 1;
    f.spot = SpotOf(r, h.owner, true);
    f.spot.x = s.x, f.spot.y = s.y;  // exactly the spot, so the group finds it again
    MoveExtras(f, r);
    Changed(r);
    Sounds::Play(Sounds::Cue::Craft);
    if (a_crafted || !swapped.empty()) {
        Notify(swapped.empty() ? std::format("{} built {}.", label, g->where) : std::format("{} built {}; it replaces the {}.", label, g->where, swapped));
    }
    logger::info("Camp crafting: {} built in {} spot {} of {} ({:08X}){}", label, g->name, k + 1, g->spots.size(), r->GetFormID(),
        swapped.empty() ? "" : std::format(", replacing the {}", swapped));
    return true;
}

// ---- upkeep: redeploy after a pitch, pieces an old save left in the stash, the retired workbench storage ----
bool              g_slotCampUp{ false };
clock::time_point g_slotRedeployAt{}, g_slotStashAt{};
bool              g_slotStorageChecked{ false };
void SlotsInstall()
{
    std::size_t missing = 0;
    for (std::uint16_t i = 0; i < Catalog::kPieces.size(); ++i) {
        if (!SlotGroupOf(i)) {
            logger::warn("Camp crafting: {} has no spot", Catalog::kPieces[i].label);
            ++missing;
        }
    }
    logger::info("Camp crafting: {} spot groups, {} of {} pieces with a spot", SlotGroups().size(), Catalog::kPieces.size() - missing, Catalog::kPieces.size());
}
void SlotsRevert()
{
    g_slotCampUp = false;
    g_slotRedeployAt = g_slotStashAt = {};
    g_slotStorageChecked = false;
}
void SlotsTick(RE::PlayerCharacter* a_p)
{
    auto*      ui = RE::UI::GetSingleton();
    const auto now = clock::now();
    if (!ui || ui->GameIsPaused() || ui->IsMenuOpen(RE::CraftingMenu::MENU_NAME)) {
        return;
    }
    // 0.35.0's workbench storage is retired: anything left in it comes back to you once
    if (!g_slotStorageChecked) {
        g_slotStorageChecked = true;
        auto* dh = RE::TESDataHandler::GetSingleton();
        if (const auto id = dh ? dh->LookupFormID(0x809, "Renzo-Hearthward.esp") : 0) {
            if (auto* store = Ref(id); store && store->GetBaseObject() && store->GetBaseObject()->Is(RE::FormType::Container)) {
                if (const auto n = EmptyInto(store, a_p); n > 0) {
                    Notify(std::format("The workbench storage is gone: {} item{} from it are back in your pack.", n, n == 1 ? "" : "s"));
                    logger::info("Camp crafting: {} item(s) moved from the retired workbench storage into the pack", n);
                }
            }
        }
    }
    // pitching the camp again puts back every piece it had when it was packed
    const auto camp = OwnerId('C', "4");
    const auto f = g_frames.find(camp);
    const bool up = f != g_frames.end() && now - f->second.seen < 5s;
    if (up && !g_slotCampUp) {
        g_slotRedeployAt = now + 3s;
    }
    g_slotCampUp = up;
    if (g_slotRedeployAt != clock::time_point{} && now >= g_slotRedeployAt) {
        g_slotRedeployAt = {};
        if (std::ranges::any_of(g_stash, [&](const Stashed& s) { return s.hasSpot && s.spot.owner == camp; })) {
            if (const auto n = PutBackRemembered(); n > 0) {
                Notify(std::format("Your camp is pitched as you left it: {} piece{} back in place.", n, n == 1 ? "" : "s"));
            }
        }
    }
    // an older save's built pieces still waiting in the stash go to their spots (or back into materials)
    if (now < g_slotStashAt) {
        return;
    }
    g_slotStashAt = now + 5s;
    Sites::CraftHome h;
    Frame       fr;
    if (!std::ranges::any_of(g_stash, [](const Stashed& s) { return !s.hasSpot && IsCat(s.piece); }) || !SlotHome(a_p, h, fr)) {
        return;
    }
    std::vector<std::uint16_t> todo;
    for (const auto& s : g_stash) {
        if (!s.hasSpot && IsCat(s.piece) && todo.size() < 16) {
            todo.push_back(s.piece);
        }
    }
    for (const auto piece : todo) {
        if (TakeFromStash(piece)) {
            SlotBuild(piece, false);
        }
    }
    logger::info("Camp crafting: {} stashed piece(s) from an older version built into their spots (or refunded)", todo.size());
}

// test mode: every piece has a spot; a crafted piece builds into it and a variant swaps (main thread)
std::vector<std::array<std::string, 3>> SlotTests()
{
    std::vector<std::array<std::string, 3>> out;
    std::string                              none;
    for (std::uint16_t i = 0; i < Catalog::kPieces.size(); ++i) {
        if (!SlotGroupOf(i)) {
            none += std::format("{}{}", none.empty() ? "" : ", ", Catalog::kPieces[i].label);
        }
    }
    out.push_back({ none.empty() ? "PASS" : "FAIL", "every catalog piece has a spot", none.empty() ? std::format("{} pieces, {} groups", Catalog::kPieces.size(), SlotGroups().size()) : none });
    auto*       p = RE::PlayerCharacter::GetSingleton();
    Sites::CraftHome h;
    Frame       fr;
    if (!p || !SlotHome(p, h, fr)) {
        out.push_back({ "SKIP", "crafting builds into the spot", "stand at your camp or base" });
        return out;
    }
    auto&      dbg = Debug();
    const bool wasFree = dbg.freeCost;
    dbg.freeCost = true;  // no materials taken or given by the test
    auto idx = [](std::string_view a_l) {
        for (std::uint16_t i = 0; i < Catalog::kPieces.size(); ++i) {
            if (a_l == Catalog::kPieces[i].label) {
                return i;
            }
        }
        return static_cast<std::uint16_t>(0xFFFF);
    };
    const auto  lean = idx("Hide lean-to"), tent = idx("Nordic tent");
    const auto* g = SlotGroupOf(lean);
    const auto  before = g ? SlotOccupants(*g, h.owner)[0] : 0;
    const bool  b1 = g && SlotBuild(lean, false);
    const auto  occ1 = g ? SlotOccupants(*g, h.owner)[0] : 0;
    const auto  it1 = g_free.find(occ1);
    out.push_back({ b1 && it1 != g_free.end() && it1->second.piece == lean ? "PASS" : "FAIL", "a crafted lean-to stands in the shelter spot",
        std::format("{:08X}{}", occ1, before ? std::format(" (a {:08X} stood there first)", before) : "") });
    const bool b2 = g && SlotBuild(tent, false);
    const auto occ2 = g ? SlotOccupants(*g, h.owner)[0] : 0;
    const auto it2 = g_free.find(occ2);
    auto*      gone = Ref(occ1);
    out.push_back({ b2 && it2 != g_free.end() && it2->second.piece == tent && occ2 != occ1 && (!gone || gone->IsDisabled() || gone->IsDeleted() || !g_free.contains(occ1)) ? "PASS" : "FAIL",
        "a Nordic tent swaps the lean-to out", std::format("{:08X} replaced {:08X}", occ2, occ1) });
    const bool b3 = g && !SlotBuild(tent, false);
    out.push_back({ b3 ? "PASS" : "FAIL", "the same piece again is refused (one spot, already a tent)", "" });
    if (occ2 && g_free.contains(occ2)) {  // take the test tent down again
        ToStash(occ2, nullptr, true);
        TakeFromStash(tent);
    }
    dbg.freeCost = wasFree;
    return out;
}
