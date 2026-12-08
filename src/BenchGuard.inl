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

// 0.40.2 (Alex's report, 2026-12-08 10:10 AM: after crafting at the camp's Builder Workbench the Tween menu, pause menu and Favorites would not open, and
// activating the bed opened the workbench's crafting list again): three defences and a diagnostic. Nothing here sends input or touches controls.
//  1. Bench exit guard: when a crafting menu closes (or Hearthward hides it after a camp craft) and the player is still occupying one of Hearthward's
//     benches kGrace seconds later, the engine's own furniture exit (Actor::StopInteractingQuick) takes them out. At most twice; logged.
//  2. Hold sanity: if the held piece no longer exists, the hold is released at once (it ate E, R, attack, Tab and Esc while "held").
//  3. Diagnostic: Esc, Tab or Q pressed with no menu open, and none opened or closed in the next 700 ms: one log line with the occupied furniture,
//     the hold state and the control flags (at most 30 a session, 15 s apart). If the player is in a Hearthward bench the guard acts at once.
HW::BenchGuard::State          g_bg;
HW::BenchGuard::Limiter        g_diagLimit;
std::atomic<std::int64_t>  g_diagAtMs{ 0 };      // steady-clock ms of the last Esc/Tab/Q press not yet judged (0: none)
std::atomic<std::uint32_t> g_diagCode{ 0 };
std::atomic<bool>          g_diagMenuAtPress{ false }, g_diagHeld{ false };
std::atomic<std::int64_t>  g_menuEventMs{ 0 };   // the last open/close of a menu that takes the keyboard
bool                       g_bgPrevCraft{ false };
int                        g_bgTry{ 0 };

std::int64_t NowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(clock::now().time_since_epoch()).count(); }
double       SecsOf(clock::time_point a_t) { return std::chrono::duration<double>(a_t.time_since_epoch()).count(); }

bool TrackedMenu(std::string_view a_name)
{
    static constexpr std::string_view kNames[] = { "Console", "Console Native UI Menu", "Dialogue Menu", "MessageBoxMenu", "InventoryMenu", "MagicMenu", "ContainerMenu", "BarterMenu",
        "GiftMenu", "FavoritesMenu", "MapMenu", "Journal Menu", "TweenMenu", "Sleep/Wait Menu", "LevelUp Menu", "StatsMenu", "Lockpicking Menu", "Book Menu", "Crafting Menu",
        "Training Menu", "RaceSex Menu", "Loading Menu", "Main Menu", "Credits Menu", "Mist Menu", "TutorialMenu" };
    return std::ranges::find(kNames, a_name) != std::end(kNames);
}

