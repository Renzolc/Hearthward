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

// 0.21.0 permanent bases (docs/plans/lair-specialization.md §4, §12). Included inside Sites.cpp's anonymous namespace
// after the co-save helpers, so it sees State, g_s, the board helpers, the site instances and W/R.
//
// A rank III site (a lair or a camp style, not the neutral camp or the Hunter's Camp) can be founded as a permanent
// base at its board (Site care: Home). Founding takes over the standing host as it is: the lair or camp forgets its
// refs (containers keep their things), the ground edit stays, and the base owns them. The base then grows in stages
// crafted at the builder workbench: Hearth (a palisade, two tents, the chest), Hall (a hall tent, a workshop row, more
// beds), Wings (quarters and a library or a forge), and from 0.22.0 Walls (a wall ring, a gate between two towers) and
// the Keep (a keep tower, banners, staff quarters; Renown 800). Beds are crafted one by one; residents (a spouse, up to six
// children, up to three followers) live there through HW_Residents' aliases, whose packages sleep, eat and sandbox
// near the slot's anchor. The vanilla marriage and adoption quests are only read, never changed. While you own the
// base its cells use one of three player-house locations from the plugin. Abandoning a base sends its residents home,
// removes everything it placed and restores the ground.

namespace BD = HW::Sites::BaseData;

constexpr std::uint8_t kModePermanent = 1;
constexpr std::size_t  kResidentSlots = 10;  // per base: 0 spouse, 1-6 children, 7-9 followers
constexpr std::size_t  kBedSlots = 10;       // per base: 0 double bed, 1-6 child beds, 7-9 follower beds

struct LocTie
{
    RE::FormID       cell{ 0 };
    RE::BGSLocation* orig{ nullptr };
};
struct Base
{
    std::uint32_t                         inst{ 0 };
    std::int32_t                          slot{ -1 };
    std::int32_t                          type{ 0 };
    std::uint8_t                          theme{ 0 };
    std::uint8_t                          bedStyle{ 0 };            // 0.24.1: bed variant (0 as built)
    std::array<std::uint8_t, 5>           stageVar{};               // 0.24.1: each stage's decor variant (tables, shelves, storage, braziers...)
    std::uint8_t                          stage{ 0 };  // 0 Hearth, 1 Hall, 2 Wings, 3 Walls, 4 Keep (0.22.0)
    RE::FormID                            ws{ 0 };
    RE::NiPoint3                          center{};
    float                                 heading{ 0.0f };
    float                                 zOrigin{ 0.0f };
    float                                 hostRadius{ 0.0f };
    std::uint64_t                         stroke{ 0 };
    std::vector<RE::FormID>               host;    // the founding host's refs (lair or camp pieces)
    std::vector<RE::FormID>               flora;   // refs the host disabled
    std::vector<RE::FormID>               pieces;  // palisade and stage buildings
    RE::FormID                            chest{ 0 };
    std::array<RE::FormID, kBedSlots>     bed{};
    std::array<std::uint8_t, kBedSlots>   bedWanted{};  // crafted (placed again if the ref is lost)
    std::array<RE::FormID, kResidentSlots> resident{};
    std::int32_t                          fedDay{ -100 };
    std::uint8_t                          pieceMode{ 0 };  // 0.30.0: founded from your camp and built piece by piece (HWS1 v13 tail, BaseBuild.inl)
    // not saved
    clock::time_point                     navDirtyAt{};    // 0.30.0: pieces placed or moved here (the navmesh is generated again)
    bool                                  verify{ true };
    bool                                  building{ false };
    bool                                  nav{ false };
    bool                                  told{ false };
    std::vector<LocTie>                   ties;
    std::int32_t                          tieMissLogged{ 0 };
    std::array<clock::time_point, kResidentSlots> movedIn{};  // a dismissed follower stays a teammate for a moment
};
std::vector<Base>  g_bases;
clock::time_point  g_baseSlow{};
clock::time_point  g_spotAt{};
std::int32_t       g_spotBase{ -1 };  // base whose next stage was checked (cache for the recipe GLOBs)
bool               g_spotOk{ false };
std::string        g_spotWhy;
std::vector<std::function<void()>> g_baseJobs;  // placement spread over ticks (12 refs per tick)

bool BasesOn() { return Settings::Get().permanentBases && InstOn(); }
Base* BaseOfInst(std::uint32_t a_inst)
{
    for (auto& b : g_bases) {
        if (b.inst == a_inst) {
            return &b;
        }
    }
    return nullptr;
}
std::int32_t TypeOfSite(std::size_t a_i)
{
    for (std::int32_t t = 0; t < kTypes; ++t) {
        if (kTypeSite[t] == static_cast<std::int32_t>(a_i)) {
            return t;
        }
    }
    return -1;
}
Base* ActiveBase(std::size_t a_i)  // the base whose ledger is the site's active one
{
    const auto t = TypeOfSite(a_i);
    auto*      in = t >= 0 ? FindInst(g_active[t]) : nullptr;
    return in && in->mode == kModePermanent ? BaseOfInst(in->id) : nullptr;
}
constexpr std::size_t kLastStage = BD::kStages - 1;
std::size_t StageOf(const Base& b) { return std::min<std::size_t>(b.stage, kLastStage); }
std::int32_t BedStage(const Base& b) { return std::min<std::int32_t>(b.stage, 2); }  // beds: 2 child beds and a follower bed per stage up to the Wings
float RingOf(const Base& b) { return BD::kRingR[StageOf(b)]; }
RE::FormID PortalStoneOf(std::uint32_t a_inst);  // 0.22.0 (below)
RE::TESObjectREFR* AnchorOf(const Base& b) { return b.slot >= 0 ? Own<RE::TESObjectREFR>(BD::kAnchor + static_cast<RE::FormID>(b.slot)) : nullptr; }
RE::TESQuest*      ResidentsQuest() { return Own<RE::TESQuest>(BD::kQuest); }
RE::TESGlobal*     BaseGlob(std::int32_t a_g) { return a_g >= 0 && a_g < BD::kGlobs ? Own<RE::TESGlobal>(BD::kGlobId[a_g]) : nullptr; }

bool BaseFrameFor(const SiteDef& d, Frame& f)
{
    if (!InstOn()) {
        return false;
    }
    const auto i = static_cast<std::size_t>(&d - std::begin(kSites));
    if (i >= kN) {
        return false;
    }
    const auto* b = ActiveBase(i);
    auto*       anchor = b ? AnchorOf(*b) : nullptr;
    if (!b || !anchor) {
        return false;
    }
    f = Frame{ b->center, b->heading, b->zOrigin, RingOf(*b), b->ws, anchor };
    return true;
}
bool BaseHasInst(std::uint32_t a_id) { return BaseOfInst(a_id) != nullptr; }
bool PlayerInBase(const Base& b, RE::PlayerCharacter* a_player, float a_extra)
{
    auto* ws = a_player ? a_player->GetWorldspace() : nullptr;
    return ws && ws->GetFormID() == b.ws && Dist2D(a_player->GetPosition(), b.center) < RingOf(b) + a_extra;
}
Base* BaseHere(RE::PlayerCharacter* a_player, float a_extra = 0.0f)
{
    for (auto& b : g_bases) {
        if (PlayerInBase(b, a_player, a_extra)) {
            return &b;
        }
    }
    return nullptr;
}
std::size_t SiteOfBase(const Base& b) { return static_cast<std::size_t>(kTypeSite[b.type]); }
const char* BaseName(const Base& b)
{
    const auto* in = FindInst(b.inst);
    return in ? in->name.c_str() : "your base";
}

std::int32_t MoveAllTo(RE::TESObjectREFR* a_from, RE::TESObjectREFR* a_to)  // a container's items, with their extra data
{
    std::int32_t moved = 0;
    if (!a_from || !a_to) {
        return 0;
    }
    auto inv = a_from->GetInventory();
    for (auto& [obj, data] : inv) {
        auto& [count, entry] = data;
        std::int32_t left = count;
        if (left <= 0) {
            continue;
        }
        if (entry && entry->extraLists) {
            std::vector<RE::ExtraDataList*> lists(entry->extraLists->begin(), entry->extraLists->end());
            for (auto* xl : lists) {
                const auto n = xl ? std::min(xl->GetCount(), left) : 0;
                if (n <= 0) {
                    continue;
                }
                a_from->RemoveItem(obj, n, RE::ITEM_REMOVE_REASON::kStoreInContainer, xl, a_to);
                left -= n;
                moved += n;
            }
        }
        if (left > 0) {
            a_from->RemoveItem(obj, left, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, a_to);
            moved += left;
        }
    }
    return moved;
}

