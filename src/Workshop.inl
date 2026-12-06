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


// 0.35.0 the workshop, Fallout 4 style (docs/plans/fo4-workshop-spec.md; a clean-room re-implementation of the
// behaviour, nothing taken from Fallout 4). Hold V inside your camp or base (or E on a Builder Workbench): a three-row
// menu across the top (folders, categories, pieces with their materials and stored copies), the carried piece green or
// red, E on one of your pieces moves it, R stores it, X then E scraps it for its full materials, T opens the workbench
// storage. Materials come from the workbench storage first (one persistent chest, HW_WorkshopStorageRef, shared by all
// your workbenches like Fallout 4's supply lines), then your pack. Nothing is placed outside the build circle
// (Sites::BuildAreaAt). Included in Arrange.cpp's private namespace after BuildKits.inl.
constexpr RE::FormID kWsStorageRef = 0x809;

struct WsState
{
    bool              active{ false };
    Sites::BuildArea  area{};
    int               folder{ 0 }, cat{ 0 }, item{ 0 }, level{ 0 };
    RE::FormID        hover{ 0 };
    RE::FormID        scrapAsk{ 0 };
    clock::time_point scrapAt{};
    std::uint16_t     payPiece{ 0xFFFF };
    RE::FormID        payRef{ 0 };
    bool              outside{ false };
    clock::time_point outsideAt{};
    bool              wasFirst{ false };
    clock::time_point last{}, viewAt{}, transferAt{};
    bool              transfer{ false };
    std::string       prompt;
    clock::time_point promptUntil{};
};
WsState                 g_ws;
std::atomic<bool>       g_wsActive{ false };
std::atomic<bool>       g_wsEnterSent{ false };
std::atomic<int>        g_wsRot{ 0 };
Sites::BuildArea        g_area{};  // the build circle you stand in (refreshed every 0.5 s; placement checks read it)
bool                    g_areaOk{ false };
clock::time_point       g_areaAt{}, g_areaSeen{};
bool                    g_wsCampUp{ false };
clock::time_point       g_wsRedeployAt{};
std::mutex              g_wsViewLock;
WorkshopView            g_wsView;

