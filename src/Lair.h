#pragma once

namespace HW::Lair
{
    bool Install();          // kDataLoaded: forms, event sinks, per-frame hook
    void OnGameReady(bool a_newGame);  // kPostLoadGame / kNewGame: test powers, unlocks, retire the M0 power, clean up old test domes
    void InstallSerialization();

    std::string_view StandingLair();  // id of the standing lair ("Restoration", ...), empty when none
    RE::SpellItem*   PowerFor(std::string_view a_lairId, std::string* a_name = nullptr);
}