// ---- placement ----
RE::TESObjectREFR* PlaceBasePiece(const Base& b, const Piece& p)
{
    auto* base = Bound(p.base);
    auto* anchor = AnchorOf(b);
    if (!base || !anchor) {
        return nullptr;
    }
    auto ref = anchor->PlaceObjectAtMe(base, true);  // persistent: a permanent base stays when its cells unload (4.2)
    if (!ref) {
        return nullptr;
    }
    auto pos = Local(b.center, b.heading, p.x, p.y);
    float h = b.zOrigin;
    GroundAt(pos.x, pos.y, b.center.z, h);
    pos.z = h + p.z;
    ref->SetPosition(pos);
    ref->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, b.heading + p.yaw * std::numbers::pi_v<float> / 180.0f });
    if (p.scale != 1.0f) {
        ref->SetScale(p.scale);
    }
    return ref.get();
}
const Piece* BedSlotPiece(const Base& b, std::size_t a_k)
{
    const auto t = std::min<std::size_t>(b.theme, 2);
    if (a_k == 0) {
        return &BD::kDoubleBed[t][0];
    }
    if (a_k <= 6) {
        return a_k - 1 < BD::kChildBeds[t].size() ? &BD::kChildBeds[t][a_k - 1] : nullptr;
    }
    return a_k - 7 < BD::kFollowerBeds[t].size() ? &BD::kFollowerBeds[t][a_k - 7] : nullptr;
}
RE::TESNPC* ResidentBase(const Base& b, std::size_t a_k)
{
    auto* a = RE::TESForm::LookupByID<RE::Actor>(b.resident[a_k]);
    return a ? a->GetActorBase() : nullptr;
}
void OwnBed(Base& b, std::size_t a_k)  // child and follower beds belong to their resident (the double bed stays unowned)
{
    if (a_k == 0) {
        return;
    }
    auto* bed = Ref(b.bed[a_k]);
    if (!bed) {
        return;
    }
    RE::TESForm* want = ResidentBase(b, a_k);
    if (bed->GetOwner() != want) {
        bed->SetOwner(want);
    }
}
void QueueBaseJob(std::function<void()> a_fn) { g_baseJobs.push_back(std::move(a_fn)); }
void RunBaseJobs()
{
    for (int n = 0; n < 12 && !g_baseJobs.empty(); ++n) {
        auto fn = std::move(g_baseJobs.front());
        g_baseJobs.erase(g_baseJobs.begin());
        fn();
    }
}
// Places the compound of the base's stage and theme (the old palisade and buildings go first); beds and the chest
// are kept unless a_beds (a theme change moves the beds with their tents).
void BuildCompound(std::uint32_t a_inst, bool a_beds)
{
    auto* b = BaseOfInst(a_inst);
    if (!b) {
        return;
    }
    for (auto& id : b->pieces) {
        Unplace(id);
    }
    b->pieces.clear();
    if (a_beds) {
        for (auto& id : b->bed) {
            Unplace(id);
        }
    }
    b->building = true;
    const auto t = std::min<std::size_t>(b->theme, 2);
    const auto variant = BD::kForgeType[b->type] ? 1 : 0;
    std::vector<Piece> list;
    for (std::size_t s = 0; s <= StageOf(*b) && !b->pieceMode; ++s) {  // 0.30.0: a base built piece by piece has no prebuilt stage layout
        for (const auto& p : BD::kStagePieces[t][s][variant]) {
            list.push_back(ApplyV(p, b->stageVar[s]));  // 0.24.1: this stage's decor variant
        }
    }
    for (const auto& p : BD::kRings[t][StageOf(*b)]) {
        if (!b->pieceMode) {
            list.push_back(p);
        }
    }
    logger::info("Bases: building '{}' {} ({}): {} pieces", BaseName(*b), BD::kStageName[StageOf(*b)], BD::kThemeName[t], list.size());
    for (std::size_t k = 0; k < list.size(); k += 12) {
        const auto end = std::min(list.size(), k + 12);
        std::vector<Piece> chunk(list.begin() + static_cast<std::ptrdiff_t>(k), list.begin() + static_cast<std::ptrdiff_t>(end));
        QueueBaseJob([a_inst, chunk] {
            auto* bb = BaseOfInst(a_inst);
            if (!bb) {
                return;
            }
            for (const auto& p : chunk) {
                if (auto* r = PlaceBasePiece(*bb, p)) {
                    bb->pieces.push_back(r->GetFormID());
                }
            }
        });
    }
    QueueBaseJob([a_inst] {
        auto* bb = BaseOfInst(a_inst);
        if (!bb) {
            return;
        }
        if (!Ref(bb->chest)) {
            if (auto* c = PlaceBasePiece(*bb, BD::kChest)) {
                bb->chest = c->GetFormID();
            }
        }
        for (std::size_t k = 0; k < kBedSlots; ++k) {
            if (bb->bedWanted[k] && !Ref(bb->bed[k])) {
                if (const auto* p = BedSlotPiece(*bb, k)) {
                    if (auto* r = PlaceBasePiece(*bb, ApplyV(*p, bb->bedStyle))) {
                        bb->bed[k] = r->GetFormID();
                    }
                }
            }
            OwnBed(*bb, k);
        }
        bb->building = false;
        bb->nav = false;  // the navmesh is asked for again with the new pieces
        logger::info("Bases: '{}' built: {} pieces, chest {:08X}", BaseName(*bb), bb->pieces.size(), bb->chest);
    });
}
std::vector<RE::FormID> BaseRefs(const Base& b)
{
    std::vector<RE::FormID> out = b.host;
    out.insert(out.end(), b.pieces.begin(), b.pieces.end());
    for (const auto id : b.bed) {
        if (id) {
            out.push_back(id);
        }
    }
    if (b.chest) {
        out.push_back(b.chest);
    }
    const auto built = Arrange::FreeRefsWithin(b.center, b.pieceMode ? BD::kRingR[kLastStage] + 700.0f : RingOf(b) + 300.0f);  // 0.30.0: built pieces
    out.insert(out.end(), built.begin(), built.end());
    if (const auto stone = PortalStoneOf(b.inst)) {
        out.push_back(stone);
    }
    const auto i = SiteOfBase(b);
    if (ActiveBase(i) == &b) {
        out.insert(out.end(), g_s[i].refs.begin(), g_s[i].refs.end());
    }
    return out;
}

