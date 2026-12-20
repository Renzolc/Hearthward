#pragma once
// 0.37.4: which horse the hitching post (and the caravan, Horse's Rest) means. Pure logic, no game types, so it is unit-tested on the host.
//
// The order, first that gives a horse wins:
//   1. Engine   the horse the game says you rode last (PlayerCharacter::lastRiddenMount)
//   2. Remembered the horse Hearthward saw you mount (a mount activation, kept in the co-save), for when the engine's pointer is empty (after a load,
//               or a horse mod that moves the horse about)
//   3. Owned    a loaded mount that is yours: its owner is you, or it is in PlayerHorseFaction / a horse mod's player-horse faction or list
//   4. Nearest  the nearest loaded mount close by that is not hostile, not someone else's and not wild
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace HorseMath
{
    enum class Source { None, Engine, Remembered, Owned, Nearest };

    inline const char* Name(Source a_s)
    {
        switch (a_s) {
        case Source::Engine: return "the horse you rode last";
        case Source::Remembered: return "the horse Hearthward saw you mount";
        case Source::Owned: return "a horse of yours nearby";
        case Source::Nearest: return "the nearest tame horse";
        default: return "none";
        }
    }

    struct Cand
    {
        std::uint32_t id{ 0 };
        float         dist{ 0.0f };      // 2D distance to the player
        bool          alive{ true };
        bool          mountable{ true }; // a horse: IsAMount, or a race with a horse skeleton / behaviour graph
        bool          hostile{ false };
        bool          ownedByOther{ false };
        bool          wild{ false };     // a horse mod's wild-horse faction
        bool          playerOwned{ false };
        bool          beingRidden{ false };
    };

    struct Result
    {
        Source        source{ Source::None };
        std::uint32_t id{ 0 };
    };

    constexpr float kNearestRange = 2400.0f;  // the fallback only takes a horse this close (about 34 m), so a stranger's far-off nag is never picked

    // a horse you rode, or that Hearthward saw you mount, is yours whatever mod owns it, unless it is dead or turned on you
    inline bool UsableOwn(const Cand& a_c) { return a_c.id != 0 && a_c.alive && !a_c.hostile && (!a_c.wild || a_c.playerOwned); }  // A Horse's Life keeps a tamed horse in its wild faction too

    inline Result Pick(const std::optional<Cand>& a_engine, const std::optional<Cand>& a_remembered, const std::vector<Cand>& a_scan, float a_range = kNearestRange)
    {
        if (a_engine && UsableOwn(*a_engine)) {
            return { Source::Engine, a_engine->id };
        }
        if (a_remembered && UsableOwn(*a_remembered)) {
            return { Source::Remembered, a_remembered->id };
        }
        const Cand* best = nullptr;
        for (const auto& c : a_scan) {
            if (c.id && c.alive && c.mountable && c.playerOwned && !c.hostile && (!best || c.dist < best->dist)) {
                best = &c;
            }
        }
        if (best) {
            return { Source::Owned, best->id };
        }
        for (const auto& c : a_scan) {
            if (c.id && c.alive && c.mountable && !c.hostile && !c.ownedByOther && !c.wild && !c.beingRidden && c.dist <= a_range && (!best || c.dist < best->dist)) {
                best = &c;
            }
        }
        return best ? Result{ Source::Nearest, best->id } : Result{};
    }

    // "Plugin.esp|0x0D62, Other.esl|0x801" -> [(plugin, local id)] for sHorseFactions: any horse mod's player-horse faction, looked up softly at runtime
    struct Entry
    {
        std::string   plugin;
        std::uint32_t id{ 0 };
    };
    inline std::vector<Entry> ParseList(const std::string& a_text)
    {
        std::vector<Entry> out;
        std::size_t        i = 0;
        while (i <= a_text.size()) {
            auto j = a_text.find_first_of(",;", i);
            if (j == std::string::npos) {
                j = a_text.size();
            }
            auto tok = a_text.substr(i, j - i);
            i = j + 1;
            const auto trim = [](std::string s) {
                while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
                while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
                return s;
            };
            tok = trim(tok);
            const auto bar = tok.find('|');
            if (bar == std::string::npos) {
                continue;
            }
            auto plugin = trim(tok.substr(0, bar));
            auto num = trim(tok.substr(bar + 1));
            if (plugin.empty() || num.empty()) {
                continue;
            }
            std::uint32_t v = 0;
            try {
                std::size_t used = 0;
                v = static_cast<std::uint32_t>(std::stoul(num, &used, 16));
                if (used != num.size() && !(num.size() > 2 && (num[1] == 'x' || num[1] == 'X'))) {
                    continue;
                }
            } catch (...) {
                continue;
            }
            out.push_back({ plugin, v & 0x00FFFFFFu });
        }
        return out;
    }
}
