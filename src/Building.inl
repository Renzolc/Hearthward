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

// Camp options (0.36.0; the 0.28.0 building menu before). Building itself is camp crafting at the Builder Workbench:
// a crafted piece builds into its own spot (src/Slots.inl), so there is nothing to place, store or scrap by hand.
// What is left here is the little that is not a piece: founding your camp as a base and home defense. Reached from the
// MCM page ("Camp options" button) and a site's Site care (0.36.2: the camp fire has no menu). Included in Sites.cpp's private namespace after
// Bench.inl.

std::size_t g_buildCatPage{ 0 }, g_buildPiecePage{ 0 }, g_placePage{ 0 };
RE::FormID  g_buildBench{ 0 };

// Camp rank (0.29.0): the merged camp ledger (Migration.inl): the best rank any of your ledgers reached, never lowered.
// A founded base counts as rank III, its Hall as IV and its Wings or more as V.
std::int32_t CampRank();
void         OpenStyles();  // Migration.inl
void         OpenFound();   // BaseBuild.inl (0.30.0)
std::string  BaseLine(RE::PlayerCharacter* a_player);
bool         C2BFoundOffer();
void         OpenHomeDefense();  // HomeRaid.inl (0.31.0)
std::string  HomeDefenseLabel();
std::size_t  g_buildMenuPage{ 0 };
std::size_t  g_stylePage{ 0 };
std::string RankWord(std::int32_t a_r) { return a_r <= 0 ? std::string("the camp") : std::format("camp rank {}", Roman(a_r)); }