// ---- 4.3 placement rules ----
struct Spot
{
    bool        ok{ false };
    std::string why;
};
bool OurLocation(const RE::BGSLocation* a_loc)
{
    for (RE::FormID n = 0; n < static_cast<RE::FormID>(BD::kSlots); ++n) {
        if (a_loc && a_loc == Own<RE::BGSLocation>(BD::kLocation + n)) {
            return true;
        }
    }
    return false;
}
bool TownAt(RE::TESObjectCELL* a_cell)
{
    if (!a_cell) {
        return false;
    }
    if (a_cell->GetOwner()) {
        return true;  // owned land
    }
    auto* loc = a_cell->GetLocation();
    for (int depth = 0; loc && depth < 5; ++depth, loc = loc->parentLoc) {
        if (OurLocation(loc)) {
            continue;
        }
        for (const RE::FormID kw : { 0x13168u, 0x13166u, 0x13167u, 0x130DCu, 0xFC1A3u }) {  // City, Town, Settlement, Dwelling, PlayerHouse
            if (auto* k = RE::TESForm::LookupByID<RE::BGSKeyword>(kw); k && loc->HasKeyword(k)) {
                return true;
            }
        }
    }
    return false;
}
bool ForeignAlias(RE::TESObjectREFR* a_ref)
{
    auto* x = a_ref->extraList.GetByType<RE::ExtraAliasInstanceArray>();
    if (!x) {
        return false;
    }
    RE::BSReadLockGuard l(x->lock);
    for (const auto* a : x->aliases) {
        auto* file = a && a->quest ? a->quest->GetFile(0) : nullptr;
        if (!file || file->GetFilename() != kPlugin) {
            return true;
        }
    }
    return false;
}
// Checks the disk of a stage at a centre: land, slope, spread under the buildings, water, cells, towns, roads,
// markers, doors, quest refs and other bases. a_self: the base growing (its own refs and its old centre are fine).
Spot CheckSpot(RE::FormID a_ws, const RE::NiPoint3& a_c, float a_heading, std::int32_t a_stage, std::int32_t a_type, const Base* a_self,
    RE::TESObjectREFR* a_origin, std::int32_t a_theme)
{
    const auto  st = static_cast<std::size_t>(std::clamp(a_stage, 0, static_cast<std::int32_t>(kLastStage)));
    const float R = BD::kRingR[st];
    auto*       tes = RE::TES::GetSingleton();
    if (!tes || !a_origin) {
        return { false, "the land here is not loaded" };
    }
    // cells: the disk plus a 256-unit margin spans at most 2 x 2 exterior cells (deviation from one cell, §12); the
    // 50 m Walls and Keep at most 3 x 3 (§13)
    const auto cell = [](float v) { return static_cast<std::int32_t>(std::floor(v / 4096.0f)); };
    const std::int32_t span = st >= BD::kWallStage ? 2 : 1;
    if (cell(a_c.x + R + 256.0f) - cell(a_c.x - R - 256.0f) > span || cell(a_c.y + R + 256.0f) - cell(a_c.y - R - 256.0f) > span) {
        return { false, "the compound would cross too many cell borders here" };
    }
    // other bases
    for (const auto& o : g_bases) {
        if (&o != a_self && o.ws == a_ws && Dist2D(o.center, a_c) < R + RingOf(o) + BD::kClearBaseM * kUnitsPerM) {
            return { false, std::format("{} is too close (60 m between bases)", BaseName(o)) };
        }
    }
    // land, water, slope: a 4 m grid over the disk
    struct S
    {
        float x, y, h;
        bool  ok;
    };
    const auto        n = static_cast<std::int32_t>(std::ceil(R / BD::kGrid));
    const auto        w = 2 * n + 1;
    std::vector<S>    grid(static_cast<std::size_t>(w * w));
    std::int32_t      inside = 0, missing = 0;
    for (std::int32_t j = -n; j <= n; ++j) {
        for (std::int32_t i = -n; i <= n; ++i) {
            auto& s = grid[static_cast<std::size_t>((j + n) * w + (i + n))];
            s.x = a_c.x + static_cast<float>(i) * BD::kGrid;
            s.y = a_c.y + static_cast<float>(j) * BD::kGrid;
            s.ok = GroundAt(s.x, s.y, a_c.z, s.h);
            if (std::hypot(s.x - a_c.x, s.y - a_c.y) > R) {
                continue;
            }
            ++inside;
            if (!s.ok) {
                ++missing;
                continue;
            }
            if (auto* c = tes->GetCell(RE::NiPoint3{ s.x, s.y, s.h }); c && c->IsExteriorCell()) {
                if (c->GetExteriorWaterHeight() > s.h + BD::kWaterDepth) {
                    return { false, "there is water in the way" };
                }
                if (TownAt(c)) {
                    return { false, "this is town or owned land" };
                }
            }
        }
    }
    if (inside == 0 || missing * 10 > inside) {
        return { false, "the land here is not loaded" };
    }
    std::vector<float> slopes;
    for (std::int32_t j = -n + 1; j < n; ++j) {
        for (std::int32_t i = -n + 1; i < n; ++i) {
            const auto& c = grid[static_cast<std::size_t>((j + n) * w + (i + n))];
            if (!c.ok || std::hypot(c.x - a_c.x, c.y - a_c.y) > R) {
                continue;
            }
            const auto& xa = grid[static_cast<std::size_t>((j + n) * w + (i + n - 1))];
            const auto& xb = grid[static_cast<std::size_t>((j + n) * w + (i + n + 1))];
            const auto& ya = grid[static_cast<std::size_t>((j + n - 1) * w + (i + n))];
            const auto& yb = grid[static_cast<std::size_t>((j + n + 1) * w + (i + n))];
            if (!xa.ok || !xb.ok || !ya.ok || !yb.ok) {
                continue;
            }
            const float gx = (xb.h - xa.h) / (2.0f * BD::kGrid), gy = (yb.h - ya.h) / (2.0f * BD::kGrid);
            slopes.push_back(std::atan(std::hypot(gx, gy)) * 180.0f / std::numbers::pi_v<float>);
        }
    }
    if (!slopes.empty()) {
        std::ranges::sort(slopes);
        const float p90 = slopes[std::min(slopes.size() - 1, slopes.size() * 9 / 10)];
        if (p90 > BD::kSlopeP90) {
            return { false, std::format("the ground is too steep ({:.0f} degrees; {:.0f} at most)", p90, BD::kSlopeP90) };
        }
    }
    // spread under the stage's buildings
    const auto variant = BD::kForgeType[std::clamp(a_type, 0, 11)] ? 1 : 0;
    std::vector<Piece> under(BD::kStagePieces[std::clamp(a_theme, 0, 2)][st][variant].begin(), BD::kStagePieces[std::clamp(a_theme, 0, 2)][st][variant].end());
    if (st == BD::kWallStage) {  // 0.22.0: the wall ring and its towers too
        under.insert(under.end(), BD::kRings[std::clamp(a_theme, 0, 2)][st].begin(), BD::kRings[std::clamp(a_theme, 0, 2)][st].end());
    }
    for (const auto& p : under) {
        const auto at = Local(a_c, a_heading, p.x, p.y);
        float      lo = 1e9f, hi = -1e9f;
        for (const auto& s : grid) {
            if (s.ok && std::hypot(s.x - at.x, s.y - at.y) < 300.0f) {
                lo = std::min(lo, s.h), hi = std::max(hi, s.h);
            }
        }
        if (hi > lo && hi - lo > BD::kSpread[st]) {
            return { false, std::format("the ground under the {} is too uneven ({:.1f} m; {:.1f} m at most)", BD::kStageName[st], (hi - lo) / kUnitsPerM,
                                BD::kSpread[st] / kUnitsPerM) };
        }
    }
    // roads, map markers, doors to interiors, quest refs
    std::unordered_set<RE::FormID> own;
    if (a_self) {
        for (const auto id : BaseRefs(*a_self)) {
            own.insert(id);
        }
    }
    std::string why;
    tes->ForEachReferenceInRange(a_origin, R + BD::kClearMarkerM * kUnitsPerM + 2.0f * Dist2D(a_origin->GetPosition(), a_c), [&](RE::TESObjectREFR* a_ref) {
        if (!a_ref || a_ref->IsDisabled() || a_ref->IsDeleted() || own.contains(a_ref->GetFormID()) || a_ref->IsPlayerRef()) {
            return RE::BSContainer::ForEachResult::kContinue;
        }
        const float d = Dist2D(a_ref->GetPosition(), a_c) - R;
        auto*       base = a_ref->GetBaseObject();
        if (!base || d > BD::kClearMarkerM * kUnitsPerM) {
            return RE::BSContainer::ForEachResult::kContinue;
        }
        if (d < BD::kClearRoadM * kUnitsPerM && base->Is(RE::FormType::Static)) {
            if (auto* m = base->As<RE::TESModel>(); m && m->GetModel()) {
                std::string path = m->GetModel();
                std::ranges::transform(path, path.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (path.find("landscape\\roads") != std::string::npos) {
                    why = "a road runs too close";
                    return RE::BSContainer::ForEachResult::kStop;
                }
            }
        }
        if (d < BD::kClearMarkerM * kUnitsPerM && a_ref->extraList.HasType(RE::ExtraDataType::kMapMarker)) {
            why = "a map marker is too close";
            return RE::BSContainer::ForEachResult::kStop;
        }
        if (d < BD::kClearDoorM * kUnitsPerM && base->Is(RE::FormType::Door) && a_ref->extraList.HasType(RE::ExtraDataType::kTeleport)) {
            why = "a door is too close";
            return RE::BSContainer::ForEachResult::kStop;
        }
        if (d < BD::kClearAliasM * kUnitsPerM && !a_ref->As<RE::Actor>() && ForeignAlias(a_ref)) {
            why = std::format("something a quest uses is too close ({})", base->GetName() && *base->GetName() ? base->GetName() : "an object");
            return RE::BSContainer::ForEachResult::kStop;
        }
        return RE::BSContainer::ForEachResult::kContinue;
    });
    if (!why.empty()) {
        return { false, why };
    }
    return { true, {} };
}
std::string SuggestSpot(RE::FormID a_ws, const RE::NiPoint3& a_c, float a_heading, std::int32_t a_type, std::int32_t a_theme, RE::TESObjectREFR* a_origin)
{
    static constexpr const char* kDir[8] = { "east", "northeast", "north", "northwest", "west", "southwest", "south", "southeast" };
    for (float r = 30.0f; r <= BD::kSuggestM; r += 30.0f) {
        for (int k = 0; k < 8; ++k) {
            const float a = static_cast<float>(k) * std::numbers::pi_v<float> / 4.0f;
            RE::NiPoint3 c{ a_c.x + r * kUnitsPerM * std::cos(a), a_c.y + r * kUnitsPerM * std::sin(a), a_c.z };
            if (!GroundAt(c.x, c.y, a_c.z, c.z)) {
                continue;
            }
            if (CheckSpot(a_ws, c, a_heading, 0, a_type, nullptr, a_origin, a_theme).ok) {
                return std::format(" A spot about {:.0f} m to the {} passes: pitch the site there and found it then.", r, kDir[k]);
            }
        }
    }
    return " No spot within 150 m passes.";
}

// ---- locations (4.6): the base's cells are its player-house location while you own it ----
void TieLocation(Base& b, RE::PlayerCharacter* a_player)
{
    auto* loc = Own<RE::BGSLocation>(BD::kLocation + static_cast<RE::FormID>(b.slot));
    auto* tes = RE::TES::GetSingleton();
    if (!Settings::Get().baseLocations || !loc || !tes || !PlayerInBase(b, a_player, 0.0f)) {
        return;
    }
    if (const auto* in = FindInst(b.inst)) {
        loc->fullName = in->name.c_str();
    }
    const float R = RingOf(b);
    for (const auto& [dx, dy] : { std::pair{ 0.0f, 0.0f }, { R, 0.0f }, { -R, 0.0f }, { 0.0f, R }, { 0.0f, -R } }) {
        auto* cell = tes->GetCell(RE::NiPoint3{ b.center.x + dx, b.center.y + dy, b.center.z });
        if (!cell || !cell->IsExteriorCell() || !cell->IsAttached()) {
            continue;
        }
        auto* x = cell->extraList.GetByType<RE::ExtraLocation>();
        if (!x) {
            if (b.tieMissLogged++ < 4) {
                logger::info("Bases: cell {:08X} of '{}' has no location of its own; it is not tied", cell->GetFormID(), BaseName(b));
            }
            continue;
        }
        if (x->location == loc) {
            continue;
        }
        if (OurLocation(x->location)) {
            continue;  // another base's (never steal it)
        }
        if (!loc->parentLoc && x->location) {
            loc->parentLoc = x->location;  // the hold stays the parent, so crime and hold checks still work
        }
        b.ties.push_back({ cell->GetFormID(), x->location });
        x->location = loc;
        logger::info("Bases: cell {:08X} is now '{}' (player house; was {:08X})", cell->GetFormID(), BaseName(b), b.ties.back().orig ? b.ties.back().orig->GetFormID() : 0);
    }
}
void UntieLocation(Base& b)
{
    auto* loc = b.slot >= 0 ? Own<RE::BGSLocation>(BD::kLocation + static_cast<RE::FormID>(b.slot)) : nullptr;
    for (const auto& t : b.ties) {
        auto* cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(t.cell);
        auto* x = cell ? cell->extraList.GetByType<RE::ExtraLocation>() : nullptr;
        if (x && x->location == loc) {
            x->location = t.orig;
        }
    }
    if (!b.ties.empty()) {
        logger::info("Bases: {} cell(s) of '{}' have their own location back", b.ties.size(), BaseName(b));
    }
    b.ties.clear();
    if (loc) {
        loc->parentLoc = nullptr;
    }
}

// ---- residents (4.6) ----
RE::BGSRefAlias* QuestAlias(RE::TESQuest* a_q, std::string_view a_name, bool a_prefix)
{
    if (!a_q) {
        return nullptr;
    }
    for (auto* a : a_q->aliases) {
        if (!a || a->GetVMTypeID() != RE::BGSRefAlias::VMTYPEID) {
            continue;
        }
        const std::string_view n = a->aliasName.c_str() ? a->aliasName.c_str() : "";
        if (a_prefix ? (n.size() > a_name.size() && n.substr(0, a_name.size()) == a_name) : n == a_name) {
            return static_cast<RE::BGSRefAlias*>(a);
        }
    }
    return nullptr;
}
RE::Actor* AliasActor(RE::TESQuest* a_q, const RE::BGSRefAlias* a_alias)
{
    if (!a_q || !a_alias) {
        return nullptr;
    }
    auto  h = a_q->GetAliasedRef(a_alias->aliasID);
    auto  p = h.get();
    auto* a = p ? p->As<RE::Actor>() : nullptr;
    return a && !a->IsDead() ? a : nullptr;
}
RE::Actor* Spouse()
{
    auto* q = ::HW::Integrations::LookupForm<RE::TESQuest>(RE::TESDataHandler::GetSingleton(), BD::kSpouseQuest.id, BD::kSpouseQuest.plugin);
    return q && q->IsRunning() ? AliasActor(q, QuestAlias(q, BD::kSpouseAlias, false)) : nullptr;
}
std::vector<RE::Actor*> Children()
{
    std::vector<RE::Actor*> out;
    auto* dh = RE::TESDataHandler::GetSingleton();
    auto* q = ::HW::Integrations::LookupLoadedModByName(dh, BD::kAdoptionQuest.plugin) ? ::HW::Integrations::LookupForm<RE::TESQuest>(dh, BD::kAdoptionQuest.id, BD::kAdoptionQuest.plugin) : nullptr;
    if (!q) {
        return out;
    }
    for (auto* a : q->aliases) {
        if (!a || a->GetVMTypeID() != RE::BGSRefAlias::VMTYPEID) {
            continue;
        }
        const std::string_view n = a->aliasName.c_str() ? a->aliasName.c_str() : "";
        if (n.size() > 5 && n.substr(0, 5) == BD::kChildAliasPrefix) {
            if (auto* c = AliasActor(q, static_cast<RE::BGSRefAlias*>(a)); c && c->IsChild() && std::ranges::find(out, c) == out.end()) {
                out.push_back(c);
            }
        }
    }
    return out;
}
std::uint32_t AliasIndex(const Base& b, std::size_t a_k) { return static_cast<std::uint32_t>(b.slot * BD::kAliasesPerSlot) + static_cast<std::uint32_t>(a_k); }
bool ClearAlias(RE::BGSRefAlias* a_alias)
{
    auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
    auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
    if (!a_alias || !policy) {
        return false;
    }
    const auto handle = policy->GetHandleForObject(RE::BGSRefAlias::VMTYPEID, a_alias);
    if (!handle) {
        return false;
    }
    RE::BSTSmartPointer<RE::BSScript::Object> obj;
    if (!vm->FindBoundObject(handle, "ReferenceAlias", obj) || !obj) {
        if (!vm->CreateObject("ReferenceAlias", obj) || !obj) {
            return false;
        }
        vm->BindObject(obj, handle, false);
    }
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
    auto* args = RE::MakeFunctionArguments();
    return vm->DispatchMethodCall(obj, "Clear", args, cb);
}
RE::BGSRefAlias* OurAlias(std::uint32_t a_index)
{
    auto* q = ResidentsQuest();
    if (!q) {
        return nullptr;
    }
    for (auto* a : q->aliases) {
        if (a && a->aliasID == a_index && a->GetVMTypeID() == RE::BGSRefAlias::VMTYPEID) {
            return static_cast<RE::BGSRefAlias*>(a);
        }
    }
    return nullptr;
}
void EnsureResidentsQuest()
{
    if (auto* q = ResidentsQuest(); q && !q->IsRunning()) {
        Native(q, "Quest", "Start");
    }
}
std::pair<Base*, std::size_t> ResidentOf(RE::FormID a_actor)
{
    for (auto& b : g_bases) {
        for (std::size_t k = 0; k < kResidentSlots; ++k) {
            if (b.resident[k] == a_actor) {
                return { &b, k };
            }
        }
    }
    return { nullptr, 0 };
}
void MoveOut(Base& b, std::size_t a_k, bool a_quiet)
{
    const auto id = std::exchange(b.resident[a_k], 0);
    if (!id) {
        return;
    }
    ClearAlias(OurAlias(AliasIndex(b, a_k)));
    OwnBed(b, a_k);
    if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id)) {
        Native(a, "Actor", "EvaluatePackage");
        if (!a_quiet) {
            Notify(std::format("{} goes back to their own home.", a->GetDisplayFullName()));
        }
        logger::info("Bases: {:08X} moved out of '{}' (slot {})", id, BaseName(b), a_k);
    }
}
bool MoveIn(Base& b, std::size_t a_k, RE::Actor* a_actor)
{
    auto* q = ResidentsQuest();
    if (!q || !a_actor) {
        return false;
    }
    if (auto [other, k] = ResidentOf(a_actor->GetFormID()); other) {
        MoveOut(*other, k, true);
    }
    EnsureResidentsQuest();
    q->ForceRefIntoAlias(AliasIndex(b, a_k), a_actor);
    b.resident[a_k] = a_actor->GetFormID();
    b.movedIn[a_k] = clock::now();
    OwnBed(b, a_k);
    Native(a_actor, "Actor", "EvaluatePackage");
    logger::info("Bases: {} ({:08X}) lives at '{}' now (slot {})", a_actor->GetDisplayFullName(), a_actor->GetFormID(), BaseName(b), a_k);
    return true;
}
void EjectAll(Base& b)
{
    std::int32_t n = 0;
    for (std::size_t k = 0; k < kResidentSlots; ++k) {
        n += b.resident[k] != 0;
        MoveOut(b, k, true);
    }
    if (n > 0) {
        Notify(std::format("{} resident(s) of {} go back to their own homes.", n, BaseName(b)));
    }
}
std::int32_t ResidentCount(const Base& b) { return static_cast<std::int32_t>(std::ranges::count_if(b.resident, [](RE::FormID id) { return id != 0; })); }
std::int32_t ChildCount(const Base& b)
{
    std::int32_t n = 0;
    for (std::size_t k = 1; k <= 6; ++k) {
        n += b.resident[k] != 0;
    }
    return n;
}
bool Ignored(RE::Actor* a_actor)
{
    std::string name = a_actor->GetDisplayFullName() ? a_actor->GetDisplayFullName() : "";
    std::ranges::transform(name, name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::string list = Settings::Get().residentIgnore;
    std::ranges::transform(list, list.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::size_t at = 0;
    while (at <= list.size()) {
        const auto e = list.find(',', at);
        const auto w = Trim(list.substr(at, e == std::string::npos ? std::string::npos : e - at));
        if (!w.empty() && name.find(w) != std::string::npos) {
            return true;
        }
        if (e == std::string::npos) {
            break;
        }
        at = e + 1;
    }
    return false;
}
bool VanillaFollower(RE::Actor* a_actor)
{
    auto* q = ::HW::Integrations::LookupForm<RE::TESQuest>(RE::TESDataHandler::GetSingleton(), BD::kFollowerQuest.id, BD::kFollowerQuest.plugin);
    return q && AliasActor(q, QuestAlias(q, BD::kFollowerAlias, false)) == a_actor;
}
std::vector<RE::Actor*> FollowerCandidates(RE::PlayerCharacter* a_player)
{
    std::vector<RE::Actor*> out;
    auto* potential = RE::TESForm::LookupByID<RE::TESFaction>(BD::kPotentialFollowerFaction);
    auto* current = RE::TESForm::LookupByID<RE::TESFaction>(BD::kCurrentFollowerFaction);
    if (auto* pl = RE::ProcessLists::GetSingleton()) {
        pl->ForEachHighActor([&](RE::Actor* a) {
            if (!a || a == a_player || a->IsDead() || a->IsChild() || a->IsCommandedActor() || a->IsHostileToActor(a_player) ||
                Dist2D(a->GetPosition(), a_player->GetPosition()) > 1500.0f || Ignored(a)) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            const bool follower = a->IsPlayerTeammate() || (current && a->IsInFaction(current)) || (potential && a->IsInFaction(potential));
            if (follower && a->GetActorBase() && !ResidentOf(a->GetFormID()).first) {
                out.push_back(a);
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });
    }
    return out;
}
void ResidentTick(Base& b)
{
    if (const auto* in = FindInst(b.inst); !in || in->mode != kModePermanent) {  // 4.1: a temporary site holds no residents
        EjectAll(b);
        return;
    }
    for (std::size_t k = 0; k < kResidentSlots; ++k) {
        if (!b.resident[k]) {
            continue;
        }
        auto* a = RE::TESForm::LookupByID<RE::Actor>(b.resident[k]);
        if (!a || a->IsDead()) {
            logger::info("Bases: resident {:08X} of '{}' is gone; slot {} freed", b.resident[k], BaseName(b), k);
            MoveOut(b, k, true);
            continue;
        }
        if (k == 0 && clock::now() - b.movedIn[k] > 15s) {  // 0.26.0: the spouse slot keeps only your spouse (a divorce or a new marriage frees it)
            auto* sp = Spouse();
            if (sp != a) {
                Notify(std::format("{} is no longer your spouse and leaves {}.", a->GetDisplayFullName(), BaseName(b)));
                MoveOut(b, k, true);
                continue;
            }
        }
        if (a->IsPlayerTeammate() && clock::now() - b.movedIn[k] > 15s) {  // recruited again (our menu, their own dialogue or a framework): the alias lets go
            Notify(std::format("{} follows you again and leaves {}.", a->GetDisplayFullName(), BaseName(b)));
            MoveOut(b, k, true);
            continue;
        }
        OwnBed(b, k);
    }
}

// ---- founding, stages, abandoning ----
std::int32_t FreeBaseSlot()
{
    for (std::int32_t s = 0; s < BD::kSlots; ++s) {
        if (std::ranges::none_of(g_bases, [s](const Base& b) { return b.slot == s; })) {
            return s;
        }
    }
    return -1;
}
bool TempStanding(std::int32_t a_type)
{
    if (IsCampType(a_type)) {
        return Bundles::CampStanding(KindOfType(a_type));
    }
    const auto si = kTypeSite[a_type];
    return si >= 0 && Lair::StandingLair() == kSites[static_cast<std::size_t>(si)].key;
}
std::string FoundBlock(std::size_t a_i, RE::PlayerCharacter* a_player)
{
    const auto t = TypeOfSite(a_i);
    auto*      in = t >= 0 ? FindInst(g_active[t]) : nullptr;
    if (!BasesOn()) {
        return "Permanent bases are switched off (bPermanentBases).";
    }
    if (!in || t <= 1) {
        return "This site cannot become a permanent base.";
    }
    if (in->mode == kModePermanent) {
        return "This is already a permanent base.";
    }
    if (RankNow(a_i) < BD::kStageRank[0]) {
        return std::format("The site must be rank {} to found a base here (it is rank {}).", Roman(BD::kStageRank[0]), Roman(RankNow(a_i)));
    }
    const auto max = std::min(Settings::Get().maxPermanent, BD::kSlots);
    if (static_cast<std::int32_t>(g_bases.size()) >= max || FreeBaseSlot() < 0) {
        return std::format("You already hold {} permanent base(s), the most you can (iMaxPermanent {}).", g_bases.size(), max);
    }
    Frame f;
    if (!TempHostFrame(kSites[a_i], f) || !TempStanding(t)) {
        return "Stand at the site while it is set up to found it here.";
    }
    auto* ws = a_player->GetWorldspace();
    if (!ws || ws->GetFormID() != f.worldspace) {
        return "Bases can only be founded outdoors.";
    }
    return {};
}
void Found(std::size_t a_i)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!player) {
        return;
    }
    if (auto why = FoundBlock(a_i, player); !why.empty()) {
        Message(why);
        return;
    }
    const auto t = TypeOfSite(a_i);
    auto*      in = FindInst(g_active[t]);
    Frame      f;
    TempHostFrame(kSites[a_i], f);
    const auto theme = BD::kTypeTheme[t];
    const auto spot = CheckSpot(f.worldspace, f.center, f.heading, 0, t, nullptr, f.anchor ? f.anchor : player, theme);
    if (!spot.ok) {
        Message(std::format("{} can't be founded here: {}.{}", in->name, spot.why, SuggestSpot(f.worldspace, f.center, f.heading, t, theme, f.anchor ? f.anchor : player)));
        return;
    }
    HW::DetachedHost h;
    const bool       ok = IsCampType(t) ? Bundles::DetachForBase(KindOfType(t), h) : Lair::DetachForBase(h);
    if (!ok) {
        Message("The site's host could not be handed over; nothing changed.");
        return;
    }
    Base b;
    b.inst = in->id;
    b.slot = FreeBaseSlot();
    b.type = t;
    b.theme = static_cast<std::uint8_t>(theme);
    b.stage = 0;
    b.ws = h.worldspace;
    b.center = h.center;
    b.heading = h.heading;
    b.zOrigin = h.zOrigin;
    b.hostRadius = h.radius;
    b.stroke = h.stroke;
    b.host = std::move(h.objects);
    b.flora = std::move(h.flora);
    if (auto* anchor = AnchorOf(b)) {
        anchor->MoveTo(player);
        auto c = b.center;
        float g = b.zOrigin;
        GroundAt(c.x, c.y, b.center.z, g);
        c.z = g;
        anchor->SetPosition(c);
        anchor->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, b.heading });
    }
    in->mode = kModePermanent;
    in->ws = b.ws;
    in->pos = b.center;
    const auto inst = b.inst;
    g_bases.push_back(std::move(b));
    g_s[a_i].builtAt = {};  // the ledger pieces are placed again from the base's frame
    BuildCompound(inst, false);
    logger::info("Bases: '{}' founded (type {}, slot {}, {} host refs kept, stroke {})", in->name, t, g_bases.back().slot, g_bases.back().host.size(), g_bases.back().stroke);
    Notify(std::format("{} is now a permanent base: the Hearth. A palisade, two tents and a chest go up; craft beds and the Hall at the workbench.", in->name));
}
void Abandon(std::uint32_t a_inst)
{
    auto* b = BaseOfInst(a_inst);
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!b || !player) {
        return;
    }
    const auto i = SiteOfBase(*b);
    EjectAll(*b);
    UntieLocation(*b);
    if (auto* chest = Ref(b->chest)) {
        if (const auto n = MoveAllTo(chest, player); n > 0) {
            Notify(std::format("You take {} item{} from the base's chest.", n, n == 1 ? "" : "s"));
        }
    }
    Unplace(b->chest);
    for (auto& id : b->pieces) {
        Unplace(id);
    }
    for (auto& id : b->bed) {
        Unplace(id);
    }
    for (auto& id : b->host) {
        if (auto* r = Ref(id)) {
            if (auto* c = r->GetBaseObject(); c && c->Is(RE::FormType::Container)) {
                MoveAllTo(r, player);
            }
        }
        Unplace(id);
    }
    HW::Ground::RestoreFlora(b->flora, true);
    if (b->stroke) {
        SkyBuild::Terrain::QueueRestore(b->stroke);
    }
    HW::Navmesh::BaseLeft(b->slot + 1);
    // 0.30.0: built pieces standing there go into the stash with their spots (they come back around your camp)
    Arrange::OwnerGone(b->center, (b->pieceMode ? BD::kRingR[kLastStage] : RingOf(*b)) + 700.0f, Arrange::OwnerId('C', "4"));
    if (auto* anchor = AnchorOf(*b)) {
        auto* dh = RE::TESDataHandler::GetSingleton();
        if (auto* mark = Ref(::HW::Integrations::LookupFormID(dh, kHoldingMarker, kPlugin))) {
            anchor->MoveTo(mark);
        }
    }
    if (auto* in = FindInst(a_inst)) {
        in->mode = 0;
        Notify(std::format("{} is abandoned. Its ground is restored; the site is yours to set up again.", in->name));
    }
    logger::info("Bases: '{}' abandoned ({} host refs, {} pieces removed; stroke {} restore queued)", BaseName(*b), b->host.size(), b->pieces.size(), b->stroke);
    std::erase_if(g_bases, [a_inst](const Base& x) { return x.inst == a_inst; });
    TearDown(i);
}
void StageUp(Base& b, std::int32_t a_to)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (b.stage + 1 != a_to || a_to > static_cast<std::int32_t>(kLastStage) || !player) {
        return;
    }
    b.stage = static_cast<std::uint8_t>(a_to);
    BuildCompound(b.inst, false);
    g_spotBase = -1;
    Notify(std::format("{}: the {} goes up.", BaseName(b), BD::kStageName[a_to]));
}
void AddBed(Base& b, std::size_t a_k)
{
    if (a_k >= kBedSlots || b.bedWanted[a_k]) {
        return;
    }
    b.bedWanted[a_k] = 1;
    const auto inst = b.inst;
    QueueBaseJob([inst, a_k] {
        auto* bb = BaseOfInst(inst);
        const auto* p = bb ? BedSlotPiece(*bb, a_k) : nullptr;
        if (!p) {
            return;
        }
        if (auto* r = PlaceBasePiece(*bb, ApplyV(*p, bb->bedStyle))) {
            bb->bed[a_k] = r->GetFormID();
            OwnBed(*bb, a_k);
            bb->nav = false;
        }
    });
}
std::size_t BedsOf(const Base& b, std::size_t a_from, std::size_t a_to)
{
    std::size_t n = 0;
    for (auto k = a_from; k < a_to; ++k) {
        n += b.bedWanted[k] != 0;
    }
    return n;
}
std::int32_t ChildRoom(const Base& b) { return 2 * (BedStage(b) + 1) - static_cast<std::int32_t>(BedsOf(b, 1, 7)); }
std::int32_t FollowerRoom(const Base& b) { return (BedStage(b) + 1) - static_cast<std::int32_t>(BedsOf(b, 7, 10)); }

