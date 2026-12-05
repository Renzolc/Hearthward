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


// 0.24.0 linear progression: "The Hearthward Road", one main quest line. The step is derived from what you own (no new
// save data), so a migrated save lands on the right step on its own: each step counts as done when it, or any later
// step, is done. esp/base_data.py CHAIN holds the texts (journal objective n = 10 * (step + 1)).

bool ChainStepDone(std::size_t a_k)
{
    switch (a_k) {
    case 0:
        return !g_inst.empty();
    case 1:
        return g_unlocked & 1u;
    case 2:
        return (g_unlocked >> 1) & 1u;
    case 3:
        return (g_unlocked >> 3) & 1u;
    case 4:
        return (g_unlocked >> 2) & 1u;
    case 5:
        return (g_unlocked >> 4) & 1u;
    case 6:
        return g_attuned != 0;
    case 7:
        return std::ranges::any_of(g_inst, [](const Inst& in) { return in.tier == 2; });
    case 8:
        return !g_bases.empty();
    case 9:
    case 10:
    case 11:
    case 12:
        return std::ranges::any_of(g_bases, [a_k](const Base& b) { return b.stage + 8u >= a_k; });  // Hall 9 = stage 1 ... Keep 12 = stage 4
    case 13:
        return std::ranges::any_of(g_inst, [](const Inst& in) { return RankOf(InstPoints(in)) >= 5; });
    case 14:
        return std::ranges::any_of(g_s, [](const State& s) { return s.staff != 0; }) ||
               std::ranges::any_of(g_inst, [](const Inst& in) { return in.hasState && in.st.staff != 0; });
    default:
        return true;
    }
}
// ---- 0.29.0: The Hearthward Road rewritten for camp to base (quest HW_CampRoad; esp/base_data.py CAMP_ROAD) ----
bool         C2B() { return !Settings::Get().legacySites; }
std::int32_t CampRank();  // Building.inl
std::size_t  CatIdx(std::string_view a_name)
{
    for (std::size_t c = 0; c < Arrange::Catalog::kCats.size(); ++c) {
        if (a_name == Arrange::Catalog::kCats[c].name) {
            return c;
        }
    }
    return 999;
}
bool RoadStepDone(std::size_t a_k)
{
    if (Arrange::Debug().road > static_cast<std::int32_t>(a_k)) {  // 0.33.1 debug: forced done
        return true;
    }
    const auto placed = [](std::string_view a_cat) { return Arrange::PlacedInCat(CatIdx(a_cat)) > 0; };
    switch (a_k) {
    case 0:
        return !g_inst.empty() || Bundles::CampStanding(4) || !g_bases.empty();
    case 1:
        return Arrange::PlacedTotal() > 0;
    case 2:
        return CampRank() >= 1;
    case 3:
        return placed("Floors I") || placed("Floors II");
    case 4:
        return CampRank() >= 2;
    case 5:
        return placed("Crafting stations I") || placed("Crafting stations II");
    case 6:
        return CampRank() >= 3;
    case 7:
        return placed("Foundations");
    case 8:
        return CampRank() >= 4;
    case 9:
        return CampRank() >= 5;
    case 10:
        return Arrange::PlacedTotal() >= 25;
    case 11:  // 0.30.0: the base steps
        return !g_bases.empty();
    case 12:
    case 13:
    case 14:
    case 15:
        return std::ranges::any_of(g_bases, [a_k](const Base& b) { return b.stage >= static_cast<std::uint8_t>(a_k - 11); });
    default:
        return true;
    }
}
std::size_t RoadLen() { return C2B() ? BD::kRoad : BD::kChain; }
const char* RoadTitle(std::size_t a_k) { return C2B() ? BD::kRoadTitle[a_k] : BD::kChainTitle[a_k]; }
const char* RoadText(std::size_t a_k) { return C2B() ? BD::kRoadText[a_k] : BD::kChainText[a_k]; }
// the first step not yet done (RoadLen() = the road is walked)
std::size_t ChainStep()
{
    std::size_t last = 0;
    const bool  c2b = C2B();
    for (std::size_t k = 0; k < RoadLen(); ++k) {
        if (c2b ? RoadStepDone(k) : ChainStepDone(k)) {
            last = k + 1;
        }
    }
    return last;  // implied: a later step done means the earlier ones are
}
std::string NextStepText()
{
    const auto k = ChainStep();
    return k >= RoadLen() ? std::string("The Hearthward Road is walked.") :
                            std::format("Next on The Hearthward Road, \"{}\": {}", RoadTitle(k), RoadText(k));
}
bool g_oldRoadStopped{ false };