RE::TESObjectREFR* WsStorage()
{
    auto* dh = RE::TESDataHandler::GetSingleton();
    const auto id = dh ? dh->LookupFormID(kWsStorageRef, "Renzo-Hearthward.esp") : 0;
    return id ? Ref(id) : nullptr;
}
const Sites::BuildArea* AreaFor()
{
    return Settings::Get().workshop && g_areaOk && clock::now() - g_areaSeen < 10s ? &g_area : nullptr;
}
RE::TESBoundObject* Mat(std::uint32_t a_id)
{
    auto* dh = RE::TESDataHandler::GetSingleton();
    return dh ? dh->LookupForm<RE::TESBoundObject>(a_id, "Skyrim.esm") : nullptr;
}
std::int32_t CountIn(RE::TESObjectREFR* a_ref, RE::TESBoundObject* a_m)
{
    if (!a_ref || !a_m) {
        return 0;
    }
    const auto c = a_ref->GetInventoryCounts([a_m](RE::TESBoundObject& a_o) { return &a_o == a_m; });
    const auto it = c.find(a_m);
    return it != c.end() ? it->second : 0;
}
std::int32_t HaveMat(RE::TESBoundObject* a_m)
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    return CountIn(WsStorage(), a_m) + (Settings::Get().workshopUsePack ? CountIn(p, a_m) : 0);
}
bool Affords(std::uint16_t a_piece)
{
    if (Debug().freeCost || a_piece >= Catalog::kPieces.size()) {
        return true;
    }
    for (const auto& c : Catalog::kPieces[a_piece].cost) {
        if (c.id && c.n && HaveMat(Mat(c.id)) < c.n) {
            return false;
        }
    }
    return true;
}
void Pay(std::uint16_t a_piece)
{
    if (Debug().freeCost || a_piece >= Catalog::kPieces.size()) {
        return;
    }
    auto* p = RE::PlayerCharacter::GetSingleton();
    auto* s = WsStorage();
    for (const auto& c : Catalog::kPieces[a_piece].cost) {
        auto* m = Mat(c.id);
        if (!c.id || !c.n || !m) {
            continue;
        }
        std::int32_t left = c.n;
        const auto   fromS = std::min(left, CountIn(s, m));
        if (fromS > 0) {
            s->RemoveItem(m, fromS, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
            left -= fromS;
        }
        if (left > 0 && p) {
            p->RemoveItem(m, std::min(left, CountIn(p, m)), RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        }
    }
}
std::int32_t Refund(std::uint16_t a_piece)
{
    if (a_piece >= Catalog::kPieces.size()) {
        return 0;
    }
    RE::TESObjectREFR* to = WsStorage();
    if (!to) {
        to = RE::PlayerCharacter::GetSingleton();
    }
    std::int32_t n = 0;
    for (const auto& c : Catalog::kPieces[a_piece].cost) {
        if (auto* m = c.id && c.n ? Mat(c.id) : nullptr; m && to) {
            to->AddObjectToContainer(m, nullptr, c.n, nullptr);
            n += c.n;
        }
    }
    return n;
}
std::string LockOf(std::uint16_t a_piece)
{
    const auto& p = Catalog::kPieces[a_piece];
    const auto  rank = Catalog::kCats[p.cat].rank;
    if (!Debug().freeRank && rank > Sites::CampRankNow()) {
        return std::format("camp rank {}", rank);
    }
    if (a_piece < kKitAttune.size() && kKitAttune[a_piece]) {
        auto* g = KitGlob(kKitAttune[a_piece]);
        if (g && g->value < 1.0f) {
            return "attune your camp to its school first";
        }
    }
    return {};
}
std::uint16_t StoredOf(std::uint16_t a_piece)
{
    return static_cast<std::uint16_t>(std::ranges::count_if(g_stash, [&](const Stashed& s) { return s.piece == a_piece; }));
}
// the menu rows: categories that have pieces in the folder, pieces of the folder and category
std::vector<int> WsCats(int a_folder)
{
    std::vector<int> out;
    for (std::size_t c = 0; c < Catalog::kCats.size(); ++c) {
        for (std::size_t i = 0; i < Catalog::kPieces.size() && i < kKitFolderOf.size(); ++i) {
            if (kKitFolderOf[i] == a_folder && Catalog::kPieces[i].cat == c) {
                out.push_back(static_cast<int>(c));
                break;
            }
        }
    }
    return out;
}
std::vector<std::uint16_t> WsTiles(int a_folder, int a_cat)
{
    std::vector<std::uint16_t> out;
    for (std::size_t i = 0; i < Catalog::kPieces.size() && i < kKitFolderOf.size(); ++i) {
        if (kKitFolderOf[i] == a_folder && Catalog::kPieces[i].cat == a_cat) {
            out.push_back(static_cast<std::uint16_t>(i));
        }
    }
    return out;
}
void WsClamp()
{
    const int nf = static_cast<int>(kKitFolders.size());
    g_ws.folder = (g_ws.folder % nf + nf) % nf;
    const auto cats = WsCats(g_ws.folder);
    if (cats.empty()) {
        g_ws.cat = 0, g_ws.item = 0;
        return;
    }
    g_ws.cat = std::clamp(g_ws.cat, 0, static_cast<int>(cats.size()) - 1);
    const auto tiles = WsTiles(g_ws.folder, cats[g_ws.cat]);
    g_ws.item = tiles.empty() ? 0 : std::clamp(g_ws.item, 0, static_cast<int>(tiles.size()) - 1);
}
void WsSay(std::string a_text, std::chrono::milliseconds a_for = 4s)
{
    g_ws.prompt = std::move(a_text);
    g_ws.promptUntil = clock::now() + a_for;
}
void HoverOff()
{
    if (g_ws.hover) {
        StopShader(Ref(g_ws.hover), FitShader(1));
        g_ws.hover = 0;
    }
}
void SettlePay();
void WsExit(const char* a_why)
{
    if (!g_ws.active) {
        return;
    }
    if (g_holding) {
        SetDown(true);  // the carried piece goes back (a fresh one into the stash, unpaid)
    }
    SettlePay();
    HoverOff();
    g_ws.active = false;
    g_wsActive = false;
    g_wsRot = 0;
    if (g_ws.wasFirst) {
        if (auto* cam = RE::PlayerCamera::GetSingleton()) {
            cam->ForceFirstPerson();
        }
        g_ws.wasFirst = false;
    }
    Sounds::Play(Sounds::Cue::MenuClose);
    logger::info("Workshop: closed ({})", a_why);
    if (*a_why) {
        Notify(std::format("Workshop closed: {}.", a_why));
    }
    std::scoped_lock l(g_wsViewLock);
    g_wsView = {};
}
bool WsEnter(RE::PlayerCharacter* a_p)
{
    if (!Settings::Get().workshop || g_ws.active || !a_p) {
        return false;
    }
    auto* ws = a_p->GetWorldspace();
    Sites::BuildArea a;
    if (a_p->IsInCombat()) {
        Notify("Not while you fight.");
        return false;
    }
    if (!Sites::BuildAreaAt(a_p->GetPosition(), ws ? ws->GetFormID() : 0, a)) {
        Notify("The workshop opens inside your camp or base (its build circle).");
        Sounds::Play(Sounds::Cue::Fail);
        return false;
    }
    if (g_holding) {
        SetDown(true);
    }
    g_ws.active = true;
    g_wsActive = true;
    g_ws.area = a;
    g_ws.outside = false;
    g_ws.level = std::min(g_ws.level, 2);
    g_area = a, g_areaOk = true, g_areaSeen = clock::now();
    WsClamp();
    if (Settings::Get().workshopThirdPerson) {
        if (auto* cam = RE::PlayerCamera::GetSingleton(); cam && cam->IsInFirstPerson()) {
            cam->ForceThirdPerson();
            g_ws.wasFirst = true;
        }
    }
    Sounds::Play(Sounds::Cue::MenuOpen);
    logger::info("Workshop: open at {} (circle {:.0f} m)", a.name, a.radius / Settings::kUnitsPerMeter);
    WsSay(std::format("Workshop: {}. Build circle {:.0f} m.", a.name, a.radius / Settings::kUnitsPerMeter));
    return true;
}
// a fresh piece is paid when it is set down; cancelled, it leaves the stash again (it was never paid for)
void SettlePay()
{
    if (!g_ws.payRef || (g_holding && g_held.ref == g_ws.payRef)) {
        return;
    }
    const auto it = g_free.find(g_ws.payRef);
    if (it != g_free.end() && it->second.placed) {
        Pay(g_ws.payPiece);
        Sounds::Play(Sounds::Cue::Craft);
        logger::info("Workshop: built {} (materials taken)", LabelOf(g_ws.payPiece, 0));
    } else {
        TakeFromStash(g_ws.payPiece);
        logger::info("Workshop: {} cancelled (not paid)", LabelOf(g_ws.payPiece, 0));
    }
    g_ws.payRef = 0;
    g_ws.payPiece = 0xFFFF;
}
void WsBuild(std::uint16_t a_piece)
{
    if (g_holding || a_piece >= Catalog::kPieces.size()) {
        return;
    }
    const auto label = LabelOf(a_piece, 0);
    if (const auto why = LockOf(a_piece); !why.empty()) {
        WsSay(std::format("{}: needs {}.", label, why));
        Sounds::Play(Sounds::Cue::Fail);
        return;
    }
    if (StoredOf(a_piece) > 0) {  // a stored copy first: it costs nothing
        PlaceFromStash(a_piece);
        return;
    }
    if (!Affords(a_piece)) {
        WsSay(std::format("Not enough materials for the {} (workbench storage{}).", label, Settings::Get().workshopUsePack ? " and your pack" : ""));
        Sounds::Play(Sounds::Cue::Fail);
        return;
    }
    AddToStash(a_piece);
    if (!PlaceFromStash(a_piece)) {
        TakeFromStash(a_piece);
        return;
    }
    g_ws.payPiece = a_piece;
    g_ws.payRef = g_held.ref;
}
void WsStore(RE::FormID a_id)
{
    auto* r = Ref(a_id);
    if (!r) {
        return;
    }
    if (IsBench(r)) {
        WsSay("The workbench stays: it is the workshop (E moves it).");
        return;
    }
    if (const auto it = g_free.find(a_id); it != g_free.end()) {
        const auto label = LabelOf(it->second.piece, it->second.form);
        HoverOff();
        g_emptyTo = WsStorage();
        ToStash(a_id, nullptr, true);
        g_emptyTo = nullptr;
        Sounds::Play(Sounds::Cue::Store);
        WsSay(std::format("The {} is stored (build it again for free).", label));
        return;
    }
    WsSay("That piece is part of the camp's own layout: it packs up with the camp (E moves it).");
}
void WsScrap(RE::FormID a_id)
{
    auto* r = Ref(a_id);
    const auto it = g_free.find(a_id);
    if (!r || it == g_free.end()) {
        WsSay("Only pieces you built can be scrapped.");
        return;
    }
    if (IsBench(r)) {
        WsSay("The workbench cannot be scrapped: it is the workshop.");
        return;
    }
    const auto piece = it->second.piece;
    const auto label = LabelOf(piece, it->second.form);
    HoverOff();
    const auto before = g_stash.size();
    g_emptyTo = WsStorage();
    ToStash(a_id, nullptr, true);
    g_emptyTo = nullptr;
    if (g_stash.size() > before) {
        g_stash.pop_back();  // scrapped, not stored
    }
    const auto n = Refund(piece);
    Sounds::Play(Sounds::Cue::Scrap);
    WsSay(n > 0 ? std::format("The {} is scrapped: {} material{} back in the workbench storage.", label, n, n == 1 ? "" : "s") : std::format("The {} is scrapped.", label));
    logger::info("Workshop: scrapped {} {:08X} ({} materials refunded)", label, a_id, n);
}
void WsTransfer(RE::PlayerCharacter* a_p)
{
    auto* s = WsStorage();
    if (!s) {
        WsSay("The workbench storage is missing (Renzo-Hearthward.esp older than 0.35.0).");
        return;
    }
    s->MoveTo(a_p);
    auto pos = a_p->GetPosition();
    pos.z -= 600.0f;  // out of sight under you; its contents never leave it
    s->SetPosition(pos);
    g_ws.transfer = true;
    g_ws.transferAt = clock::now();
}
bool WsAct(RE::PlayerCharacter* a_p, Act a_a)
{
    switch (a_a) {
    case Act::kWsEnter:
        WsEnter(a_p);
        return true;
    case Act::kWsExit:
        WsExit("");
        return true;
    default: break;
    }
    if (a_a < Act::kWsEnter) {
        return false;
    }
    if (!g_ws.active) {
        return true;
    }
    if (g_holding) {
        if (a_a == Act::kWsNearer) {
            g_held.dist = std::max(g_held.dist - 20.0f, 60.0f);
        } else if (a_a == Act::kWsFarther) {
            g_held.dist = std::min(g_held.dist + 20.0f, 800.0f);
        }
        return true;
    }
    const auto cats = WsCats(g_ws.folder);
    const auto tiles = cats.empty() ? std::vector<std::uint16_t>{} : WsTiles(g_ws.folder, cats[std::clamp(g_ws.cat, 0, static_cast<int>(cats.size()) - 1)]);
    const auto step = [&](int a_d) {
        if (g_ws.level == 0) {
            g_ws.folder += a_d, g_ws.cat = 0, g_ws.item = 0;
        } else if (g_ws.level == 1) {
            g_ws.cat = cats.empty() ? 0 : (g_ws.cat + a_d + static_cast<int>(cats.size())) % static_cast<int>(cats.size());
            g_ws.item = 0;
        } else {
            g_ws.item = tiles.empty() ? 0 : (g_ws.item + a_d + static_cast<int>(tiles.size())) % static_cast<int>(tiles.size());
        }
        WsClamp();
    };
    switch (a_a) {
    case Act::kWsLeft: step(-1); break;
    case Act::kWsRight: step(1); break;
    case Act::kWsUp: g_ws.level = std::max(0, g_ws.level - 1); break;
    case Act::kWsDown: g_ws.level = std::min(2, g_ws.level + 1); break;
    case Act::kWsBack:
        if (g_ws.scrapAsk) {
            g_ws.scrapAsk = 0;
            WsSay("Kept.", 1500ms);
        } else if (g_ws.level > 0) {
            --g_ws.level;
        } else {
            WsExit("");
        }
        break;
    case Act::kWsSelect:
        if (g_ws.scrapAsk && clock::now() - g_ws.scrapAt < 6s) {
            const auto id = std::exchange(g_ws.scrapAsk, 0);
            WsScrap(id);
        } else if (g_ws.hover) {
            const auto id = g_ws.hover;
            HoverOff();
            if (auto* r = Ref(id)) {
                Hold(a_p, r);  // Move
            }
        } else if (g_ws.level < 2) {
            ++g_ws.level;
        } else if (!tiles.empty()) {
            WsBuild(tiles[std::clamp(g_ws.item, 0, static_cast<int>(tiles.size()) - 1)]);
        }
        break;
    case Act::kWsStore:
        if (g_ws.hover) {
            WsStore(g_ws.hover);
        }
        break;
    case Act::kWsScrap:
        if (g_ws.hover) {
            g_ws.scrapAsk = g_ws.hover;
            g_ws.scrapAt = clock::now();
            auto* r = Ref(g_ws.hover);
            auto* b = r ? r->GetBaseObject() : nullptr;
            WsSay(std::format("Scrap the {}? E: scrap (materials back), Tab: keep.", b && *b->GetName() ? b->GetName() : "piece"), 6s);
        }
        break;
    case Act::kWsTransfer: WsTransfer(a_p); break;
    default: break;
    }
    return true;
}
// input (the dispatch hook, before the game sees it): -1 not ours, 0 pass, 1 eat
int WsEat(RE::ButtonEvent* a_b, std::uint32_t a_code, bool a_mouse)
{
    const auto& st = Settings::Get();
    if (!st.workshop) {
        return -1;
    }
    const bool active = g_wsActive;
    if (!a_mouse && st.workshopKey > 0 && a_code == static_cast<std::uint32_t>(st.workshopKey)) {
        if (!active) {
            if (a_b->IsPressed() && a_b->HeldDuration() >= st.workshopHold && !g_wsEnterSent.exchange(true)) {
                PushAct(Act::kWsEnter);
            }
            if (!a_b->IsPressed()) {
                g_wsEnterSent = false;
            }
            return -1;  // the key passes outside the workshop (other mods may use it)
        }
        if (a_b->IsUp()) {
            if (!g_wsEnterSent && a_b->HeldDuration() < 0.4f) {
                PushAct(Act::kWsExit);  // a tap leaves
            }
            g_wsEnterSent = false;
        }
        return 1;
    }
    if (!active) {
        return -1;
    }
    if (a_mouse) {
        if (a_code == 8 || a_code == 9) {  // the wheel: nearer/farther while carrying, along the row otherwise
            if (g_holding && (Down(0x12) || Down(0x11))) {
                return -1;  // Alt+wheel height, Ctrl+wheel as before (the arrange wheel)
            }
            if (a_b->IsPressed()) {
                PushAct(g_holding ? (a_code == 8 ? Act::kWsFarther : Act::kWsNearer) : (a_code == 8 ? Act::kWsLeft : Act::kWsRight));
            }
            return 1;
        }
        if (a_code == 0 || a_code == 1) {
            if (g_holding) {  // Fallout 4: hold a mouse button to turn the carried piece
                g_wsRot = a_b->IsPressed() ? (a_code == 0 ? 1 : -1) : 0;
            } else if (a_b->IsDown()) {
                PushAct(a_code == 0 ? Act::kWsSelect : Act::kWsBack);
            }
            return 1;
        }
        return -1;
    }
    if (g_holding) {
        return -1;  // the carried piece's own keys (E places, Tab cancels)
    }
    auto* ue = RE::UserEvents::GetSingleton();
    std::optional<Act> act;
    if (ue && a_b->QUserEvent() == ue->activate) {
        act = Act::kWsSelect;
    } else {
        switch (a_code) {
        case 0x1C:
        case 0x9C: act = Act::kWsSelect; break;
        case 0x0F: act = Act::kWsBack; break;
        case 0x01: act = Act::kWsExit; break;
        case 0xCB: act = Act::kWsLeft; break;
        case 0xCD: act = Act::kWsRight; break;
        case 0xC8: act = Act::kWsUp; break;
        case 0xD0: act = Act::kWsDown; break;
        case 0x13: act = Act::kWsStore; break;
        case 0x2D: act = Act::kWsScrap; break;
        case 0x14: act = Act::kWsTransfer; break;
        default: break;
        }
    }
    if (act) {
        if (a_b->IsDown()) {
            PushAct(*act);
        }
        return a_b->IsPressed() ? 1 : 0;
    }
    return a_b->IsPressed() && IsGameAction(a_b) ? 1 : -1;
}
void WsView(RE::PlayerCharacter* a_p);
// every frame (main thread): the circle, the leave timer, turning, the aimed piece, paying, redeploying
void WsTick(RE::PlayerCharacter* a_p, bool a_blocked)
{
    const auto  now = clock::now();
    const auto& st = Settings::Get();
    const float dt = g_ws.last == clock::time_point{} ? 0.0f : std::min(0.1f, std::chrono::duration<float>(now - g_ws.last).count());
    g_ws.last = now;
    if (now >= g_areaAt) {
        g_areaAt = now + 500ms;
        auto*            ws = a_p->GetWorldspace();
        Sites::BuildArea a;
        if (Sites::BuildAreaAt(a_p->GetPosition(), ws ? ws->GetFormID() : 0, a, 1500.0f)) {
            g_area = a, g_areaOk = true, g_areaSeen = now;
        } else if (now - g_areaSeen > 10s) {
            g_areaOk = false;
        }
        // 0.35.0 redeploy: the camp pitched again gets back every piece it had when it was packed
        const auto camp = OwnerId('C', "4");
        const auto f = g_frames.find(camp);
        const bool up = f != g_frames.end() && now - f->second.seen < 5s;
        if (up && !g_wsCampUp) {
            g_wsRedeployAt = now + 3s;
        }
        g_wsCampUp = up;
    }
    if (g_wsRedeployAt != clock::time_point{} && now >= g_wsRedeployAt && !g_holding) {
        g_wsRedeployAt = {};
        const auto camp = OwnerId('C', "4");
        if (st.workshopRedeploy && std::ranges::any_of(g_stash, [&](const Stashed& s) { return s.hasSpot && s.spot.owner == camp; })) {
            if (const auto n = PutBackRemembered(); n > 0) {
                Notify(std::format("Your camp is pitched as you left it: {} piece{} back in place.", n, n == 1 ? "" : "s"));
            }
        }
    }
    SettlePay();
    if (!g_ws.active) {
        return;
    }
    if (g_ws.transfer && (now - g_ws.transferAt > 400ms)) {
        g_ws.transfer = false;
        if (auto* s = WsStorage()) {
            s->ActivateRef(a_p, 0, nullptr, 1, false);
        }
    }
    if (a_blocked) {
        return;
    }
    if (a_p->IsInCombat() || a_p->IsDead()) {
        WsExit("you are in a fight");
        return;
    }
    auto*            ws = a_p->GetWorldspace();
    Sites::BuildArea a;
    if (Sites::BuildAreaAt(a_p->GetPosition(), ws ? ws->GetFormID() : 0, a)) {
        g_ws.area = a;
        g_ws.outside = false;
    } else if (!g_ws.outside) {
        g_ws.outside = true;
        g_ws.outsideAt = now;
        Sounds::Play(Sounds::Cue::Fail);
    } else if (std::chrono::duration<float>(now - g_ws.outsideAt).count() >= st.workshopLeaveSeconds) {
        WsExit("you left the build circle");
        return;
    }
    if (g_holding) {
        if (const int rot = g_wsRot; rot != 0) {
            const float rate = st.workshopTurnRate * (Down(0x10) ? 0.25f : 1.0f) * kPi / 180.0f;
            g_held.yawOff += static_cast<float>(rot) * rate * dt;
        }
    } else {
        g_wsRot = 0;
        auto* r = LookedAt();
        if (!r || !(g_free.contains(r->GetFormID()) || g_reg.contains(r->GetFormID()))) {
            r = AimedAt(a_p);
        }
        const RE::FormID id = r && !r->IsDisabled() ? r->GetFormID() : 0;
        if (id != g_ws.hover) {
            HoverOff();
            if (id) {
                if (auto* sh = FitShader(1)) {
                    r->ApplyEffectShader(sh, -1.0f);
                }
                g_ws.hover = id;
            }
        }
        if (g_ws.scrapAsk && (g_ws.scrapAsk != g_ws.hover || now - g_ws.scrapAt > 6s)) {
            g_ws.scrapAsk = 0;
        }
    }
    if (now >= g_ws.viewAt) {
        g_ws.viewAt = now + 150ms;
        WsView(a_p);
    }
}
void WsView(RE::PlayerCharacter* a_p)
{
    WorkshopView v;
    v.active = true;
    v.area = g_ws.area.name;
    v.radiusM = g_ws.area.radius / Settings::kUnitsPerMeter;
    v.distM = std::hypot(a_p->GetPositionX() - g_ws.area.center.x, a_p->GetPositionY() - g_ws.area.center.y) / Settings::kUnitsPerMeter;
    v.pieces = static_cast<std::uint32_t>(FreeRefsWithin(g_ws.area.center, g_ws.area.radius).size());
    // 0.35.1 the size bar (shown only, never refused): FO4 gives each settlement its own budget, roughly in step with the
    // size of its build area (FO4 data: WorkshopScript MaxDraws, 1000 for a ~4,400-unit area). Ours: pieces per metre.
    v.budget = static_cast<std::uint32_t>(std::max(1.0f, v.radiusM * Settings::Get().workshopBudgetPerM));
    v.level = g_ws.level;
    for (const auto* f : kKitFolders) {
        v.folders.emplace_back(f);
    }
    v.folder = g_ws.folder;
    const auto cats = WsCats(g_ws.folder);
    for (const int c : cats) {
        v.cats.emplace_back(Catalog::kCats[c].name);
    }
    v.cat = g_ws.cat;
    v.item = g_ws.item;
    if (!cats.empty()) {
        std::unordered_map<std::uint32_t, std::int32_t> have;
        for (const auto i : WsTiles(g_ws.folder, cats[std::clamp(g_ws.cat, 0, static_cast<int>(cats.size()) - 1)])) {
            WorkshopTile t;
            t.label = LabelOf(i, 0);
            t.stored = StoredOf(i);
            t.lock = LockOf(i);
            t.locked = !t.lock.empty();
            t.desc = std::string(Catalog::DescOf(Catalog::kPieces[i]));
            t.afford = true;
            for (const auto& c : Catalog::kPieces[i].cost) {
                auto* m = c.id && c.n ? Mat(c.id) : nullptr;
                if (!m) {
                    continue;
                }
                if (!have.contains(c.id)) {
                    have[c.id] = HaveMat(m);
                }
                const auto h = have[c.id];
                t.cost.push_back(std::format("{} {} ({})", m->GetName(), c.n, h));
                if (h < c.n && !Debug().freeCost) {
                    t.afford = false;
                }
            }
            v.tiles.push_back(std::move(t));
        }
    }
    if (g_holding) {
        auto* r = Ref(g_held.ref);
        auto* b = r ? r->GetBaseObject() : nullptr;
        v.held = b && *b->GetName() ? b->GetName() : "piece";
        v.heldOk = !g_live.fitKnown || g_live.fit == LivePlace::Fit::kOk;
        v.heldWhy = v.heldOk ? std::string{} : std::string(LivePlace::FitText(g_live.fit)) + (g_live.fitWhy.empty() ? "" : " (" + g_live.fitWhy + ")");
    } else if (g_ws.hover) {
        auto* r = Ref(g_ws.hover);
        auto* b = r ? r->GetBaseObject() : nullptr;
        v.hover = b && *b->GetName() ? b->GetName() : "piece";
        v.hoverKeys = g_free.contains(g_ws.hover) ? (r && IsBench(r) ? "E move, T storage" : "E move, R store, X scrap") : "E move (part of the camp)";
    }
    if (g_ws.outside) {
        v.outside = std::format("Outside the build circle: back in {:.0f} s or the workshop closes.",
            std::max(0.0f, Settings::Get().workshopLeaveSeconds - std::chrono::duration<float>(clock::now() - g_ws.outsideAt).count()));
    }
    if (clock::now() < g_ws.promptUntil) {
        v.prompt = g_ws.prompt;
    }
    std::scoped_lock l(g_wsViewLock);
    g_wsView = std::move(v);
}