void OnBaseToken(std::int32_t a_tok, std::int32_t a_count)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    auto* tok = a_tok >= 0 && a_tok < BD::kAllTokens ? Bound(Form{ kPlugin, BD::kTokenId[a_tok] }) : nullptr;
    if (!player || !tok) {
        return;
    }
    Take(player, tok, a_count);
    auto* b = BaseHere(player, 300.0f);
    if (!b) {
        Notify("Craft compound work at the workbench of a permanent base.");
        return;
    }
    ReqSpend(BaseReq(a_tok, PoolOfSite(SiteOfBase(*b))));  // 0.25.0: the recipe's slay objective (HW_ObjBase<i>)
    switch (a_tok) {
    case BD::kTHall:
        StageUp(*b, 1);
        break;
    case BD::kTWings:
        StageUp(*b, 2);
        break;
    case BD::kTWalls:
        StageUp(*b, 3);
        break;
    case BD::kTKeep:
        StageUp(*b, 4);
        break;
    case BD::kTDoubleBed:
        AddBed(*b, 0);
        Notify(std::format("A double bed for {}.", BaseName(*b)));
        break;
    case BD::kTChildBed:
        for (std::size_t k = 1; k <= 6; ++k) {
            if (!b->bedWanted[k] && static_cast<std::int32_t>(k) <= 2 * (BedStage(*b) + 1)) {
                AddBed(*b, k);
                Notify(std::format("A child's bed for {} ({} of {}).", BaseName(*b), BedsOf(*b, 1, 7), 2 * (BedStage(*b) + 1)));
                break;
            }
        }
        break;
    case BD::kTFollowerBed:
        for (std::size_t k = 7; k < kBedSlots; ++k) {
            if (!b->bedWanted[k] && static_cast<std::int32_t>(k - 7) <= BedStage(*b)) {
                AddBed(*b, k);
                Notify(std::format("A follower's bed for {} ({} of {}).", BaseName(*b), BedsOf(*b, 7, 10), BedStage(*b) + 1));
                break;
            }
        }
        break;
    default:
        break;
    }
}

