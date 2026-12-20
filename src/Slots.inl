// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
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
// 0.36.3: a few pieces take another spot than their group's. The hide lean-to's roof slopes along its length, tall at the open
// end, so it stands turned to put that open end toward the fire (yaw 270 in the camp's frame); the bedroll or bed under it then
// lies across the slope, under the tall part of the roof, clear of its logs. The tents keep the group's spots. A row names the
// group, the label it is for (nullptr: any), the shelter that has to stand there (nullptr: any), the spot index and the spot.
struct SlotSpecial
{
    const char*          group;
    const char*          label;
    const char*          shelter;
    std::size_t          spot;
    SlotSpot             at;
};
const std::vector<SlotSpecial>& SlotSpecials()
{
    static const std::vector<SlotSpecial> g{
        { "shelter", "Hide lean-to", nullptr, 0, { 0, 205, 270 } },
        // 0.37.2: the Fine and Noble beds are too wide for the shelter, so their first spot is beside it
        { "beds", "Fine bed", nullptr, 0, { 200, 170, 180 } },
        { "beds", "Noble bed", nullptr, 0, { 200, 170, 180 } },
        { "beds", nullptr, "Hide lean-to", 0, { 0, 120, 90 } },
    };
    return g;
}
// where a group's spot was before 0.36.3 moved it: a piece an older save left there is found and moved to the spot it has now
struct SlotLegacy
{
    const char* group;
    std::size_t spot;
    float       x, y;
};
const std::vector<SlotLegacy>& SlotLegacies()
{
    static const std::vector<SlotLegacy> g{
        { "shelter", 0, 0, 190 }, { "beds", 0, 0, 200 }, { "floors", 0, -320, -90 }, { "floors", 1, 320, -90 }, { "floors", 2, 0, -300 },
        { "training dummy", 0, 0, -700 },  // 0.37.0
        { "chopping block", 0, 250, -590 },  // 0.53.18: its pre-0.53.18 spot (front right, by the stairs)
    };
    return g;
}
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
        { "shelter", "behind the fire", { "Hide lean-to", "Nordic tent", "Imperial tent" }, { { 0, 205, 180 } } },
        { "beds", "under the shelter, then either side of it", { "Bedroll", "Bed", "Fine bed", "Noble bed" }, { { 0, 155, 180 }, { -300, 330 }, { 300, 330 } } },
        // 0.36.2: the basic camp lays three hides (under the shelter spot (0,185) and either side of the fire at (-150,-140) and
        // (150,-140), about 145 wide), so crafted floors go farther out. 0.36.3: the biggest floor (a plank floor, 256 square) and
        // the long runner clear those hides: the camp's flanks (squared up, not turned to the fire), then in front of the fire
        { "floors", "out on either side of the camp, then in front of the fire", { "Small rug", "Rug", "Long runner", "Round rug", "Fur rug", "Fur rug, dark", "Fur rug, large", "Plank floor", "Plank floor, worn" },
            { { -380, -90, 0 }, { 380, -90, 0 }, { 0, -370, 0 } } },
        { "platform", "on the left of the camp", { "Wooden platform", "Wooden platform, open", "Stone platform" }, { { -520, 120, 90 } } },
        { "storage", "left of the fire, then by the workbench", { "Storage chest", "Hunter's chest", "Caravan trunk", "Chest of drawers", "Supplies chest" }, { { -190, 110, 90 }, { -230, -30, 90 }, { 330, 170, 270 } } },
        { "cooking", "over the fire", { "Cooking pot" }, { { 0, -48, 0 } } },  // 0.37.1: the cooking spit straddles the fire, roasts over the flames
        { "woodpile", "outer ring (WNW 284°)", { "Firewood pile" }, { { -776, 194, 104 } } },
        { "trophy board", "by the workbench", { "Trophy board" }, { { 330, -120 } } },
        { "totem", "beside the trophy board", { "Cat's Eye totem" }, { { 385, 60, 0 } } },  // 0.37.1: a carved totem on the ground (was a wall trophy)
        { "lights", "at the corners of the camp", { "Lantern", "Candle stand", "Brazier", "Standing brazier", "Lamp post", "Standing sconce", "Candelabra", "Tall candelabra", "Fire bowl", "Windhelm brazier" }, { { -330, -300, 0 }, { 330, -300, 0 }, { -380, 300, 0 }, { 380, 300, 0 } } },
        { "seats", "around the fire", { "Stool", "Chair", "Bench", "Rough bench", "Fine chair", "Fine bench", "Noble chair", "Jarl's chair" }, { { 150, -150 }, { -150, -150 }, { 0, -240 } } },
        { "table", "on the left, by the storage", { "Rough table", "Square table", "Round table", "Fine table", "Noble table", "Long hall table" }, { { -420, -120, 90 } } },
        { "shelf", "behind the storage", { "Rough shelf", "Common shelf", "Fine shelf", "Noble shelf" }, { { -330, 240, 90 } } },
        { "decor", "around the camp", { "Crate", "Planter", "Banner post", "Imperial banner", "Stormcloak banner" }, { { -480, -330 }, { 480, -330 }, { -150, 480 } } },
        { "hitching post", "south-east approach (SSE 152°)", { "Hitching post" }, { { 357, -671, 332 } } },
        // the crafting stations, each its own spot in a ring around the camp
        // 0.55.8: TanningRackMarker.nif has its rack at +Y (+38..+117) and player standing marker at Y=0; yaw 54 faces marker inward toward camp
        { "tanning rack", "outer ring (ENE 54°)", { "Tanning rack" }, { { 647, 470, 54 } } },
        { "drying rack", "outer ring (ENE 76°)", { "Drying rack" }, { { 776, 194, 256 } } },  // 0.55.5: back on the outer ring
        { "grindstone", "front left", { "Grindstone" }, { { -560, -160 } } },
        { "smithing workbench", "front right", { "Workbench" }, { { 560, -160 } } },
        { "anvil", "on the right", { "Anvil" }, { { 620, 60, 270 } } },
        { "smelter", "outer ring (NW 306°)", { "Smelter" }, { { -647, 470, 126 } } },  // 0.55.5: back on the outer ring
        { "alchemy lab", "at the back, left", { "Alchemy lab" }, { { -240, 310 } } },
        { "arcane enchanter", "at the back, right", { "Arcane enchanter" }, { { 260, 560 } } },
        { "arcane altar", "at the back", { "Arcane altar" }, { { 0, 640, 180 } } },
        { "blood chalice", "back left corner", { "Blood chalice" }, { { -280, 220 } } },
        { "fletching bench", "front left corner", { "Fletching bench" }, { { -640, -420 } } },
        { "bow rack", "on the far left", { "Bow rack" }, { { -760, -200 } } },
        { "weapon rack", "front right corner", { "Weapon rack" }, { { 700, -420 } } },
        { "training dummy", "outer ring (ESE 118°)", { "Training dummy" }, { { 706, -376, 298 } } },  // 0.37.0: was (0,-700), on the stairs
        // add-ons
        // 0.36.3: a bubble ward over the whole camp; one at a time (0.37.3: as wide as the foundation; the old Lesser / Greater labels stay for saved pieces)
        { "ward bubble", "around the whole camp", { "Lesser ward bubble", "Ward bubble", "Greater ward bubble" }, { { 0, 0, 0 } } },
        { "ward totem", "north totem arc (N 0°)", { "Ward totem" }, { { 0, 780, 180 } } },
        { "wayfarer totem", "north totem arc (NE 28°)", { "Wayfarer totem" }, { { 366, 689, 208 } } },
        { "dog bed", "beside the hearth", { "Dog bed" }, { { -135, 165, 35 } } },
        { "lair heart", "behind the shelter", { "Heart of Mercy", "Heart of Stone", "Heart of Sigils", "Tonal Heart", "Heart of Flame", "Heart of Veils" }, { { 120, 480, 180 } } },
        // a base (camp rank III and up): halls, the palisade, walls, a gate, towers and the keep
        { "halls", "behind the north totem arc, then either side", { "Large Imperial tent (hall)", "Large Nordic tent (hall)" }, { { 0, 1650, 180 }, { -1350, 500 }, { 1350, 500 } } },
        { "fence", "a ring around the camp", { "Plank fence", "Woven fence", "Stake fence" }, SlotRing(1500.0f, 12, 0.0f, true) },
        { "stakes", "outside the fence", { "Stake" }, SlotRing(1800.0f, 12, 15.0f, false) },
        { "walls", "the outer ring", { "Imperial wall", "Stockade wall", "Stockade corner", "Timber wall" }, SlotRing(2600.0f, 12, 0.0f, true) },
        { "gate", "the front of the outer ring", { "Plank fence gate", "Imperial wall gate" }, { { 0, -2600, 270 } } },
        { "towers", "the corners of the outer ring", { "Stockade tower", "Imperial gate tower" }, SlotRing(2700.0f, 4, 45.0f, false) },
        { "keep", "at the back of the base", { "Imperial keep tower" }, { { 0, 1900, 180 } } },
        // 0.37.2: appended last (spot groups are saved by their index)
        { "long bench", "in front of the fire", { "Noble bench" }, { { 0, -420, 0 } } },  // 0.37.2: 238 wide, so on its own spot (a bench of any other tier fits the seats)
        // 0.37.3 (appended)
        { "fire pit", "around the campfire", { "Stone fire pit" }, { { 0, -60, 0 } } },  // snapped to the campfire itself (Slots.inl SlotBuild), fixed
        { "chopping block", "outer ring (W 258°)", { "Wood chopping block" }, { { -783, -166, 78 } } },  // 0.55.5: auto-placed on the outer ring
        // 0.38.0 (appended): the Alchemy totem beside the alchemy lab, and the garden planters in a row down the right of the camp (a small
        // and a large planter share the row: three spots, either kind in each; the large one lies along the row)
        { "alchemy totem", "retired (replaced by Runic Ward Totem)", { "Alchemy totem" }, { { -1450, 900, 0 } } },
        { "planters", "down the right of the camp", { "Garden planter", "Large garden planter" }, { { 860, -280, 90 }, { 860, 40, 90 }, { 860, 360, 90 } } },
        // 0.40.0 (appended): the Route Planning Table by the hitching post, where the horse waits
        { "route table", "by the hitching post", { "Route planning table" }, { { -900, -560, 90 } } },
        // 0.41.0 (appended): the camp well, out on the left of the camp past the drying rack
        { "well", "south-west approach (SSW 208°)", { "Camp well" }, { { -357, -671, 28 } } },
        // 0.50.0 (appended): the Wintersun camp shrines out on the right behind the planters, each facing the fire, and the prayer mat
        // laid in front of the first shrine, its length toward it (src/Shrines.cpp: praying while you stand on it multiplies the favor)
        { "shrines", "out on the right, behind the planters", { "Shrine of Akatosh", "Shrine of Arkay", "Shrine of Dibella", "Shrine of Julianos", "Shrine of Kynareth", "Shrine of Mara", "Shrine of Stendarr", "Shrine of Talos", "Shrine of Zenithar", "Shrine of Azura", "Shrine of Molag Bal", "Shrine of Malacath", "Shrine of Sanguine", "Shrine of Peryite", "Shrine of Hircine", "Shrine of Jyggalag", "Shrine of Namira", "Shrine of Sheogorath", "Shrine of Vaermina", "Shrine of Hermaeus Mora", "Shrine of Shor", "Shrine of Sithis", "Shrine of Trinimac", "Shrine of Magnus", "Shrine of Mannimarco", "Shrine of Phynaster", "Shrine of Xarxes", "Shrine of Syrabane", "Shrine of Satakal", "Shrine of the HoonDing", "Shrine of Tall Papa", "Shrine of Morwha", "Shrine of Leki", "Shrine of Sai", "Shrine of the Old Ways", "Shrine of Baan Dar", "Shrine of Rajhin", "Shrine of Riddle'Thar", "Shrine of Ebonarm", "Shrine of Jephre", "Shrine of the Magna-Ge" },
            { { 820, 720 }, { 1060, 560 }, { 580, 940 } } },
        { "prayer mat", "in front of the first shrine", { "Prayer mat" }, { { 700, 615 } } },
        // 0.51.0 (appended): the camp Missive Board beside the trophy board, its face to the fire (src/Missives.cpp)
        { "missive board", "outer ring (SE 134°)", { "Missive board" }, { { 575, -556, 314 } } },
        // 0.53.4 (appended): the camp wayshrine, on the outer ring (src/RingSlotMath.h); this spot only where there is no foundation
        { "wayshrine", "outer ring (SW 234°)", { "Camp wayshrine" }, { { -647, -470, 54 } } },
        // 0.55.6 (appended): the Spinning Wheel (Cloaks of Skyrim support, no master), back right beside the crafting stations
        { "spinning wheel", "at the back, right", { "Spinning wheel" }, { { 480, 380 } } },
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
// the label of the shelter built at this home ("" none)
std::string SlotShelterLabel(std::uint32_t a_owner)
{
    for (const auto& [id, f] : g_free) {
        if (f.placed && f.spot.owner == a_owner && IsCat(f.piece) && Catalog::kPieces[f.piece].label && SlotGroupOf(f.piece) && std::string_view(SlotGroupOf(f.piece)->name) == "shelter" && Ref(id)) {
            return Catalog::kPieces[f.piece].label;
        }
    }
    return {};
}
bool RingSpotNow(const SlotGroup& a_g, SlotSpot& a_out);  // 0.53.3 Foundation.inl: a ground piece's spot on the camp's outer ring
bool EdgePush(const SlotGroup& a_g, float& a_x, float& a_y);  // 0.53.5 Foundation.inl: out of the totem's and the board's edge places
// the spot a group's k-th place has for this label (and this shelter): the group's own, or a 0.36.3 special
SlotSpot SlotSpotFor(const SlotGroup& a_g, std::size_t a_k, std::string_view a_label, std::string_view a_shelter)
{
    SlotSpot out = a_g.spots[a_k];
    bool     found = false;
    for (const auto& sp : SlotSpecials()) {
        if (sp.spot == a_k && std::string_view(sp.group) == a_g.name && (!sp.label || a_label == sp.label) && (!sp.shelter || a_shelter == sp.shelter)) {
            out = sp.at;
            found = true;
            break;
        }
    }
    if (SlotSpot rs; !found && a_k == 0 && RingSpotNow(a_g, rs)) {
        return rs;  // 0.53.3: on the outer ring round the camp's foundation (0.53.5: the Missive Board on the west edge)
    }
    EdgePush(a_g, out.x, out.y);  // 0.53.5: the totem's and the board's places are kept clear; the other piece moves
    return out;
}
// every place a built piece of this group's k-th spot may stand: the group's, its specials', and where it stood before 0.36.3
std::vector<std::pair<float, float>> SlotPlaces(const SlotGroup& a_g, std::size_t a_k)
{
    std::vector<std::pair<float, float>> v{ { a_g.spots[a_k].x, a_g.spots[a_k].y } };
    if (SlotSpot rs; a_k == 0 && RingSpotNow(a_g, rs)) {
        v.emplace_back(rs.x, rs.y);  // 0.53.3
    }
    for (const auto& sp : SlotSpecials()) {
        if (sp.spot == a_k && std::string_view(sp.group) == a_g.name) {
            v.emplace_back(sp.at.x, sp.at.y);
        }
    }
    for (const auto& lg : SlotLegacies()) {
        if (lg.spot == a_k && std::string_view(lg.group) == a_g.name) {
            v.emplace_back(lg.x, lg.y);
        }
    }
    return v;
}
RE::TESBoundObject* SlotMat(std::uint32_t a_id)
{
    auto* dh = RE::TESDataHandler::GetSingleton();
    return dh ? AsBound(::HW::Integrations::LookupForm(dh, a_id, "Skyrim.esm")) : nullptr;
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
float         FoundFloorFor(RE::TESObjectREFR* a_ref, float a_x, float a_y, float a_groundZ);  // 0.37.0 Foundation.inl
std::uint16_t GroupIndex(const SlotGroup* a_g);
void          FoundTick(bool a_campUp, clock::time_point a_now);
void          PieceTakenDown(RE::FormID a_ref, std::uint16_t a_piece, std::uint32_t a_owner, std::uint16_t a_group, std::uint16_t a_spot);  // 0.38.0 Garden.inl
// the built pieces standing in a group's spots at this home (0: empty). 0.37.0: a piece that knows its spot (g_slotOf: built
// into it, or moved from it with the move key) holds it wherever it stands; others are found by where they stand.
std::vector<RE::FormID> SlotOccupants(const SlotGroup& a_g, std::uint32_t a_owner)
{
    std::vector<RE::FormID> occ(a_g.spots.size(), 0);
    std::vector<RE::FormID> strays;
    const auto              gi = GroupIndex(&a_g);
    std::unordered_set<RE::FormID> known;
    for (const auto& [id, gk] : g_slotOf) {
        const auto it = g_free.find(id);
        if (gk.first == gi && gk.second < occ.size() && !occ[gk.second] && it != g_free.end() && it->second.placed && it->second.spot.owner == a_owner &&
            SlotGroupOf(it->second.piece) == &a_g && Ref(id)) {
            occ[gk.second] = id;
            known.insert(id);
        }
    }
    for (const auto& [id, f] : g_free) {
        if (!f.placed || f.spot.owner != a_owner || SlotGroupOf(f.piece) != &a_g || !Ref(id) || known.contains(id) || g_slotOf.contains(id)) {
            continue;  // only this group's pieces hold its spots (a rug under a chair, a bedroll under the lean-to)
        }
        bool held = false;
        for (std::size_t k = 0; k < a_g.spots.size(); ++k) {
            const auto closeTo = [&](const std::pair<float, float>& a_p) { return std::hypot(f.spot.x - a_p.first, f.spot.y - a_p.second) < 60.0f; };
            if (!occ[k] && std::ranges::any_of(SlotPlaces(a_g, k), closeTo)) {
                occ[k] = id;
                held = true;
                break;
            }
        }
        if (!held) {
            strays.push_back(id);
        }
    }
    // 0.47.0 (GGMA-196 #14): a piece of this group moved far from every place of it (more than 60 units) still holds a spot, the
    // first free one, so its "Take down" recipe shows and finds it
    for (const auto id : strays) {
        for (std::size_t k = 0; k < occ.size(); ++k) {
            if (!occ[k]) {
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
    const auto ws = PlaceOf(a_p);  // 0.42.0: the cell indoors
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
// put every piece built at this home where the layout puts it now (main thread; the number moved): a shelter swap moves the bed
// under it, and a save from before 0.36.3 has its lean-to, bed and floors in the old spots. Only a piece standing exactly in
// one of its group's places is moved; one you moved by hand stays where you put it.
std::size_t SlotRelayout(std::uint32_t a_owner, const Frame& a_fr)
{
    const auto  shelter = SlotShelterLabel(a_owner);
    std::size_t n = 0;
    for (auto& [id, f] : g_free) {
        const auto* g = IsCat(f.piece) ? SlotGroupOf(f.piece) : nullptr;
        auto*       r = g && f.placed && f.spot.owner == a_owner && !(g_holding && id == g_held.ref) ? Ref(id) : nullptr;
        if (!r || std::string_view(g->name) == "fire pit" || std::string_view(g->name) == "cooking") {
            continue;  // 0.45.0: the fire pit has no layout spot of its own: it is centred on the campfire (below)
        }
        std::size_t k = g->spots.size();
        for (std::size_t i = 0; i < g->spots.size() && k == g->spots.size(); ++i) {
            for (const auto& [px, py] : SlotPlaces(*g, i)) {
                if (std::hypot(f.spot.x - px, f.spot.y - py) < 3.0f) {
                    k = i;
                    break;
                }
            }
        }
        if (k == g->spots.size() || g_layout.Find(a_owner, GroupIndex(g), static_cast<std::uint16_t>(k))) {
            continue;  // 0.37.0: or you put this spot's piece somewhere of your own (the layout keeps it there)
        }
        const auto  s = SlotSpotFor(*g, k, LabelOf(f.piece, f.form), shelter);
        const float yaw = a_fr.heading + SlotYaw(s);
        auto        ang = r->GetAngle();
        const bool tilted = std::abs(ang.x) > 0.005f || std::abs(ang.y) > 0.005f;
        if (std::hypot(f.spot.x - s.x, f.spot.y - s.y) < 1.0f && std::abs(std::remainder(ang.z - yaw, 2.0f * kPi)) < 0.02f && !tilted) {
            continue;
        }
        float wx = 0.0f, wy = 0.0f;
        ToWorld(a_fr.heading, s.x, s.y, wx, wy);
        const RE::NiPoint3 at{ a_fr.center.x + wx, a_fr.center.y + wy, a_fr.center.z };
        const float        floor = FoundFloorFor(r, at.x, at.y, at.z);  // 0.37.0: the foundation's top, else the ground
        r->SetPosition(RE::NiPoint3{ at.x, at.y, floor + BottomOffset(r) });
        ang.x = 0.0f;
        ang.y = 0.0f;
        ang.z = yaw;
        r->SetAngle(ang);
        Sync3D(r);
        f.spot = SpotOf(r, a_owner, true);
        f.spot.x = s.x, f.spot.y = s.y;
        MoveExtras(f, r);
        Changed(r);
        ++n;
        logger::info("Camp crafting: {} ({:08X}) set in its {} spot ({:.0f}, {:.0f}, yaw {:.0f})", LabelOf(f.piece, f.form), id, g->name, s.x, s.y, yaw * 180.0f / kPi);
    }
    n += CentrePitsOnFire(a_owner, "layout pass");
    return n;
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
RE::FormID g_lastBuilt{ 0 };  // 0.37.1: the piece the last SlotBuild stood up (the craft-then-place flow holds it)
RE::FormID SlotLastBuilt() { return g_lastBuilt; }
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
    SlotRelayout(h.owner, fr);  // a piece an older save left in a retired spot is found by its group again
    const auto occ = SlotOccupants(*g, h.owner);
    std::size_t k = occ.size();
    // 0.47.0 (GGMA-196 #13): the camp has one store. Building another storage style swaps the standing one (its contents go into the
    // site's storage and straight on into the new chest); building the same style again is refused.
    const bool oneStore = std::string_view(g->name) == "storage";
    if (oneStore) {
        for (std::size_t i = 0; i < occ.size() && k == occ.size(); ++i) {
            if (occ[i]) {
                const auto it = g_free.find(occ[i]);
                if (it != g_free.end() && it->second.piece == a_piece) {
                    return giveBack(std::format("your camp's store is already a {} (one store per camp; build another style to swap it)", label));
                }
                k = i;
            }
        }
    }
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
        PieceTakenDown(old, oldPiece, h.owner, GroupIndex(g), static_cast<std::uint16_t>(k));  // 0.38.0: a planter's plants, the Alchemy totem
        ToStash(old, nullptr, false);  // its contents into your pack
        if (IsCat(oldPiece) && TakeFromStash(oldPiece)) {
            const auto back = SlotRefund(oldPiece);
            swapped += back.empty() ? "" : std::format(" (back in your pack: {})", back);
        }
        if (oneStore) {
            swapped += "; everything it held moves into the new one";
        }
    }
    if (occ[k]) {
        g_slotOf.erase(occ[k]);
    }
    // 0.37.0: where you last put this spot's piece (the move key), else the layout's own spot
    const auto  gi = GroupIndex(g);
    const auto* mine = g_layout.Find(h.owner, gi, static_cast<std::uint16_t>(k));
    const auto  s = SlotSpotFor(*g, k, label, SlotShelterLabel(h.owner));
    const float lx = mine ? mine->x : s.x, ly = mine ? mine->y : s.y;
    const float yaw = mine ? mine->yaw : SlotYaw(s);
    float       wx = 0.0f, wy = 0.0f;
    ToWorld(fr.heading, lx, ly, wx, wy);
    const RE::NiPoint3 at{ fr.center.x + wx, fr.center.y + wy, fr.center.z };
    auto*              r = Spawn(a_piece, 0, at, fr.heading + yaw);
    if (!r) {
        return giveBack("the game could not place it");
    }
    const float floor = FoundFloorFor(r, at.x, at.y, at.z);  // the foundation's top, else the ground (not another camp piece: a lean-to's logs)
    r->SetPosition(RE::NiPoint3{ at.x, at.y, floor + BottomOffset(r) + (mine ? mine->z : 0.0f) });
    Sync3D(r);
    auto& f = g_free[r->GetFormID()];
    f.placed = 1;
    f.spot = SpotOf(r, h.owner, !mine || mine->z < 1.0f);
    f.spot.x = lx, f.spot.y = ly;  // exactly the spot, so the group finds it again
    g_slotOf[r->GetFormID()] = { gi, static_cast<std::uint16_t>(k) };
    if (label == "Stone fire pit" || label == "Cooking pot") {  // 0.37.3 (0.47.0: and the cooking spit): laid round the campfire itself (the fire, its light and its cooking untouched)
        // 0.45.0 (bug 5): wherever the fire stands (no 400-unit limit), and the pit's spot is the fire's
        CentrePitsOnFire(h.owner, "crafted");
        logger::info("Camp crafting: the stone fire pit is at ({:.0f},{:.0f},{:.0f}), scale {:.2f}", r->GetPosition().x, r->GetPosition().y, r->GetPosition().z, r->GetScale());
    }
    g_lastBuilt = (WardRadius(a_piece) > 0.0f || label == "Stone fire pit" || label == "Cooking pot" || label == "Drying rack" || label == "Wood chopping block" || label == "Smelter") ? 0 : r->GetFormID();  // auto-placed pieces stay in their camp slot
    MoveExtras(f, r);
    Changed(r);
    if (std::string_view(g->name) == "shelter") {
        SlotRelayout(h.owner, fr);  // the bed under it goes where this shelter wants it
    }
    if (a_crafted) {
        Sounds::Play(Sounds::Cue::Craft);
    }
    if (a_crafted || !swapped.empty()) {
        Notify(swapped.empty() ? std::format("{} built {}.", label, g->where) : std::format("{} built {}; it replaces the {}.", label, g->where, swapped));
    }
    logger::info("Camp crafting: {} built in {} spot {} of {} ({:08X}){}", label, g->name, k + 1, g->spots.size(), r->GetFormID(),
        swapped.empty() ? "" : std::format(", replacing the {}", swapped));
    return true;
}

// 0.55.2 (Renzo: "move the missive board, also it shouldnt auto craft anymore"): the camp Missive Board is crafted at the
// Builder Workbench again (Quest folder, when Missives is active) and no longer auto-places when pitching or resetting a camp.
std::size_t EnsureCampBoard(std::uint32_t)
{
    return 0;
}

// 0.55.2 (Renzo: "totem should auto place not manual"): auto-place the Runic Ward Totem (NW 332°) and Wayfarer Totem (NE 28°)
// flanking the Hunter's Totem whenever a camp is pitched, loaded, or reset. Skips if already standing or stashed for this camp.
std::size_t EnsureCampTotems(std::uint32_t a_owner)
{
    std::size_t placed = 0;
    for (const std::string_view want : { std::string_view("Ward totem"), std::string_view("Wayfarer totem") }) {
        std::uint16_t piece = kFormPiece;
        for (std::uint16_t i = 0; i < Catalog::kPieces.size(); ++i) {
            if (std::string_view(Catalog::kPieces[i].label) == want) {
                piece = i;
                break;
            }
        }
        if (piece == kFormPiece) {
            continue;
        }
        bool exists = false;
        for (const auto& [id, f] : g_free) {
            if (f.piece == piece && f.placed && f.spot.owner == a_owner && Ref(id)) {
                exists = true;
                break;
            }
        }
        if (exists) {
            continue;
        }
        if (std::ranges::any_of(g_stash, [&](const Stashed& s) { return s.piece == piece && s.hasSpot && s.spot.owner == a_owner; })) {
            continue;  // it comes back with the camp's other pieces
        }
        const bool ok = SlotBuild(piece, false);
        logger::info("ThreeTotems: {} {} at camp", want, ok ? "auto-placed" : "could not be auto-placed");
        if (ok) {
            ++placed;
        }
    }
    if (placed > 0) {
        ThreeTotems::RequestVisualSync();
    }
    return placed;
}

// 0.36.3 take a piece down: the "Take down: <group>" recipe at the bench removes what stands in that group's last filled spot (the
// shelter, the bed, one of the floors...) and gives its materials back, as a swap does. Craft it again to build one anew.
// take down what stands in one spot (its contents and materials into your pack); the layout keeps where it stood
bool SlotRemoveAt(const SlotGroup& a_g, std::size_t a_k, RE::FormID a_id, std::string& a_back)
{
    const auto it = g_free.find(a_id);
    const auto piece = it != g_free.end() ? it->second.piece : kFormPiece;
    const auto label = LabelOf(piece, it != g_free.end() ? it->second.form : 0);
    if (!Ref(a_id)) {
        return false;
    }
    PieceTakenDown(a_id, piece, it != g_free.end() ? it->second.spot.owner : 0, GroupIndex(&a_g), static_cast<std::uint16_t>(a_k));  // 0.38.0
    ToStash(a_id, nullptr, false);  // its contents into your pack (0.37.3: a storage chest's into the site's storage)
    g_slotOf.erase(a_id);
    if (IsCat(piece) && TakeFromStash(piece)) {
        a_back = SlotRefund(piece);
    }
    // 0.53.17: the Cat's Eye totem is retired (the completed Hunter's Totem grants its night sight); taking down an old one, or the
    // retired sweep, no longer withdraws the power a save already had
    logger::info("Camp crafting: {} taken down from {} spot {} of {}; refunded {}", label, a_g.name, a_k + 1, a_g.spots.size(), a_back.empty() ? "nothing" : a_back);
    return true;
}
// 0.47.0 (GGMA-196 #15): Delete or Backspace while you hold a piece you built deletes it: it goes back where you picked it up
// and is taken down as its "Take down" recipe does, its materials back to you, and what it holds goes into your pack.
// A piece of the camp itself (the fire, the bench, the hides) or a piece never set down is only put back.
void AssignSlot(RE::FormID a_id, const Free& a_f);  // Foundation.inl
bool DeleteHeldPiece()
{
    if (!g_holding) {
        return false;
    }
    const auto id = g_held.ref;
    const auto it = g_free.find(id);
    if (it == g_free.end() || g_reg.contains(id) || !IsCat(it->second.piece) || !it->second.placed || !it->second.spot.owner) {
        SetDown(true);
        Notify("Only a piece you built at your camp can be deleted; this one is put back.");
        logger::info("Move mode: delete refused for {:08X} (not a placed built piece); put back", id);
        return false;
    }
    const auto  piece = it->second.piece;
    const auto  label = std::string(LabelOf(piece, it->second.form));
    const auto* g = SlotGroupOf(piece);
    SetDown(true);  // back where it stood (its layout spot is unchanged)
    if (!g) {
        Notify(std::format("The {} has no camp spot and cannot be deleted; it is put back.", label));
        return false;
    }
    const auto cur = g_free.find(id);
    if (cur == g_free.end()) {
        return false;
    }
    AssignSlot(id, cur->second);
    std::size_t k = 0;
    if (const auto so = g_slotOf.find(id); so != g_slotOf.end()) {
        k = so->second.second;
    }
    std::int32_t contents = 0;
    if (auto* r = Ref(id); r && r->GetBaseObject() && r->GetBaseObject()->Is(RE::FormType::Container)) {
        if (IsMissiveBoardPiece(cur->second.piece)) {  // 0.53.3: the board's notes go with it
            logger::info("Missives: the camp Missive Board {:08X} was deleted; its {} note(s) went with it", id, DiscardContents(r));
        } else {
            contents = EmptyInto(r, RE::PlayerCharacter::GetSingleton());  // what it holds: into your pack (not the site's storage)
        }
    }
    std::string back;
    if (!SlotRemoveAt(*g, k, id, back)) {
        Notify(std::format("The {} could not be deleted; it is put back.", label));
        return false;
    }
    g_kitGlobsAt = {};
    Sounds::Play(Sounds::Cue::Store);
    Notify(std::format("{} deleted.{}{}", label, back.empty() ? "" : std::format(" Back in your pack: {}.", back),
        contents > 0 ? std::format(" What it held ({} item{}) is in your pack.", contents, contents == 1 ? "" : "s") : ""));
    logger::info("Move mode: {} ({:08X}) deleted with the delete key; refunded {}; {} item(s) it held into the pack", label, id, back.empty() ? "nothing" : back, contents);
    return true;
}
// 0.47.0 (GGMA-196 #13): a save from before 0.47.0 may have several storage pieces at the camp. The first standing one stays the
// store; the others are taken down (their materials back to you, their contents into the site's storage, which empties into
// the store that stays). Run after each pitch.
std::size_t StorageMergeExtras(std::uint32_t a_owner)
{
    const SlotGroup* g = nullptr;
    for (const auto& gr : SlotGroups()) {
        if (std::string_view(gr.name) == "storage") {
            g = &gr;
        }
    }
    if (!g) {
        return 0;
    }
    const auto  occ = SlotOccupants(*g, a_owner);
    std::size_t n = 0, keep = occ.size();
    std::string backs;
    for (std::size_t k = 0; k < occ.size(); ++k) {
        if (!occ[k] || (g_holding && occ[k] == g_held.ref)) {
            continue;
        }
        if (keep == occ.size()) {
            keep = k;
            continue;
        }
        std::string back;
        if (SlotRemoveAt(*g, k, occ[k], back)) {
            ++n;
            backs += back.empty() ? "" : (backs.empty() ? "" : ", ") + back;
        }
    }
    if (n > 0) {
        Notify(std::format("Your camp keeps one store now: {} extra storage piece{} taken down, everything {} held is in the one that stays.{}", n, n == 1 ? "" : "s",
            n == 1 ? "it" : "they", backs.empty() ? "" : std::format(" Back in your pack: {}.", backs)));
        logger::info("Storage: {} extra storage piece(s) at site {:08X} taken down (one store per camp); kept spot {}", n, a_owner, keep + 1);
    }
    return n;
}
bool SlotRemove(std::string_view a_group)
{
    auto*       p = RE::PlayerCharacter::GetSingleton();
    const SlotGroup* g = nullptr;
    for (const auto& gr : SlotGroups()) {
        if (a_group == gr.name) {
            g = &gr;
        }
    }
    Sites::CraftHome h;
    Frame       fr;
    if (!p || !g) {
        return false;
    }
    if (!SlotHome(p, h, fr)) {
        Notify("Pieces are taken down at your camp or base.");
        return false;
    }
    const auto  occ = SlotOccupants(*g, h.owner);
    std::size_t k = occ.size();
    for (std::size_t i = 0; i < occ.size(); ++i) {
        if (occ[i]) {
            k = i;  // the last one filled
        }
    }
    if (k == occ.size()) {
        Notify(std::format("Nothing of yours stands {}.", g->where));
        return false;
    }
    const auto  it = g_free.find(occ[k]);
    const auto  label = LabelOf(it != g_free.end() ? it->second.piece : kFormPiece, it != g_free.end() ? it->second.form : 0);
    std::string back;
    if (!SlotRemoveAt(*g, k, occ[k], back)) {
        return false;
    }
    Notify(std::format("{} taken down.{}", label, back.empty() ? "" : std::format(" Back in your pack: {}.", back)));
    if (std::string_view(g->name) == "shelter") {
        SlotRelayout(h.owner, fr);  // the bed under it goes back to the group's own spot
    }
    g_kitGlobsAt = {};
    return true;
}

// ---- upkeep: redeploy after a pitch, pieces an old save left in the stash, the retired workbench storage ----
bool              g_slotCampUp{ false };
clock::time_point g_slotRedeployAt{}, g_slotStashAt{}, g_slotRelayoutAt{};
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
    g_slotRedeployAt = g_slotStashAt = g_slotRelayoutAt = {};
    g_slotStorageChecked = false;
}
// ---- 0.36.3 the ward bubble's look: the colour you chose (MCM), a fade-in, a slow scroll and a night glow, as the lair dome had ----
struct WardColour
{
    const char* label;
    float       r, g, b;
};
constexpr WardColour kWardColours[] = { { "Azure", 0.35f, 0.65f, 1.00f }, { "Sun gold", 1.00f, 0.78f, 0.35f }, { "Emerald", 0.30f, 1.00f, 0.55f },
    { "Crimson", 1.00f, 0.28f, 0.25f }, { "Violet", 0.70f, 0.40f, 1.00f }, { "Frost", 0.80f, 0.95f, 1.00f }, { "Ember", 1.00f, 0.50f, 0.15f },
    { "Dusk", 0.55f, 0.40f, 0.75f } };
// 0.49.0: the ward bubble's look is WardFx (one calm shell, the rune ring, ripples where it is struck); this only says which
// bubbles stand, in which colour, how far faded in, and whether you are inside one.
struct WardShown
{
    RE::NiAVObject*   obj{ nullptr };
    clock::time_point born{};
};
std::unordered_map<RE::FormID, WardShown> g_wardShown;
bool g_inBubble{ false };  // 0.47.0: the player is inside a ward bubble (CampWarmthTick)
void WardFxTick(clock::time_point a_now)
{
    std::erase_if(g_wardShown, [](const auto& a_kv) { return !g_free.contains(a_kv.first) || !Ref(a_kv.first); });
    const auto& col = kWardColours[WardColourNow()];  // 0.37.0: chosen at the bench (the INI's is the default)
    auto*       player = RE::PlayerCharacter::GetSingleton();
    bool        inside = false;
    for (const auto& [id, f] : g_free) {
        if (!f.placed || WardRadius(f.piece) <= 0.0f) {
            continue;
        }
        auto* r = Ref(id);
        auto* obj = r && !r->IsDisabled() ? r->Get3D() : nullptr;
        if (!obj) {
            continue;
        }
        if (player && player->GetWorldspace() == r->GetWorldspace() &&
            player->GetPosition().GetDistance(r->GetPosition()) < r->GetScale() * kDomeModelRadius * 0.97f) {
            inside = true;  // 0.36.5: inside the bubble's sphere (its centre is on the ground, so this is the dome above you)
        }
        auto& sh = g_wardShown[id];
        if (sh.obj != obj) {  // its 3D just loaded: it fades in once (2.2 s), then stands still
            sh.obj = obj;
            sh.born = a_now;
        }
        const float in = std::clamp(std::chrono::duration<float>(a_now - sh.born).count() / 2.2f, 0.0f, 1.0f);
        WardFx::Show(r, { col.r, col.g, col.b, DayNight::DomeGain() }, in * in * (3.0f - 2.0f * in));
    }
    // 0.36.5: inside a ward bubble no rain or snow falls (Lair.cpp hides the precipitation particles, as under a lair
    // dome; nothing in the weather or the save changes) and you stay warm, as in a lair (bInstantWarmth).
    Lair::SetBubbleShelter(inside);
    static bool s_wasInside = false;
    if (inside && !s_wasInside) {
        logger::info("Ward bubble: you are inside; rain and snow kept out{}", Settings::Get().domeBlocksWeather ? "" : " (off: bDomeBlocksWeather=0)");
    }
    s_wasInside = inside;
    g_inBubble = inside;
}
// 0.47.0 (GGMA-196 #18): warmth at camp. Inside a standing camp (its ward bubble, its foundation or its levelled ground, whichever
// reaches farthest) or within 8 m of its campfire, the Survival cold eases gradually (fCampWarmthPerSecond, through the same backend:
// Survival Mode Improved's RestoreColdLevel, else the vanilla cold global), and it never builds up there; it builds up again only
// outside. This replaces 0.36.5's instant warmth on entering the bubble. Campfire's own fire warmth (and Renzo's Campfire 2026 /
// Survival warmth merge) still works on top; nothing of theirs is changed.
bool CampWarmHere(RE::PlayerCharacter* a_p, std::string& a_why)
{
    if (g_inBubble) {
        a_why = "inside the ward bubble";
        return true;
    }
    const auto pp = a_p->GetPosition();
    if (RE::NiPoint3 fire; Bundles::CampfireAt(fire) && std::hypot(pp.x - fire.x, pp.y - fire.y) < 560.0f && std::abs(pp.z - fire.z) < 400.0f) {
        a_why = "by the campfire";
        return true;
    }
    const auto now = clock::now();
    for (std::int32_t kind = 0; kind <= 4; ++kind) {
        const auto owner = OwnerId('C', std::to_string(kind));
        const auto f = g_frames.find(owner);
        if (f == g_frames.end() || now - f->second.seen > 5s || !Bundles::CampStanding(kind)) {
            continue;
        }
        float r = Bundles::CampFlatRadius(kind);
        if (const auto fs = g_found.find(owner); fs != g_found.end() && fs->second.up) {
            r = std::max(r, FM::Radius(fs->second.tier) + 100.0f);
        }
        if (std::hypot(pp.x - f->second.center.x, pp.y - f->second.center.y) < r && std::abs(pp.z - f->second.center.z) < 600.0f) {
            a_why = "in camp";
            return true;
        }
    }
    return false;
}
void CampWarmthTick(RE::PlayerCharacter* a_p, clock::time_point a_now)
{
    static clock::time_point s_last{};
    static bool              s_was = false;
    const auto&              st = Settings::Get();
    if (!a_p || !st.campWarmth || st.prepareUninstall) {
        s_was = false;
        return;
    }
    const auto period = std::chrono::milliseconds(static_cast<std::int64_t>(std::max(1.0f, st.warmthTopUpSeconds) * 1000.0f));
    if (s_last != clock::time_point{} && a_now - s_last < period) {
        return;
    }
    const float secs = s_last == clock::time_point{} ? 1.0f : std::min(std::chrono::duration<float>(a_now - s_last).count(), 10.0f);
    s_last = a_now;
    std::string why;
    const bool  warm = CampWarmHere(a_p, why);
    if (warm != s_was) {
        logger::info("Camp warmth: {} ({}{})", warm ? "warming" : "left the camp: the cold comes back", warm ? why : "outside", warm ? std::format(", {:.0f} a second", st.campWarmthPerSecond) : "");
        if (warm) {
            Notify("Your camp's warmth eases the cold.");
        }
    }
    s_was = warm;
    if (warm) {
        Warmth::RestoreAmount(st.campWarmthPerSecond * secs * Sites::SeasonWarmthMul(), false);
    }
}
// 0.48.0 (GGMA-197 #14): "Structures and Floors" is "Rugs" now. The plank floors, the three platforms and the crafted hide lean-to have
// no recipe; one already built (standing, or packed up in the stash) is taken down once and its materials come back. Their spot groups
// stay (saved by index) and nothing else depends on them: the rugs keep the floors group, the tents the shelter group, and the basic
// camp's own lean-to is a camp piece, not a crafted one.
bool IsRetiredPiece(std::uint16_t a_piece)
{
    static constexpr std::string_view kRetired[] = { "Plank floor", "Plank floor, worn", "Wooden platform", "Wooden platform, open", "Stone platform", "Hide lean-to",
                                                          "Trophy board",
                                                          "Cat's Eye totem", "Alchemy totem" };  // 0.53.17: the completed Hunter's Totem grants its night sight  // 0.53.0: the pelt offerings are gone (the Hunter's Totem holds the Ledger)
    return IsCat(a_piece) && std::ranges::find(kRetired, std::string_view(Catalog::kPieces[a_piece].label)) != std::end(kRetired);
}
clock::time_point g_retiredAt{};
void StairAnchorTick(clock::time_point a_now);  // 0.48.0 Foundation.inl
std::size_t       RetiredSweep(clock::time_point a_now)
{
    if (a_now < g_retiredAt || g_holding) {
        return 0;
    }
    g_retiredAt = a_now + 5s;
    std::vector<std::string> lines;
    for (auto it = g_stash.begin(); it != g_stash.end();) {
        if (IsRetiredPiece(it->piece)) {
            const auto label = std::string(LabelOf(it->piece, it->form));
            const auto back = SlotRefund(it->piece);
            logger::info("Retired piece: a packed-up {} is gone from the stash; refunded {}", label, back.empty() ? "nothing" : back);
            lines.push_back(back.empty() ? label : std::format("{} ({})", label, back));
            it = g_stash.erase(it);
        } else {
            ++it;
        }
    }
    std::vector<RE::FormID> ids;
    for (const auto& [id, f] : g_free) {
        if (f.placed && IsRetiredPiece(f.piece) && Ref(id)) {
            ids.push_back(id);
        }
    }
    for (const auto id : ids) {
        const auto it = g_free.find(id);
        if (it == g_free.end()) {
            continue;
        }
        const auto  piece = it->second.piece;
        const auto  label = std::string(LabelOf(piece, it->second.form));
        std::string back;
        if (const auto* g = SlotGroupOf(piece)) {
            AssignSlot(id, it->second);
            const auto so = g_slotOf.find(id);
            SlotRemoveAt(*g, so != g_slotOf.end() ? so->second.second : 0, id, back);
        } else {
            ToStash(id, nullptr, true);
            if (TakeFromStash(piece)) {
                back = SlotRefund(piece);
            }
        }
        logger::info("Retired piece: {} ({:08X}) taken down; refunded {}", label, id, back.empty() ? "nothing" : back);
        lines.push_back(back.empty() ? label : std::format("{} ({})", label, back));
    }
    if (!lines.empty()) {
        std::string all;
        for (std::size_t i = 0; i < lines.size() && i < 6; ++i) {
            all += (i ? "; " : "") + lines[i];
        }
        if (lines.size() > 6) {
            all += std::format("; and {} more", lines.size() - 6);
        }
        Notify(std::format("Plank floors, platforms and the crafted lean-to are no longer built (the category is Rugs now). Taken down, materials back in your pack: {}.", all));
    }
    return lines.size();
}
void SlotsTick(RE::PlayerCharacter* a_p)
{
    auto*      ui = RE::UI::GetSingleton();
    const auto now = clock::now();
    if (ui && !ui->GameIsPaused()) {
        WardFxTick(now);  // 0.36.5: also while the crafting menu is open (the world, and the rain, still show behind it)
        CampWarmthTick(a_p, now);  // 0.47.0 (GGMA-196 #18)
    }
    if (!ui || ui->GameIsPaused() || ui->IsMenuOpen(RE::CraftingMenu::MENU_NAME)) {
        return;
    }
    // 0.35.0's workbench storage is retired: anything left in it comes back to you once
    if (!g_slotStorageChecked) {
        g_slotStorageChecked = true;
        auto* dh = RE::TESDataHandler::GetSingleton();
        if (const auto id = dh ? ::HW::Integrations::LookupFormID(dh, 0x809, "Hearthward.esp") : 0) {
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
    const bool up = f != g_frames.end() && now - f->second.seen < 5s && Bundles::CampStanding(4);  // 0.37.2: a frame seen just before a pack-up is not a camp
    if (up && !g_slotCampUp) {
        // 0.45.0 (bug 1): one pitch sequence. The pieces come back once the foundation and the campfire are in (PitchReady), and the
        // layout pass runs straight after them (it was a separate pass 15 s later that moved pieces a second time).
        g_slotRedeployAt = now + 1s;
        g_slotRelayoutAt = {};
        g_pitchStart = now;
        g_pitchReadyAt = {};
    }
    g_slotCampUp = up;
    FoundTick(up, now);  // 0.37.0: a camp from before 0.37.0 gets its dirt pad; missing foundation pieces come back
    PitchCheckTick(now);  // 0.45.0: put-back pieces checked against their spots, set again up to 3 times
    RetiredSweep(now);    // 0.48.0 (GGMA-197 #14): plank floors, platforms and the crafted lean-to are refunded
    StairAnchorTick(now); // 0.48.0 (GGMA-197 #12, #13): the well and the hitching post at the stairs' foot
    if (g_pitAfterFireAt != clock::time_point{} && now >= g_pitAfterFireAt) {
        g_pitAfterFireAt = {};
        CentrePitsOnFire(camp, "after the campfire move");
    }
    if (g_slotRedeployAt != clock::time_point{} && now >= g_slotRedeployAt) {
        if (!up) {
            g_slotRedeployAt = {};
        } else if (!PitchReady(now)) {
            g_slotRedeployAt = now + 250ms;
        } else {
            g_slotRedeployAt = {};
            if (std::ranges::any_of(g_stash, [&](const Stashed& s) { return s.hasSpot && s.spot.owner == camp; })) {
                if (const auto n = PutBackRemembered(); n > 0) {
                    Notify(std::format("Your camp is pitched as you left it: {} piece{} back in place.", n, n == 1 ? "" : "s"));
                }
            }
            g_slotRelayoutAt = now;  // the layout pass, at once (it waits only until you stand at the camp)
        }
    }
    if (g_slotRelayoutAt != clock::time_point{} && now >= g_slotRelayoutAt) {
        Sites::CraftHome h;
        Frame       fr;
        if (up && SlotHome(a_p, h, fr)) {
            g_slotRelayoutAt = {};
            StorageMergeExtras(h.owner);  // 0.47.0 (GGMA-196 #13)
            EnsureCampBoard(h.owner);  // 0.55.2: no-op (Missive Board is manual craft only)
            EnsureCampTotems(h.owner);  // 0.55.2: auto-place Runic Ward & Wayfarer totems on the north arc
            if (const auto n = SlotRelayout(h.owner, fr); n > 0) {
                logger::info("Camp crafting: {} built piece(s) set in the layout's spots", n);
                Notify(std::format("Your camp is tidied: {} piece{} set in the layout's spots.", n, n == 1 ? "" : "s"));
            }
        } else if (up) {
            g_slotRelayoutAt = now + 5s;  // not standing at the camp yet
        } else {
            g_slotRelayoutAt = {};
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