std::size_t       g_chainShown{ 999 };
clock::time_point g_chainAt{};
// 0.27.0: the stage target already tried for the step shown. When the quest does not take the stage (it is still
// starting, or the stage write is refused), the check below never matched and the objective was shown again every
// 2 s ("Craft a Camp Kit" spam). A target is now set once per step; a new step (or a new load) tries again.
std::int32_t      g_chainTried{ -1 };
std::int32_t      g_chainTriedAt{ -1 };  // the stage the quest reported when that target was tried
void ChainTick(RE::PlayerCharacter* a_player)
{
    if (!a_player || !InstOn() || !Linear() || !g_instLoaded || clock::now() - g_chainAt < 2s) {
        return;
    }
    g_chainAt = clock::now();
    if (C2B() && !g_oldRoadStopped) {  // 0.29.0: the old road leaves the journal; the rewritten one takes over
        g_oldRoadStopped = true;
        if (auto* old = Own<RE::TESQuest>(BD::kMainQuest); old && old->GetCurrentStageID() != 0) {
            Native(old, "Quest", "Stop");
            logger::info("Chain: the old Hearthward Road (HW_MainQuest, stage {}) stopped; HW_CampRoad takes over", old->GetCurrentStageID());
        }
    }
    auto* q = Own<RE::TESQuest>(C2B() ? BD::kCampQuest : BD::kMainQuest);
    if (!q) {
        return;
    }
    const auto road = RoadLen();
    const auto k = ChainStep();
    const auto want = static_cast<std::int32_t>((k + 1) * 10);
    const auto stageNow = static_cast<std::int32_t>(q->GetCurrentStageID());
    if (g_chainShown == k && (stageNow == want || (g_chainTried == want && g_chainTriedAt == stageNow))) {
        return;  // done, or already tried for this step and nothing has changed since (no objective spam)
    }
    if (g_chainShown == k && g_chainTried == want && stageNow != want) {
        logger::info("Chain: the quest moved to stage {} on its own (wanted {}); setting the step again", stageNow, want);
    }
    const bool newStep = g_chainShown != k;
    const bool first = stageNow == 0 && g_chainTried != want;
    if (first) {
        Native(q, "Quest", "Start");
    }
    for (std::size_t j = 0; j < k && j < road; ++j) {
        Native(q, "Quest", "SetObjectiveDisplayed", static_cast<std::int32_t>((j + 1) * 10), true, true);
        Native(q, "Quest", "SetObjectiveCompleted", static_cast<std::int32_t>((j + 1) * 10), true);
    }
    Native(q, "Quest", "SetCurrentStageID", want);
    if (k < road) {
        Native(q, "Quest", "SetObjectiveDisplayed", want, true, false);
        if (newStep && (g_chainShown != 999 || first)) {  // only when the step really changes
            Sounds::Play(Sounds::Cue::Ledger);
            Notify(std::format("The Hearthward Road: {}", RoadTitle(k)));
        }
    } else if (newStep && g_chainShown != 999) {
        Notify("The Hearthward Road is walked.");
    }
    logger::info("Chain: {} step {} of {} ({}), stage {} -> {}", C2B() ? "camp road" : "road", k, road, k < road ? RoadTitle(k) : "done", stageNow, want);
    g_chainShown = k;
    g_chainTried = want;
    g_chainTriedAt = stageNow;
}

void ChainRevert()
{
    g_oldRoadStopped = false;
    g_chainShown = 999;
    g_chainTried = -1;
    g_chainTriedAt = -1;
}

bool OptionOpen(std::uint8_t a_need) { return !Linear() || a_need == 0xFF || ((g_unlocked >> a_need) & 1u); }

// 0.24.1: in linear mode variant n of a piece opens with the n-1th style you unlock (variant 1 is free)
bool VariantOpen(std::uint8_t a_v) { return a_v == 0 || !Linear() || a_v <= 1 + std::popcount(g_unlocked & 0x1Fu); }