// ---- the recipe GLOBs ----
void BaseSyncGlobs(RE::PlayerCharacter* a_player)
{
    auto set = [](std::int32_t g, float v) {
        if (auto* gl = BaseGlob(g)) {
            gl->value = v;
        }
    };
    Base* b = BasesOn() ? BaseHere(a_player, 300.0f) : nullptr;
    if (b && ActiveBase(SiteOfBase(*b)) != b) {
        b = nullptr;  // another instance of the type is standing: its ledger is the active one
    }
    set(BD::kGHere, b ? 1.0f : 0.0f);
    set(BD::kGStage, b ? static_cast<float>(b->stage + 1) : 0.0f);
    set(BD::kGDouble, b && b->bedWanted[0] ? 1.0f : 0.0f);
    set(BD::kGChildBeds, b ? static_cast<float>(std::max(0, ChildRoom(*b))) : 0.0f);
    set(BD::kGFollowerBeds, b ? static_cast<float>(std::max(0, FollowerRoom(*b))) : 0.0f);
    std::int32_t ok = -1;  // the next stage, when it can go up here
    const auto   next = b ? static_cast<std::size_t>(b->stage) + 1 : 0;
    if (b && !b->pieceMode && next <= kLastStage && RankNow(SiteOfBase(*b)) >= BD::kStageRank[next] && (Linear() || Renown() >= BD::kStageRenown[next])) {
        const auto idx = static_cast<std::int32_t>(b - g_bases.data());
        const auto now = clock::now();
        if (g_spotBase != idx || now - g_spotAt > 10s) {  // the check reads ~400 land heights and the nearby refs: at most every 10 s
            g_spotBase = idx;
            g_spotAt = now;
            auto*      anchor = AnchorOf(*b);
            const auto s = CheckSpot(b->ws, b->center, b->heading, b->stage + 1, b->type, b, anchor ? anchor : a_player, b->theme);
            g_spotOk = s.ok;
            g_spotWhy = s.why;
        }
        ok = g_spotOk ? static_cast<std::int32_t>(next) : -1;
    }
    set(BD::kGHallOK, ok == 1 ? 1.0f : 0.0f);
    set(BD::kGWingsOK, ok == 2 ? 1.0f : 0.0f);
    set(BD::kGWallsOK, ok == 3 ? 1.0f : 0.0f);
    set(BD::kGKeepOK, ok == 4 ? 1.0f : 0.0f);
    ObjSyncBaseGlobs(b ? PoolOfSite(SiteOfBase(*b)) : -1);  // 0.25.0
}