RE::TESBoundObject* CatForm(std::uint32_t a_id)
{
    auto* dh = RE::TESDataHandler::GetSingleton();
    return dh ? AsBound(::HW::Integrations::LookupForm(dh, Arrange::Catalog::LocalOf(a_id), Arrange::Catalog::PluginOf(a_id))) : nullptr;
}
std::string CostText(const Arrange::Catalog::Piece& a_p)
{
    std::string out;
    for (const auto& c : a_p.cost) {
        if (!c.n) {
            continue;
        }
        auto*       f = CatForm(c.id);
        const char* n = f ? f->GetName() : nullptr;
        out += std::format("{}{} {}", out.empty() ? "" : ", ", c.n, n && *n ? n : "?");
    }
    return out;
}
// a_spend false: can you afford it; a_missing gets what is short (test mode and home defense repairs)
bool PayPiece(const Arrange::Catalog::Piece& a_p, bool a_spend, std::string& a_missing)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!player) {
        return false;
    }
    if (Arrange::Debug().freeCost) {
        return true;
    }
    bool ok = true;
    for (const auto& c : a_p.cost) {
        if (!c.n) {
            continue;
        }
        auto*      f = CatForm(c.id);
        const auto have = CountItem(player, f);
        if (!f || have < c.n) {
            ok = false;
            const char* n = f ? f->GetName() : nullptr;
            a_missing += std::format("{}{} {} (you have {})", a_missing.empty() ? "" : ", ", c.n, n && *n ? n : "?", have);
        }
    }
    if (ok && a_spend) {
        for (const auto& c : a_p.cost) {
            if (c.n) {
                Take(player, CatForm(c.id), c.n);
            }
        }
    }
    return ok;
}
// ---- 0.47.0 (GGMA-196 #17) the camp ledger: the camp styles, what unlocks each and what it gives ----
// Replaces the Misc "Dedicate this camp: <style>" recipes at the bench (they are gone from the esp). One page lists the five
// styles, locked or unlocked; each style's page shows its unlock quest and skill, the materials and kills a dedication takes
// (kills from the style's theme, n/5), what the style gives, and where it leads (the lair / base chain). "Dedicate this camp"
// is offered only when everything is met, at your standing basic camp, and only where dedication exists (legacy sites or test
// mode, as the recipes were: camp-to-base play grows one camp instead).
struct DedMat
{
    std::uint32_t id;
    std::int32_t  n;
};
// the dedication materials (esp/sites_records.py OLD_KIT and sites_data.ARCANE_DEDICATE, Skyrim.esm), style order Hunter, War, Roost, Caravan, Arcane
inline const std::vector<DedMat> kDedMats[5] = {
    { { 0x0DB5D2, 4 }, { 0x0800E4, 6 }, { 0x03AD74, 2 }, { 0x06F993, 4 }, { 0x05ACE4, 1 } },
    { { 0x0DB5D2, 6 }, { 0x034CD6, 6 }, { 0x05ACE4, 6 }, { 0x05ACE5, 4 }, { 0x06F993, 6 } },
    { { 0x0DB5D2, 4 }, { 0x034CD6, 6 }, { 0x05ACE4, 2 }, { 0x034CDD, 4 }, { 0x03AD76, 2 }, { 0x06F993, 4 } },
    { { 0x0DB5D2, 6 }, { 0x034CD6, 8 }, { 0x05ACE4, 4 }, { 0x06F993, 10 }, { 0x04B0BA, 5 } },
    { { 0x02E4E3, 1 }, { 0x0DB5D2, 2 }, { 0x034CD6, 2 } },
};
inline constexpr const char* kStyleGives[5] = {
    "Hunter's Rest when you sleep there (bows +10% damage, Stamina regenerates 15% faster), the hunter's add-ons (trophy board, drying rack, Cat's Eye totem) and the Hunter's Ledger.",
    "Drilled when you sleep there (melee +5% damage, blocking +10%), the war add-ons (training dummy, weapon rack) and the camp's war tent.",
    "Night's Repose when you sleep there (Magicka regenerates 25% faster at night, Illusion +10%), the blood chalice and shelter from the sun for a vampire.",
    "Wayfarer's Rest when you sleep there (carry weight +25, Stamina regenerates 10% faster), the hitching post and caravan trunk, and route planning with your horse.",
    "Arcane Rest when you sleep there (Magicka +25, Magicka regenerates 10% faster), the arcane altar and enchanter, and at rank III a Lair Heart that turns the camp into a lair of its school.",
};
inline constexpr std::size_t kStyleChain[5] = { 1, 2, 4, 3, 5 };  // the style's line in BaseDefs kChainText (Hunter, War, Roost = Blood Tithe, Caravan = Long Road, Arcane)
bool DedicationOn() { return Settings::Get().legacySites || Settings::Get().testMode; }
bool DedMatsMet(std::int32_t a_t, std::string* a_text)
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    bool  ok = p != nullptr;
    for (const auto& m : kDedMats[a_t]) {
        const Form f{ "Skyrim.esm", m.id };
        const auto have = p ? CountItem(p, Bound(f)) : 0;
        ok = ok && (Arrange::Debug().freeCost || have >= m.n);
        if (a_text) {
            *a_text += std::format("{}{} {}/{}", a_text->empty() ? "" : ", ", Name(f), std::min(have, m.n), m.n);
        }
    }
    return ok;
}
void OpenCampLedger();
void OpenLedgerStyle(std::int32_t a_t)
{
    auto*       p = RE::PlayerCharacter::GetSingleton();
    const bool  unlocked = (g_unlocked >> a_t) & 1u;
    const bool  skill = p && StyleMet(a_t, p);
    const bool  prereq = StylePrereq(a_t);
    std::string mats;
    const bool  matsOk = DedMatsMet(a_t, &mats);
    const auto  req = DedReq(a_t);
    const bool  killsOk = ReqMet(req);
    const auto  kills = ReqText(req);
    const bool  standing = Bundles::CampStanding(4) && FindInst(g_active[0]) != nullptr;
    const bool  hunterOwned = a_t == 0 && std::ranges::any_of(g_inst, [](const Inst& x) { return x.type == 1; });
    const bool  canDedicate = DedicationOn() && unlocked && matsOk && killsOk && standing && !hunterOwned;
    std::string text = std::format("{}: {}{}\n", kStyleName[a_t], unlocked ? "unlocked" : "locked", hunterOwned ? " (you have one)" : "");
    text += std::format("Unlock quest: {}. {}{}\n", kUnlockNames[a_t], skill ? "Skill: met." : "Skill: not yet met.",
        unlocked || prereq ? "" : " (the style before it in the chain comes first)");
    text += std::format("{}\n", HW::Sites::BaseData::kChainText[kStyleChain[a_t]]);
    text += std::format("Dedication takes: {}; {}.\n", mats, kills.empty() ? "no kills" : kills);
    text += std::format("Gives: {}", kStyleGives[a_t]);
    if (!DedicationOn()) {
        text += "\nIn camp-to-base play your one camp grows by rank instead; dedication is for legacy sites (bLegacySites) and test mode.";
    } else if (!canDedicate) {
        text += std::format("\nNot yet: {}.", !unlocked ? "unlock the style first" : !matsOk ? "the materials" : !killsOk ? "the kills" : hunterOwned ? "you already have a Hunter's Camp" : "stand at your basic camp");
    }
    std::vector<std::string> labels;
    g_acts.clear();
    auto add = [&](std::string a_label, std::function<void()> a_fn) {
        labels.push_back(std::move(a_label));
        g_acts.push_back(std::move(a_fn));
    };
    if (canDedicate) {
        add(std::format("Dedicate this camp: {}", kStyleName[a_t]), [a_t] {
            std::string m;
            if (!DedMatsMet(a_t, nullptr) || !ReqMet(DedReq(a_t))) {
                Notify("You no longer have what the dedication takes.");
                return;
            }
            if (!Arrange::Debug().freeCost) {
                auto* pl = RE::PlayerCharacter::GetSingleton();
                for (const auto& d : kDedMats[a_t]) {
                    Take(pl, Bound(Form{ "Skyrim.esm", d.id }), d.n);
                }
            }
            ReqSpend(DedReq(a_t));
            logger::info("Camp ledger: camp dedicated to {} (materials and {} spent)", kStyleName[a_t], ReqText(DedReq(a_t)));
            Dedicate(a_t);
        });
    }
    add("Back", [] { OpenCampLedger(); });
    add("Close", [] { Sounds::Play(Sounds::Cue::MenuClose); });
    ShowButtons(text, labels);
}
void OpenCampLedger()
{
    Sounds::Play(Sounds::Cue::MenuOpen);
    std::vector<std::string> labels;
    g_acts.clear();
    std::string text = "Camp ledger: the camp styles.";
    for (std::int32_t t = 0; t < 5; ++t) {
        const bool unlocked = (g_unlocked >> t) & 1u;
        const auto kills = ReqText(DedReq(t));
        text += std::format("\n{}: {}{}", kStyleName[t], unlocked ? "unlocked" : "locked", kills.empty() ? "" : std::format(" ({})", kills));
        labels.push_back(std::format("{}{}", kStyleName[t], unlocked ? "" : " (locked)"));
        g_acts.push_back([t] { OpenLedgerStyle(t); });
    }
    labels.emplace_back("Close");
    g_acts.push_back([] { Sounds::Play(Sounds::Cue::MenuClose); });
    ShowButtons(text, labels);
}
void OpenBuilding2()
{
    Sounds::Play(Sounds::Cue::MenuOpen);
    std::vector<std::string> labels;
    g_acts.clear();
    auto add = [&](std::string a_label, std::function<void()> a_fn) {
        labels.push_back(std::move(a_label));
        g_acts.push_back(std::move(a_fn));
    };
    if (C2BFoundOffer()) {
        add("Found your camp as a permanent base", [] { OpenFound(); });
    }
    if (C2B()) {
        add(HomeDefenseLabel(), [] { OpenHomeDefense(); });  // 0.31.0
    }
    add("Re-snap camp", [] {  // 0.48.0 (GGMA-197 #6)
        const auto n = Arrange::ResnapCamp();
        Notify(n ? std::format("Re-snapped: {} piece{} set on the surface again.", n, n == 1 ? "" : "s") : "Stand at your camp to re-snap it.");
    });
    add("Camp ledger (styles)", [] { OpenCampLedger(); });  // 0.47.0 (GGMA-196 #17)
    add("Close", [] { Sounds::Play(Sounds::Cue::MenuClose); });
    ShowButtons(std::format("Your camp ({}). {} piece{} built.{}", RankWord(CampRank()), Arrange::FreeCount(), Arrange::FreeCount() == 1 ? "" : "s",
                    BaseLine(RE::PlayerCharacter::GetSingleton())),
        labels);
}
