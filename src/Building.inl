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

// 0.28.0 camp-to-base, milestone 2: the building menu (docs/plans/camp-to-base.md section 1 and 3). Pressing the
// arrange key at a camp or lair bench, or Site care > "Build and place pieces", opens it: build a catalog piece from
// materials (src/Catalog.h, never gold) into the stash, place a stashed piece (arrange mode holds it), put pieces back
// where they stood before a pack-up, or move the bench itself. Included in Sites.cpp's private namespace after Bench.inl.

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
    return dh ? AsBound(dh->LookupForm(Arrange::Catalog::LocalOf(a_id), Arrange::Catalog::PluginOf(a_id))) : nullptr;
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
// a_spend false: can you afford it; a_missing gets what is short
bool PayPiece(const Arrange::Catalog::Piece& a_p, bool a_spend, std::string& a_missing)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!player) {
        return false;
    }
    if (Arrange::Debug().freeCost) {  // 0.32.2 debug: free crafting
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

void OpenBuilding2();
void OpenBuildPieces(std::size_t a_cat);
void OpenBuildCats()
{
    const auto               rank = CampRank();
    std::vector<std::string> labels;
    std::vector<std::function<void()>> acts;
    for (std::size_t c = 0; c < Arrange::Catalog::kCats.size(); ++c) {
        const auto& cat = Arrange::Catalog::kCats[c];
        if (cat.rank <= rank || Arrange::Debug().freeRank) {
            labels.emplace_back(cat.name);
            acts.push_back([c] {
                g_buildPiecePage = 0;
                OpenBuildPieces(c);
            });
        } else {
            labels.push_back(std::format("{} (at {})", cat.name, RankWord(cat.rank)));
            acts.push_back([c] {
                g_acts.assign(1, [] { OpenBuildCats(); });
                ShowButtons(std::format("{} unlock at {}. Your camp rank is {}: earn points at your sites, camps and lairs.", Arrange::Catalog::kCats[c].name,
                                RankWord(Arrange::Catalog::kCats[c].rank), Roman(CampRank())),
                    { "Back" });
            });
        }
    }
    ShowPaged(std::format("Build a piece ({}). Built pieces wait in the stash until you place them.", RankWord(rank)), labels, acts, g_buildCatPage,
        [] { OpenBuildCats(); }, [] { OpenBuilding2(); });
}
void BuildPiece(std::size_t a_piece)
{
    const auto& p = Arrange::Catalog::kPieces[a_piece];
    if (Arrange::Catalog::kCats[p.cat].rank > CampRank() && !Arrange::Debug().freeRank) {
        return;
    }
    std::string missing;
    if (!PayPiece(p, true, missing)) {
        g_acts.assign(1, [c = p.cat] { OpenBuildPieces(c); });
        ShowButtons(std::format("Not enough for the {}: {}.", p.label, missing), { "Back" });
        return;
    }
    Arrange::AddToStash(static_cast<std::uint16_t>(a_piece));
    Sounds::Play(Sounds::Cue::Craft);
    logger::info("Building: {} built into the stash ({})", p.label, CostText(p));
    if (Settings::Get().arrangeBuildPlace) {  // 0.32.2: straight into your hands, Fallout 4 style
        const auto piece = static_cast<std::uint16_t>(a_piece);
        SKSE::GetTaskInterface()->AddTask([piece] {
            if (!Arrange::PlaceFromStash(piece)) {
                Notify("Built; it waits in the stash (Place a piece at the workbench).");
            }
        });
        return;
    }
    g_acts.clear();
    g_acts.push_back([a_piece] { Arrange::PlaceFromStash(static_cast<std::uint16_t>(a_piece)); });
    g_acts.push_back([c = p.cat] { OpenBuildPieces(c); });
    g_acts.push_back([] {});
    ShowButtons(std::format("The {} is built and waits in the stash.", p.label), { "Place it now", "Build another piece", "Close" });
}
void OpenBuildPieces(std::size_t a_cat)
{
    std::vector<std::string>           labels;
    std::vector<std::function<void()>> acts;
    for (std::size_t i = 0; i < Arrange::Catalog::kPieces.size(); ++i) {
        const auto& p = Arrange::Catalog::kPieces[i];
        if (p.cat != a_cat) {
            continue;
        }
        std::string missing;
        const bool  can = PayPiece(p, false, missing);
        labels.push_back(std::format("{}{}: {} — {}", can ? "" : "(short) ", p.label, CostText(p), Arrange::Catalog::DescOf(p)));
        acts.push_back([i] { BuildPiece(i); });
    }
    ShowPaged(std::format("{}: what to build?", Arrange::Catalog::kCats[a_cat].name), labels, acts, g_buildPiecePage, [a_cat] { OpenBuildPieces(a_cat); },
        [] { OpenBuildCats(); });
}
void OpenPlace()
{
    const auto lines = Arrange::StashSummary();
    if (lines.empty()) {
        g_acts.assign(1, [] { OpenBuilding2(); });
        ShowButtons("The stash is empty. Build a piece first.", { "Back" });
        return;
    }
    std::vector<std::string>           labels;
    std::vector<std::function<void()>> acts;
    for (const auto& l : lines) {
        labels.push_back(std::format("{}{}", l.label, l.count > 1 ? std::format(" (x{})", l.count) : std::string()));
        acts.push_back([piece = l.piece, form = l.form] { Arrange::PlaceFromStash(piece, form); });
    }
    ShowPaged("Place a piece: it is held in front of you. G sets it down, Delete puts it back into the stash.", labels, acts, g_placePage, [] { OpenPlace(); },
        [] { OpenBuilding2(); });
}
// 0.33.0 scrap (Hearth Craft's breakdown recipes): a stashed catalog piece back into its materials. A placed piece is
// stored first: pick it up (G) and press Delete, and it goes into the stash.
std::size_t g_scrapPage{ 0 };
void OpenScrap()
{
    std::vector<std::string>           labels;
    std::vector<std::function<void()>> acts;
    for (const auto& l : Arrange::StashSummary()) {
        if (l.piece >= Arrange::Catalog::kPieces.size()) {
            continue;
        }
        const auto& p = Arrange::Catalog::kPieces[l.piece];
        labels.push_back(std::format("{}{}: {}", l.label, l.count > 1 ? std::format(" (x{})", l.count) : std::string(), CostText(p)));
        acts.push_back([piece = l.piece] {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !Arrange::TakeFromStash(piece)) {
                return;
            }
            const auto& p = Arrange::Catalog::kPieces[piece];
            for (const auto& c : p.cost) {
                if (c.n) {
                    if (auto* f = CatForm(c.id)) {
                        player->AddObjectToContainer(f, nullptr, c.n, nullptr);
                    }
                }
            }
            logger::info("Building: {} scrapped from the stash ({})", p.label, CostText(p));
            Sounds::Play(Sounds::Cue::Scrap);
            Notify(std::format("The {} is taken apart: {}.", p.label, CostText(p)));
            OpenScrap();
        });
    }
    if (labels.empty()) {
        g_acts.assign(1, [] { OpenBuilding2(); });
        ShowButtons("Nothing to scrap: the stash holds no built pieces. To scrap a placed piece, pick it up (G) and press Delete to store it first.", { "Back" });
        return;
    }
    ShowPaged("Scrap a stored piece: its materials come back to you. (A placed piece: pick it up with G, press Delete to store it.)", labels, acts, g_scrapPage,
        [] { OpenScrap(); }, [] { OpenBuilding2(); });
}
void OpenBuilding2()
{
    if (Arrange::Holding()) {
        Notify("Set down the piece you are holding first.");
        return;
    }
    Sounds::Play(Sounds::Cue::MenuOpen);
    const auto  rank = CampRank();
    const auto  stash = Arrange::StashCount();
    const auto  ready = Arrange::RememberedReady();
    std::vector<std::string> labels;
    g_acts.clear();
    auto add = [&](std::string a_label, std::function<void()> a_fn) {
        labels.push_back(std::move(a_label));
        g_acts.push_back(std::move(a_fn));
    };
    add("Build a piece", [] {
        g_buildCatPage = 0;
        OpenBuildCats();
    });
    add(std::format("Place a piece ({} in the stash)", stash), [] {
        g_placePage = 0;
        OpenPlace();
    });
    if (stash > 0) {
        add("Scrap a stored piece (materials back)", [] {
            g_scrapPage = 0;
            OpenScrap();
        });
    }
    if (ready > 0) {
        add(std::format("Put back {} piece{} as they were", ready, ready == 1 ? "" : "s"), [] {
            const auto n = Arrange::PutBackRemembered();
            Notify(std::format("{} piece{} put back where {} stood.", n, n == 1 ? "" : "s", n == 1 ? "it" : "they"));
        });
    }
    if (C2BFoundOffer()) {
        add("Found your camp as a permanent base", [] { OpenFound(); });
    }
    add("Style pieces (your style ledgers' upgrades)", [] {
        g_stylePage = 0;
        OpenStyles();
    });
    if (C2B()) {
        add(HomeDefenseLabel(), [] { OpenHomeDefense(); });  // 0.31.0
    }
    if (g_buildBench) {
        if (const auto n = Arrange::BenchRecipesReady(); n > 0) {  // 0.32.2: the bench's own recipes (dedications, base and lair upgrades)
            add(std::format("Workbench recipes ({} you can make)", n), [] { Arrange::OpenBenchRecipes(g_buildBench); });
        }
        add("Move this workbench", [] { Arrange::HoldRef(g_buildBench); });
    }
    const auto title = std::format("Building ({}). {} piece{} in the stash, {} built piece{} placed.{}", RankWord(rank), stash, stash == 1 ? "" : "s", Arrange::FreeCount(),
        Arrange::FreeCount() == 1 ? "" : "s", BaseLine(RE::PlayerCharacter::GetSingleton()));
    if (labels.size() >= 6) {  // 0.31.0: a message box has six buttons at most
        auto acts = std::move(g_acts);
        ShowPaged(title, labels, acts, g_buildMenuPage, [] { OpenBuilding2(); }, [] { Sounds::Play(Sounds::Cue::MenuClose); });
        return;
    }
    add("Close", [] {});
    ShowButtons(title, labels);
}