// ---- the board: Site care > Home ----
bool BaseMenuShown(std::size_t a_i)
{
    const auto t = TypeOfSite(a_i);
    return BasesOn() && t > 1 && (ActiveBase(a_i) || RankNow(a_i) >= BD::kStageRank[0]);
}
void OpenResidents(std::uint32_t a_inst);
void OpenHome(std::size_t a_i)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    auto* b = ActiveBase(a_i);
    g_acts.clear();
    std::vector<std::string> labels;
    auto add = [&](std::string a_label, std::function<void()> a_fn) {
        labels.push_back(std::move(a_label));
        g_acts.push_back(std::move(a_fn));
    };
    if (!b) {
        const auto why = player ? FoundBlock(a_i, player) : std::string("?");
        add("Found a permanent base here", [a_i] { Found(a_i); });
        add("Back", [a_i] { OpenCare(a_i); });
        ShowButtons(std::format("Found {} as a permanent base? It stays standing where it is, and a hall, walls and a keep may follow. Your family may take up "
                                "residence only when a proper house stands: a hall, walls on every side, a door, and a bed for each who would live there. {}",
                        kSites[a_i].title, why.empty() ? "It can be founded here." : why),
            labels);
        return;
    }
    const auto inst = b->inst;
    add(std::format("Residents ({})", ResidentCount(*b)), [inst] { OpenResidents(inst); });
    add(std::format("Name: {}", BaseName(*b)), [a_i] {  // 0.26.0: the home's name is the site's name (map, location, board)
        Message("Rename this home in SKSE Menu Framework: Hearthward > Site Ledgers > Your sites, its name field, Rename. The new name shows on the "
                "board and is the location name when you walk in.");
        (void)a_i;
    });
    add(std::format("Style: {}", BD::kThemeName[std::min<std::size_t>(b->theme, 2)]), [inst, a_i] {
        if (auto* bb = BaseOfInst(inst)) {
            bb->theme = static_cast<std::uint8_t>((bb->theme + 1) % 3);
            BuildCompound(inst, true);
        }
        OpenHome(a_i);
    });
    add("Furnishings...", [inst, a_i] { g_furnPage = 0; OpenFurnishings(inst, a_i); });
    add("Abandon this base", [inst, a_i] {
        g_acts.clear();
        g_acts.push_back([inst] { Abandon(inst); });
        g_acts.push_back([a_i] { OpenHome(a_i); });
        ShowButtons("Abandon this base? Its residents go home, everything it built is taken down and the ground is restored. The site's ledger stays yours.",
            { "Abandon", "Keep it" });
    });
    add("Back", [a_i] { OpenCare(a_i); });
    std::string next;
    if (StageOf(*b) < kLastStage) {
        const auto r = BD::kStageRank[b->stage + 1];
        const auto rn = BD::kStageRenown[b->stage + 1];
        next = RankNow(a_i) < r ? std::format(" The {} needs rank {}.", BD::kStageName[b->stage + 1], Roman(r)) :
               !Linear() && Renown() < rn ? std::format(" The {} needs Renown {} (you have {}).", BD::kStageName[b->stage + 1], rn, Renown()) :
               (g_spotBase >= 0 && !g_spotOk && !g_spotWhy.empty()) ? std::format(" The {} can't go up here: {}.", BD::kStageName[b->stage + 1], g_spotWhy) :
                                                                       std::format(" Craft the {} at the workbench.", BD::kStageName[b->stage + 1]);
    }
    ShowButtons(std::format("{}: the {} ({} style). Beds: double {}, children {}/{}, followers {}/{}.{}", BaseName(*b), BD::kStageName[b->stage],
                    BD::kThemeName[std::min<std::size_t>(b->theme, 2)], b->bedWanted[0] ? "yes" : "no", BedsOf(*b, 1, 7), 2 * (BedStage(*b) + 1), BedsOf(*b, 7, 10),
                    BedStage(*b) + 1, next),
        labels);
}
// 0.33.1: a proper house — hall (stage or a placed hall piece, the roofed shell until roofs exist),
// walls on every side (four wall-role pieces in the ring), a door (one gate-role piece), plus the existing
// bed checks at move-in. Does not evict anyone already living here.
bool HouseComplete(const Base& b)
{
    const float r = (b.pieceMode ? BD::kRingR[kLastStage] : RingOf(b)) + 300.0f;
    const auto  roles = Arrange::RolesWithin(b.center, r);
    const bool  hall = b.stage >= 1 || roles[Arrange::Catalog::kRoleHall] >= 1;
    return hall && roles[Arrange::Catalog::kRoleWall] >= 4 && roles[Arrange::Catalog::kRoleGate] >= 1;
}
std::string HouseNeed(const Base& b)
{
    const float r = (b.pieceMode ? BD::kRingR[kLastStage] : RingOf(b)) + 300.0f;
    const auto  roles = Arrange::RolesWithin(b.center, r);
    const bool  hall = b.stage >= 1 || roles[Arrange::Catalog::kRoleHall] >= 1;
    std::vector<const char*> miss;
    if (!hall) {
        miss.push_back("a hall");
    }
    if (roles[Arrange::Catalog::kRoleWall] < 4) {
        miss.push_back("walls on every side");
    }
    if (roles[Arrange::Catalog::kRoleGate] < 1) {
        miss.push_back("a door");
    }
    if (miss.empty()) {
        return {};
    }
    std::string out = "A proper house needs ";
    for (std::size_t i = 0; i < miss.size(); ++i) {
        if (i && i + 1 == miss.size()) {
            out += " and ";
        } else if (i) {
            out += ", ";
        }
        out += miss[i];
    }
    out += " — then a bed for each who would live here.";
    return out;
}
void OpenResidents(std::uint32_t a_inst)
{
    auto* b = BaseOfInst(a_inst);
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!b || !player) {
        return;
    }
    const auto i = SiteOfBase(*b);
    g_acts.clear();
    std::vector<std::string> labels;
    auto add = [&](std::string a_label, std::function<void()> a_fn) {
        labels.push_back(std::move(a_label));
        g_acts.push_back(std::move(a_fn));
    };
    // spouse
    if (auto* sp = LiveActor(b->resident[0])) {
        add(std::format("{}: go back home", sp->GetDisplayFullName()), [a_inst] {
            if (auto* bb = BaseOfInst(a_inst)) {
                MoveOut(*bb, 0, false);
                OpenResidents(a_inst);
            }
        });
    } else if (auto* sp2 = Spouse()) {
        add(std::format("Ask {} to live here", sp2->GetDisplayFullName()), [a_inst] {
            auto* bb = BaseOfInst(a_inst);
            auto* s = Spouse();
            if (!bb || !s) {
                return;
            }
            if (!HouseComplete(*bb)) {
                Message(HouseNeed(*bb).c_str());
                return;
            }
            if (!bb->bedWanted[0]) {
                Message("Your spouse needs a double bed here first (craft one at the workbench).");
                return;
            }
            if (MoveIn(*bb, 0, s)) {
                Notify(std::format("{} will make {} their home.", s->GetDisplayFullName(), BaseName(*bb)));
            }
            OpenResidents(a_inst);
        });
    }
    // children
    const auto kids = Children();
    if (ChildCount(*b) > 0) {
        add("Send the children home", [a_inst] {
            if (auto* bb = BaseOfInst(a_inst)) {
                for (std::size_t k = 1; k <= 6; ++k) {
                    MoveOut(*bb, k, true);
                }
                Notify("The children go back to their own home.");
                OpenResidents(a_inst);
            }
        });
    }
    if (!kids.empty() && static_cast<std::size_t>(ChildCount(*b)) < kids.size()) {
        add(std::format("Bring the children here ({} child bed{})", BedsOf(*b, 1, 7), BedsOf(*b, 1, 7) == 1 ? "" : "s"), [a_inst] {
            auto* bb = BaseOfInst(a_inst);
            if (!bb) {
                return;
            }
            if (!HouseComplete(*bb)) {
                Message(HouseNeed(*bb).c_str());
                return;
            }
            std::int32_t moved = 0, waiting = 0;
            for (auto* c : Children()) {
                if (std::ranges::find(bb->resident, c->GetFormID()) != bb->resident.end()) {
                    continue;
                }
                std::size_t k = 1;
                while (k <= 6 && (bb->resident[k] || !bb->bedWanted[k])) {
                    ++k;
                }
                if (k > 6) {
                    ++waiting;
                    continue;
                }
                moved += MoveIn(*bb, k, c) ? 1 : 0;
            }
            Notify(waiting > 0 ? std::format("{} child(ren) move in; {} more need a child's bed each.", moved, waiting) :
                                 std::format("{} child(ren) move in to {}.", moved, BaseName(*bb)));
            OpenResidents(a_inst);
        });
    }
    // followers
    add(std::format("Send a follower to live here ({} bed{} free)", std::max<std::size_t>(0, BedsOf(*b, 7, 10) - (static_cast<std::size_t>(ResidentCount(*b)) -
                                                                                                   static_cast<std::size_t>(ChildCount(*b)) - (b->resident[0] ? 1u : 0u))),
            ""),
        [a_inst] {
            auto* bb = BaseOfInst(a_inst);
            auto* pl = RE::PlayerCharacter::GetSingleton();
            if (!bb || !pl) {
                return;
            }
            auto cands = FollowerCandidates(pl);
            if (cands.empty()) {
                Message("No follower is standing near you.");
                return;
            }
            g_acts.clear();
            std::vector<std::string> l2;
            for (std::size_t n = 0; n < cands.size() && n < 5; ++n) {
                const auto id = cands[n]->GetFormID();
                l2.emplace_back(cands[n]->GetDisplayFullName());
                g_acts.push_back([a_inst, id] {
                    auto* b2 = BaseOfInst(a_inst);
                    auto* a = RE::TESForm::LookupByID<RE::Actor>(id);
                    if (!b2 || !a) {
                        return;
                    }
                    std::size_t k = 7;
                    while (k < kBedSlots && (b2->resident[k] || !b2->bedWanted[k])) {
                        ++k;
                    }
                    if (k >= kBedSlots) {
                        Message("Every follower's bed here is taken. Craft another at the workbench (one per stage).");
                        return;
                    }
                    if (a->IsPlayerTeammate()) {
                        if (!VanillaFollower(a)) {
                            Message(std::format("{} follows you through their own framework. Dismiss them through their own dialogue first, then send them here.",
                                a->GetDisplayFullName()));
                            return;
                        }
                        auto* fq = ::HW::Integrations::LookupForm<RE::TESQuest>(RE::TESDataHandler::GetSingleton(), BD::kFollowerQuest.id, BD::kFollowerQuest.plugin);
                        Native(fq, "DialogueFollowerScript", "DismissFollower", static_cast<std::int32_t>(0), static_cast<std::int32_t>(0));
                    }
                    MoveIn(*b2, k, a);
                    Notify(std::format("{} will live at {}.", a->GetDisplayFullName(), BaseName(*b2)));
                });
            }
            l2.emplace_back("Cancel");
            g_acts.push_back([a_inst] { OpenResidents(a_inst); });
            ShowButtons("Who should live here?", l2);
        });
    std::vector<RE::FormID> fol;
    for (std::size_t k = 7; k < kResidentSlots; ++k) {
        if (b->resident[k]) {
            fol.push_back(b->resident[k]);
        }
    }
    if (!fol.empty()) {
        add("Invite a follower to come along", [a_inst, fol] {
            g_acts.clear();
            std::vector<std::string> l2;
            for (const auto id : fol) {
                auto* a = LiveActor(id);
                if (!a) {
                    continue;
                }
                l2.emplace_back(a->GetDisplayFullName());
                g_acts.push_back([a_inst, id] {
                    auto* b2 = BaseOfInst(a_inst);
                    auto* a2 = LiveActor(id);
                    if (!b2 || !a2) {
                        return;
                    }
                    for (std::size_t k = 7; k < kResidentSlots; ++k) {
                        if (b2->resident[k] == id) {
                            MoveOut(*b2, k, true);
                        }
                    }
                    auto* fq = ::HW::Integrations::LookupForm<RE::TESQuest>(RE::TESDataHandler::GetSingleton(), BD::kFollowerQuest.id, BD::kFollowerQuest.plugin);
                    Native(fq, "DialogueFollowerScript", "SetFollower", static_cast<RE::TESObjectREFR*>(a2));
                    Notify(std::format("{} comes along.", a2->GetDisplayFullName()));
                });
            }
            l2.emplace_back("Cancel");
            g_acts.push_back([a_inst] { OpenResidents(a_inst); });
            ShowButtons("Who comes along?", l2);
        });
    }
    add("Back", [i] { OpenHome(i); });
    std::string who;
    for (std::size_t k = 0; k < kResidentSlots; ++k) {
        if (auto* a = LiveActor(b->resident[k])) {
            who += std::format("{}{}", who.empty() ? "" : ", ", a->GetDisplayFullName());
        }
    }
    ShowButtons(std::format("Residents of {}: {}.", BaseName(*b), who.empty() ? "nobody yet" : who), labels);
}

// ---- hooks from the ledger code ----
float BaseResidentDecay(std::size_t a_i, std::int32_t a_day)  // 4.6 upkeep: +0.25 a day per resident unless fed
{
    const auto* b = ActiveBase(a_i);
    if (!b || a_day - b->fedDay <= 3) {
        return 0.0f;
    }
    return 0.25f * static_cast<float>(ResidentCount(*b));
}
void BaseFed(std::size_t a_i)
{
    if (auto* b = ActiveBase(a_i)) {
        b->fedDay = DayNow();
    }
}
bool BaseRaidBlocked(std::size_t a_i)  // raids skip bases where children live (the walls don't change that: §13)
{
    const auto* b = ActiveBase(a_i);
    return b && ChildCount(*b) > 0;
}
void BaseSlept(float a_slept)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    auto* b = player ? BaseHere(player) : nullptr;
    if (!b || a_slept + 0.05f < Settings::Get().sleepMinHours) {
        return;
    }
    if (IsCampType(b->type)) {
        Bundles::GrantCampBuff(KindOfType(b->type));
    } else {
        Lair::GrantBlessing(kSites[SiteOfBase(*b)].key);
    }
}

// ---- the tick: only the base you are near does work (4.4) ----
void BaseTick(RE::PlayerCharacter* a_player)
{
    RunBaseJobs();
    const auto now = clock::now();
    if (now - g_baseSlow < 2s) {
        return;
    }
    g_baseSlow = now;
    const float tickR = Settings::Get().baseTickMeters * kUnitsPerM;
    for (auto& b : g_bases) {
        ResidentTick(b);  // bookkeeping for every base (cheap: ten lookups)
        auto* in = FindInst(b.inst);
        if (!in) {
            continue;
        }
        if (!PlayerInBase(b, a_player, tickR)) {
            if (b.nav && !PlayerInBase(b, a_player, 4096.0f)) {
                HW::Navmesh::BaseLeft(b.slot + 1);
                b.nav = false;
            }
            b.told = false;
            continue;
        }
        // arrival: the base's ledger becomes the active one of its type unless another of that type is standing
        if (g_active[b.type] != b.inst) {
            if (!TempStanding(b.type)) {
                Activate(b.inst);
            } else if (!b.told) {
                b.told = true;
                Notify(std::format("Your {} is standing elsewhere; {}'s ledger waits until you pack it up.", TypeName(b.type), in->name));
            }
        }
        if (b.verify && !b.building) {
            b.verify = false;
            const bool lost = std::ranges::any_of(b.pieces, [](RE::FormID id) { return !Ref(id); }) || (b.pieces.empty() && !b.pieceMode) ||
                              std::ranges::any_of(std::views::iota(std::size_t{ 0 }, kBedSlots), [&b](std::size_t k) { return b.bedWanted[k] && !Ref(b.bed[k]); });
            if (lost) {
                logger::info("Bases: '{}' is missing pieces; building it again", in->name);
                BuildCompound(b.inst, false);
            }
        }
        if (PlayerInBase(b, a_player, 0.0f)) {
            TieLocation(b, a_player);
        }
        if (!b.building && !b.nav && PlayerInBase(b, a_player, 1024.0f) && !HW::Navmesh::LairOwned()) {
            b.nav = true;
            HW::Navmesh::BaseNear(b.slot + 1, BaseRefs(b), b.center, RingOf(b));
        }
    }
}