// the dispatch hook saw Esc, Tab or Q go down (main thread, cheap)
void KeyDiagNote(std::uint32_t a_code)
{
    g_diagMenuAtPress = BlockedBy() != nullptr;
    g_diagHeld = g_holding.load();
    g_diagCode = a_code;
    g_diagAtMs = NowMs();
}
// a crafting menu was hidden by Hearthward after a camp craft: leave the bench if the game does not
void BenchExitArm(const char* a_why, bool a_noGrace)
{
    const bool was = g_bg.armed;
    HW::BenchGuard::Arm(g_bg, SecsOf(clock::now()), a_noGrace);
    if (!was || a_noGrace) {
        logger::info("Bench guard: armed ({}{})", a_why, a_noGrace ? ", no wait" : "");
    }
}
class BenchMenuSink : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
{
public:
    static BenchMenuSink* Get()
    {
        static BenchMenuSink s;
        return &s;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_e, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
    {
        if (a_e && TrackedMenu(a_e->menuName.c_str())) {
            g_menuEventMs = NowMs();
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
void BenchGuardInstall()
{
    if (auto* ui = RE::UI::GetSingleton()) {
        ui->AddEventSink<RE::MenuOpenCloseEvent>(BenchMenuSink::Get());
    }
    logger::info("Bench guard: on (leaves a Hearthward bench {:.0f} s after its crafting menu closes if the game has not; held pieces that vanish are let go; Esc/Tab/Q that open nothing are logged)",
        HW::BenchGuard::kGrace);
}

// the held piece is gone (deleted, never loaded): let go, so Esc, Tab, E, R and attack are the game's again
void HoldSanity()
{
    if (!g_holding.load()) {
        return;
    }
    if (g_held.ref == 0 || !Ref(g_held.ref)) {
        logger::warn("Arrange: the held piece {:08X} no longer exists; hold released (keys back to the game)", g_held.ref);
        Release();
    }
}

std::string OccupiedText(RE::PlayerCharacter* a_p, bool& a_inBench)
{
    a_inBench = false;
    auto furn = a_p->GetOccupiedFurniture().get();
    if (!furn) {
        return "none";
    }
    auto*      base = furn->GetBaseObject();
    a_inBench = IsBench(furn.get());
    return std::format("{} {:08X} (base {:08X}{})", furn->GetName() ? furn->GetName() : "?", furn->GetFormID(), base ? base->GetFormID() : 0, a_inBench ? ", Hearthward bench" : "");
}

void KeyDiagTick(RE::PlayerCharacter* a_p, clock::time_point a_now)
{
    const auto at = g_diagAtMs.load();
    if (at == 0 || NowMs() - at < 700) {
        return;
    }
    g_diagAtMs = 0;
    const auto code = g_diagCode.exchange(0);
    if (g_diagMenuAtPress.load() || g_menuEventMs.load() >= at - 50 || BlockedBy() || !code) {
        return;  // a menu was open, or one opened or closed since: the key did its job
    }
    auto* ui = RE::UI::GetSingleton();
    auto* cm = RE::ControlMap::GetSingleton();
    bool  inBench = false;
    const auto furn = OccupiedText(a_p, inBench);
    if (!g_diagLimit.Allow(SecsOf(a_now))) {
        if (inBench && !g_bg.armed) {
            BenchExitArm("a menu key did nothing while in a bench", true);
        }
        return;
    }
    const char* key = code == 0x01 ? "Esc" : code == 0x0F ? "Tab" : "Q";
    logger::warn("Diag: {} pressed {} ms ago and no menu opened or closed (no menu was open at the press). Furniture: {}; sit/sleep state {}; holding {} (ref {:08X}, pressed while holding {}); "
                 "hold after craft {:08X}; crafting menu {}; bench guard {}; game paused {}; control flags 0x{:08X}, menu controls {}; in combat {}",
        key, NowMs() - at, furn, static_cast<int>(a_p->GetSitSleepState()), g_holding.load(), g_held.ref, g_diagHeld.load(), g_holdAfterCraft,
        ui && ui->IsMenuOpen(RE::CraftingMenu::MENU_NAME), g_bg.armed ? "armed" : "idle", ui && ui->GameIsPaused(), cm ? cm->GetRuntimeData().enabledControls.underlying() : 0u,
        cm ? cm->IsMenuControlsEnabled() : false, a_p->IsInCombat());
    if (inBench && ui && !ui->IsMenuOpen(RE::CraftingMenu::MENU_NAME)) {
        BenchExitArm("a menu key did nothing while in a bench", true);
    }
}

void BenchGuardTick(RE::PlayerCharacter* a_p, clock::time_point a_now)
{
    auto* ui = RE::UI::GetSingleton();
    if (!a_p || !ui) {
        return;
    }
    const bool craftOpen = ui->IsMenuOpen(RE::CraftingMenu::MENU_NAME);
    if (g_bgPrevCraft && !craftOpen && !g_bg.armed) {
        BenchExitArm("crafting menu closed", false);
    }
    g_bgPrevCraft = craftOpen;
    HoldSanity();
    KeyDiagTick(a_p, a_now);
    if (!g_bg.armed || (!craftOpen && ui->GameIsPaused())) {
        return;  // another menu has the game: the exit waits
    }
    bool       inBench = false;
    const auto furn = g_bg.armed ? OccupiedText(a_p, inBench) : std::string{};
    switch (HW::BenchGuard::Step(g_bg, SecsOf(a_now), craftOpen, inBench)) {
    case HW::BenchGuard::Act::kExit:
        logger::warn("Bench guard: still in {} {} s after the crafting menu closed; asking the game to take the player out (try {}: StopInteractingQuick({}))", furn, HW::BenchGuard::kGrace,
            g_bgTry + 1, g_bgTry == 0);
        a_p->StopInteractingQuick(g_bgTry == 0);
        ++g_bgTry;
        break;
    case HW::BenchGuard::Act::kGiveUp:
        logger::warn("Bench guard: still in {} after {} tries; left alone (walk away from it, or sleep in the bed, to leave)", furn, HW::BenchGuard::kMaxTries);
        g_bgTry = 0;
        break;
    case HW::BenchGuard::Act::kClear:
        if (g_bgTry > 0) {
            logger::info("Bench guard: the player is out of the bench");
        }
        g_bgTry = 0;
        break;
    default:
        break;
    }
}
