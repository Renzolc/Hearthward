#pragma once

namespace HW::Lair
{
    bool Install();          // kDataLoaded: forms, event sinks, per-frame hook
    void OnGameReady();      // kPostLoadGame / kNewGame: give the M0 test power
    void InstallSerialization();
}