// ---- 0.24.1 furnishings: bed style and each stage's decor, saved with the base ----
void OpenFurnishings(std::uint32_t a_inst, std::size_t a_i)
{
    auto*                              b = BaseOfInst(a_inst);
    std::vector<std::string>           labels;
    std::vector<std::function<void()>> acts;
    if (!b) {
        OpenHome(a_i);
        return;
    }
    auto cycle = [](std::uint8_t a_v, std::uint8_t a_n, std::uint8_t a_safe) {  // next variant you have unlocked and that fits, then back to as built
        for (int n = 0; n <= a_n + 1; ++n) {
            a_v = static_cast<std::uint8_t>(a_v >= a_n ? 0 : a_v + 1);
            if (a_v == 0 || (VariantOpen(a_v) && ((a_safe >> a_v) & 1u))) {
                break;
            }
        }
        return a_v;
    };
    const auto th = std::min<std::size_t>(b->theme, 2);
    labels.push_back(std::format("Beds: {}", VLabel(BD::kChildBeds[0].empty() ? BD::kDoubleBed[0][0].base : BD::kChildBeds[0][0].base, b->bedStyle)));
    acts.push_back([a_inst, a_i, cycle] {
        if (auto* bb = BaseOfInst(a_inst)) {
            bb->bedStyle = cycle(bb->bedStyle, 2, kSafeBedVar[std::min<std::size_t>(bb->theme, 2)]);
            BuildCompound(a_inst, true);
        }
        OpenFurnishings(a_inst, a_i);
    });
    for (std::size_t s = 0; s <= StageOf(*b); ++s) {
        const auto& sp = BD::kStagePieces[th][s][BD::kForgeType[b->type] ? 1 : 0];
        if (std::ranges::none_of(sp, [](const Piece& p) { return VCount(p.base) > 0; })) {
            continue;  // this stage has no swappable decor (its tents, stations and workbenches keep their form)
        }
        labels.push_back(std::format("{} banners: {}", BD::kStageName[s], b->stageVar[s] == 0 ? std::string("as built") : std::format("style {}", b->stageVar[s])));
        acts.push_back([a_inst, a_i, s, cycle] {
            if (auto* bb = BaseOfInst(a_inst)) {
                bb->stageVar[s] = cycle(bb->stageVar[s], 2, kSafeStageVar[std::min<std::size_t>(bb->theme, 2)]);
                BuildCompound(a_inst, false);
            }
            OpenFurnishings(a_inst, a_i);
        });
    }
    ShowPaged(std::format("Furnishings of {}: bed style and the decor of each stage (tables, shelves, storage, braziers, candles, seats). Walls and tents follow the base style.", BaseName(*b)),
        labels, acts, g_furnPage, [a_inst, a_i] { OpenFurnishings(a_inst, a_i); }, [a_i] { OpenHome(a_i); });
}

