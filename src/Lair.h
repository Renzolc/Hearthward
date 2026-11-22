#pragma once

namespace HW::Lair
{
    bool Install();          // kDataLoaded: forms, event sinks, per-frame hook
    void OnGameReady();      // kPostLoadGame / kNewGame: test powers, retire the M0 power, clean up old test domes
    void InstallSerialization();
}
