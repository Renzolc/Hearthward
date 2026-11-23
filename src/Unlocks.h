#pragma once

// 0.4.0: how the lair powers are earned (docs/plans/power-unlocks.md).
//   Sanctuary of Mara's Mercy   The Book of Love (T02) finished
//   Bastion of Stone            Alteration Ritual Spell (MGRitual05) finished
//   Dwemer Field Station        Lost to the Ages (Dawnguard DLC1LD) finished, any ending
//   Daedric Pocket Lair         Spell Tome: Daedric Pocket Lair (rare necromancer drop; court wizards and
//                               Phinis Gestor stock it once your Conjuration is 50)
// Quests are read at run time (no masters). Unearned powers are taken back once per save.
namespace HW::Unlocks
{
    constexpr std::uint32_t kRecord = 'HWU1';

    bool Install();                       // kDataLoaded, after Lair::Install
    void OnGameReady(bool a_newGame);      // kPostLoadGame / kNewGame
    void Tick();                           // main thread, every frame (throttled inside)
    void Save(SKSE::SerializationInterface* a_intfc);
    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);
    void Revert();
}