// ---- co-save (HWS1 v6) ----
void BaseSave(SKSE::SerializationInterface* a_intfc)
{
    W(a_intfc, static_cast<std::uint32_t>(g_bases.size()));
    for (const auto& b : g_bases) {
        W(a_intfc, b.inst), W(a_intfc, b.slot), W(a_intfc, b.type), W(a_intfc, b.theme), W(a_intfc, b.stage);
        W(a_intfc, b.ws), W(a_intfc, b.center), W(a_intfc, b.heading), W(a_intfc, b.zOrigin), W(a_intfc, b.hostRadius), W(a_intfc, b.stroke);
        WIds(a_intfc, b.host), WIds(a_intfc, b.flora), WIds(a_intfc, b.pieces);
        W(a_intfc, b.chest);
        for (std::size_t k = 0; k < kBedSlots; ++k) {
            W(a_intfc, b.bed[k]), W(a_intfc, b.bedWanted[k]);
        }
        for (const auto id : b.resident) {
            W(a_intfc, id);
        }
        W(a_intfc, b.fedDay);
        W(a_intfc, b.bedStyle), W(a_intfc, b.stageVar);  // v9 (0.24.1)
    }
}
void BaseLoad(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
{
    std::uint32_t n = 0;
    R(a_intfc, n);
    g_bases.clear();
    for (std::uint32_t k = 0; k < n && k < 8; ++k) {
        Base b;
        R(a_intfc, b.inst), R(a_intfc, b.slot), R(a_intfc, b.type), R(a_intfc, b.theme), R(a_intfc, b.stage);
        R(a_intfc, b.ws), R(a_intfc, b.center), R(a_intfc, b.heading), R(a_intfc, b.zOrigin), R(a_intfc, b.hostRadius), R(a_intfc, b.stroke);
        RIds(a_intfc, b.host), RIds(a_intfc, b.flora), RIds(a_intfc, b.pieces);
        R(a_intfc, b.chest);
        for (std::size_t j = 0; j < kBedSlots; ++j) {
            R(a_intfc, b.bed[j]), R(a_intfc, b.bedWanted[j]);
            b.bed[j] = Fix(a_intfc, b.bed[j]);
        }
        for (auto& id : b.resident) {
            R(a_intfc, id);
            id = Fix(a_intfc, id);
        }
        R(a_intfc, b.fedDay);
        if (a_version >= 9) {
            R(a_intfc, b.bedStyle), R(a_intfc, b.stageVar);
        }
        b.ws = Fix(a_intfc, b.ws);
        b.chest = Fix(a_intfc, b.chest);
        if (b.stroke) {  // 0.45.0: its ground stays out of any camp's area restore
            SkyBuild::Terrain::KeepFootprint(b.stroke, b.ws, b.center.x, b.center.y, b.hostRadius + 384.0f);
        }
        if (b.slot < 0 || b.slot >= BD::kSlots || b.type < 2 || b.type >= kTypes || std::ranges::any_of(g_bases, [&b](const Base& o) { return o.slot == b.slot; })) {
            logger::warn("Co-save: HWS1 base {} (slot {}, type {}) dropped", b.inst, b.slot, b.type);
            continue;
        }
        b.stage = std::min<std::uint8_t>(b.stage, static_cast<std::uint8_t>(kLastStage));
        b.theme = std::min<std::uint8_t>(b.theme, 2);
        g_bases.push_back(std::move(b));
    }
    logger::info("Co-save: HWS1 {} permanent base(s)", g_bases.size());
}
void BaseRevert()
{
    for (auto& b : g_bases) {
        UntieLocation(b);
    }
    g_bases.clear();
    g_baseJobs.clear();
    g_spotBase = -1;
}
void BaseGameReady()
{
    for (auto& b : g_bases) {
        b.verify = true;
        b.nav = false;
        b.told = false;
        b.building = false;
        b.ties.clear();
        b.tieMissLogged = 0;
    }
    g_baseJobs.clear();
    g_spotBase = -1;
    for (const auto& b : g_bases) {
        if (auto* in = FindInst(b.inst); in && in->mode != kModePermanent) {
            logger::warn("Sites: '{}' has a base record but was temporary; it is permanent again", in->name);
            in->mode = kModePermanent;
        } else if (!in) {
            logger::warn("Bases: base in slot {} has no site instance {}", b.slot, b.inst);
        }
    }
    // instances marked permanent without a base (a save edited by hand, a failed load) become temporary again
    for (auto& in : g_inst) {
        if (in.mode == kModePermanent && !BaseOfInst(in.id)) {
            logger::warn("Sites: '{}' was permanent without a base record; it is temporary again", in.name);
            in.mode = 0;
        }
    }
}
std::string BaseKindText(std::uint32_t a_inst)
{
    const auto* b = BaseOfInst(a_inst);
    return b ? std::format("permanent base: the {}, {} style", BD::kStageName[b->stage], BD::kThemeName[b->theme]) : std::string("permanent base");
}
std::string BasesTextImpl()
{
    std::string out;
    for (const auto& b : g_bases) {
        out += std::format("{}{} (slot {}): {} {}, rank {}, {} host + {} pieces, beds {}/{}/{}, residents {}, at ({:.0f}, {:.0f}), {} cell tie(s)", out.empty() ? "" : "\n",
            BaseName(b), b.slot + 1, BD::kStageName[b.stage], BD::kThemeName[b.theme], Roman(RankNow(SiteOfBase(b))), b.host.size(), b.pieces.size(),
            b.bedWanted[0], BedsOf(b, 1, 7), BedsOf(b, 7, 10), ResidentCount(b), b.center.x, b.center.y, b.ties.size());
    }
    return out.empty() ? std::string("No permanent bases.") : out;
}

// ---- 0.22.0 #6 portal stones (lair-specialization §13) ----
// Every standing rank V site (a permanent base, or the standing instance of its type) gets a portal stone: the plugin's
// HW_PortalStone, placed as a persistent reference with an invisible arrival mark (an XMarkerHeading) in front of it.
// Touching a stone the first time links it; a linked stone lists the other linked stones that stand right now and
// sends you to one (player MoveTo the mark), then the network rests for fPortalCooldownHours game hours.
struct Portal
{
    std::uint32_t inst{ 0 };
    RE::FormID    stone{ 0 };
    RE::FormID    mark{ 0 };
    bool          linked{ false };
    RE::FormID    ws{ 0 };  // where the stone stands (not saved: the refs carry it)
    RE::NiPoint3  at{};
};
std::vector<Portal> g_portals;
float               g_portalReadyAt{ 0.0f };  // game hours
clock::time_point   g_portalSlow{};

bool    PortalsOn() { return Settings::Get().portalStones && InstOn(); }
Portal* PortalOf(std::uint32_t a_inst)
{
    for (auto& p : g_portals) {
        if (p.inst == a_inst) {
            return &p;
        }
    }
    return nullptr;
}
RE::FormID PortalStoneOf(std::uint32_t a_inst)
{
    const auto* p = PortalOf(a_inst);
    return p ? p->stone : 0;
}
std::int32_t InstRank(const Inst& in)
{
    if (g_active[in.type] == in.id && kTypeSite[in.type] >= 0) {
        return RankNow(static_cast<std::size_t>(kTypeSite[in.type]));
    }
    return RankOf(InstPoints(in));
}
struct PortalSpot
{
    RE::FormID         ws{ 0 };
    RE::NiPoint3       pos{};
    RE::NiPoint3       centre{};
    float              yaw{ 0.0f };
    RE::TESObjectREFR* anchor{ nullptr };  // a loaded reference to place from
};
// Where a site's stone stands now; false while the site is not standing (or is not a portal site).
bool PortalSpotOf(const Inst& a_in, PortalSpot& a_out)
{
    if (a_in.type < 2 || a_in.type >= kTypes || kTypeSite[a_in.type] < 0 || InstRank(a_in) < 5) {
        return false;  // the neutral camp and the Hunter's Camp have no ledger site; rank V only
    }
    if (const auto* b = BaseOfInst(a_in.id)) {
        const auto& p = BD::kPortalPiece;
        a_out.ws = b->ws;
        a_out.centre = b->center;
        a_out.pos = Local(b->center, b->heading, p.x, p.y);
        a_out.yaw = b->heading + p.yaw * std::numbers::pi_v<float> / 180.0f;
        a_out.anchor = AnchorOf(*b);
        float h = b->zOrigin;
        GroundAt(a_out.pos.x, a_out.pos.y, b->center.z, h);
        a_out.pos.z = h;
        return a_out.anchor != nullptr;
    }
    if (g_active[a_in.type] != a_in.id) {
        return false;
    }
    Frame f;
    if (!TempHostFrame(kSites[kTypeSite[a_in.type]], f)) {
        return false;
    }
    const float r = std::max(BD::kPortalTempRMin, f.radius + BD::kPortalTempExtra);
    const float th = BD::kPortalTempTheta * std::numbers::pi_v<float> / 180.0f;
    a_out.ws = f.worldspace;
    a_out.centre = f.center;
    a_out.pos = Local(f.center, f.heading, r * std::cos(th), r * std::sin(th));
    a_out.yaw = f.heading + (90.0f - BD::kPortalTempTheta + 180.0f) * std::numbers::pi_v<float> / 180.0f;  // facing the site
    a_out.anchor = f.anchor;
    float h = f.zOrigin;
    GroundAt(a_out.pos.x, a_out.pos.y, f.center.z, h);
    a_out.pos.z = h;
    return true;
}
void PortalTakeDown(Portal& p)
{
    if (p.stone || p.mark) {
        logger::info("Portals: stone of site {} taken down", p.inst);
    }
    Unplace(p.stone);
    Unplace(p.mark);
}
void PortalPlace(Portal& p, const PortalSpot& s)
{
    auto* stoneBase = Bound(Form{ kPlugin, BD::kPortalStone });
    auto* markBase = RE::TESForm::LookupByID<RE::TESBoundObject>(BD::kPortalMarkBase);
    if (!stoneBase || !markBase || !s.anchor) {
        return;
    }
    auto stone = s.anchor->PlaceObjectAtMe(stoneBase, true);  // persistent: the destination must exist while its cell is unloaded
    auto mark = s.anchor->PlaceObjectAtMe(markBase, true);
    if (!stone || !mark) {
        if (stone) {
            auto id = stone->GetFormID();
            Unplace(id);
        }
        if (mark) {
            auto id = mark->GetFormID();
            Unplace(id);
        }
        return;
    }
    stone->SetPosition(s.pos);
    stone->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, s.yaw });
    // the mark: toward the site's centre, facing it
    const float dx = s.centre.x - s.pos.x, dy = s.centre.y - s.pos.y, d = std::max(1.0f, std::hypot(dx, dy));
    RE::NiPoint3 m{ s.pos.x + dx / d * BD::kPortalMarkOut, s.pos.y + dy / d * BD::kPortalMarkOut, s.pos.z };
    float        h = s.pos.z;
    GroundAt(m.x, m.y, s.pos.z, h);
    m.z = h + 8.0f;
    mark->SetPosition(m);
    mark->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, std::atan2(dx, dy) });
    p.stone = stone->GetFormID();
    p.mark = mark->GetFormID();
    p.ws = s.ws;
    p.at = s.pos;
    const auto* in = FindInst(p.inst);
    logger::info("Portals: stone {:08X} (mark {:08X}) at '{}' ({:.0f}, {:.0f})", p.stone, p.mark, in ? in->name : "?", s.pos.x, s.pos.y);
}
// Keeps a stone at every standing rank V site you are near, takes down the stones of sites that are gone or moved.
void PortalTick(RE::PlayerCharacter* a_player)
{
    const auto now = clock::now();
    if (now - g_portalSlow < 2s) {
        return;
    }
    g_portalSlow = now;
    std::erase_if(g_portals, [](Portal& p) {
        if (!FindInst(p.inst)) {
            PortalTakeDown(p);
            return true;
        }
        return false;
    });
    auto* pws = a_player->GetWorldspace();
    for (const auto& in : g_inst) {
        PortalSpot s;
        const bool stands = PortalsOn() && PortalSpotOf(in, s);
        auto*      p = PortalOf(in.id);
        if (!stands) {
            if (p && (p->stone || p->mark) && (!PortalsOn() || !BaseOfInst(in.id) || InstRank(in) < 5)) {
                // a base's stone stays while it is rank V; a temporary site's goes with the site
                PortalTakeDown(*p);
            }
            continue;
        }
        if (!p) {
            g_portals.push_back(Portal{ in.id });
            p = &g_portals.back();
        }
        if (p->stone && (!Ref(p->stone) || !Ref(p->mark))) {
            PortalTakeDown(*p);  // lost (a mod cleaned it up): placed again below
        }
        if (p->stone && p->ws == s.ws && Dist2D(p->at, s.pos) < 200.0f) {
            continue;
        }
        if (p->stone) {
            PortalTakeDown(*p);  // the site moved
        }
        // place only near the spot (the anchor's cell is loaded)
        auto* cell = s.anchor ? s.anchor->GetParentCell() : nullptr;  // (a marker anchor has no 3D: its cell must be attached)
        if (pws && pws->GetFormID() == s.ws && Dist2D(a_player->GetPosition(), s.pos) < 6000.0f && cell && cell->IsAttached()) {
            PortalPlace(*p, s);
        }
    }
}
void PortalTravel(std::uint32_t a_from, std::uint32_t a_to)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    auto* dst = PortalOf(a_to);
    auto* mark = dst ? Ref(dst->mark) : nullptr;
    const auto* in = FindInst(a_to);
    if (!player || !mark || !in) {
        Message("That stone is silent now.");
        return;
    }
    if (player->IsInCombat()) {
        Message("The stone won't open while you are fighting.");
        return;
    }
    g_portalReadyAt = HoursNow() + Settings::Get().portalCooldownHours;
    logger::info("Portals: travel from site {} to '{}' (mark {:08X}); ready again at hour {:.1f}", a_from, in->name, dst->mark, g_portalReadyAt);
    Notify(std::format("The stone carries you to {}.", in->name));
    player->MoveTo(mark);
}
void OpenPortal(std::uint32_t a_from, std::size_t a_page)
{
    std::vector<std::uint32_t> dests;
    for (const auto& p : g_portals) {
        if (p.inst != a_from && p.linked && Ref(p.stone) && Ref(p.mark)) {
            dests.push_back(p.inst);
        }
    }
    const auto* here = FindInst(a_from);
    if (dests.empty()) {
        Message(std::format("The stone of {} is linked. No other linked stone stands right now: touch the stone of another rank V site to join it.",
            here ? here->name : "this site"));
        return;
    }
    const float wait = g_portalReadyAt - HoursNow();
    if (wait > 0.0f) {
        Message(std::format("The stones are resting: about {:.0f} more hour{}.", std::ceil(wait), std::ceil(wait) == 1.0f ? "" : "s"));
        return;
    }
    constexpr std::size_t kPer = 4;
    const auto            first = std::min(a_page * kPer, dests.size());
    g_acts.clear();
    std::vector<std::string> labels;
    for (auto k = first; k < std::min(first + kPer, dests.size()); ++k) {
        const auto id = dests[k];
        const auto* in = FindInst(id);
        labels.push_back(std::format("{} ({})", in ? in->name : "?", in ? TypeName(in->type) : "?"));
        g_acts.push_back([a_from, id] { PortalTravel(a_from, id); });
    }
    if (dests.size() > kPer) {
        const auto nextPage = first + kPer < dests.size() ? a_page + 1 : 0;
        labels.emplace_back("More");
        g_acts.push_back([a_from, nextPage] { OpenPortal(a_from, nextPage); });
    }
    labels.emplace_back("Stay");
    g_acts.push_back([] {});
    ShowButtons(std::format("Portal stone of {}. Where to? (the stones then rest {:.0f} hours)", here ? here->name : "this site", Settings::Get().portalCooldownHours),
        labels);
}
bool PortalActivated(RE::FormID a_ref)
{
    for (auto& p : g_portals) {
        if (p.stone != a_ref || !a_ref) {
            continue;
        }
        if (!PortalsOn()) {
            Message("The stone is quiet (portal stones are off).");
            return true;
        }
        if (!p.linked) {
            p.linked = true;
            const auto* in = FindInst(p.inst);
            Notify(std::format("The stone of {} hums: it is linked.", in ? in->name : "this site"));
            logger::info("Portals: site {} linked", p.inst);
        }
        OpenPortal(p.inst, 0);
        return true;
    }
    return false;
}
// co-save (HWS1 v7)
void PortalSave(SKSE::SerializationInterface* a_intfc)
{
    W(a_intfc, static_cast<std::uint32_t>(g_portals.size()));
    for (const auto& p : g_portals) {
        const std::uint8_t linked = p.linked;
        W(a_intfc, p.inst), W(a_intfc, p.stone), W(a_intfc, p.mark), W(a_intfc, linked), W(a_intfc, p.ws), W(a_intfc, p.at);
    }
    W(a_intfc, g_portalReadyAt);
}
void PortalLoad(SKSE::SerializationInterface* a_intfc)
{
    std::uint32_t n = 0;
    R(a_intfc, n);
    g_portals.clear();
    for (std::uint32_t k = 0; k < n && k < 64; ++k) {
        Portal        p;
        std::uint8_t  linked = 0;
        R(a_intfc, p.inst), R(a_intfc, p.stone), R(a_intfc, p.mark), R(a_intfc, linked), R(a_intfc, p.ws), R(a_intfc, p.at);
        p.linked = linked != 0;
        p.stone = Fix(a_intfc, p.stone);
        p.mark = Fix(a_intfc, p.mark);
        p.ws = Fix(a_intfc, p.ws);
        g_portals.push_back(p);
    }
    R(a_intfc, g_portalReadyAt);
    logger::info("Co-save: HWS1 {} portal stone record(s), ready at hour {:.1f}", g_portals.size(), g_portalReadyAt);
}
void PortalRevert()
{
    g_portals.clear();
    g_portalReadyAt = 0.0f;
}
std::string PortalsText()
{
    std::string out;
    for (const auto& p : g_portals) {
        const auto* in = FindInst(p.inst);
        out += std::format("{}{}: stone {:08X}, mark {:08X}, {}", out.empty() ? "" : "\n", in ? in->name : "?", p.stone, p.mark, p.linked ? "linked" : "not linked");
    }
    const float wait = g_portalReadyAt - HoursNow();
    out += std::format("{}Portal stones {}; ready {}", out.empty() ? "" : "\n", PortalsOn() ? "on" : "off", wait > 0.0f ? std::format("in {:.1f} h", wait) : std::string("now"));
    return out;
}
