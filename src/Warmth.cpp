#include "Warmth.h"
#include "Settings.h"

namespace HW::Warmth
{
    namespace
    {
        enum class Kind { kNone, kSMI, kVanillaGlobal };
        Kind             g_kind{ Kind::kNone };
        RE::TESGlobal*   g_coldGlobal{ nullptr };
    }

    const char* Backend()
    {
        switch (g_kind) {
        case Kind::kSMI: return "SurvivalModeImprovedApi.RestoreColdLevel";
        case Kind::kVanillaGlobal: return "Survival_ColdNeedValue global (fallback)";
        default: return "none";
        }
    }

    void Detect()
    {
        if (REX::W32::GetModuleHandleW(L"SurvivalModeImproved.dll")) {
            g_kind = Kind::kSMI;
        } else {
            g_coldGlobal = RE::TESForm::LookupByEditorID<RE::TESGlobal>("Survival_ColdNeedValue"sv);
            g_kind = g_coldGlobal ? Kind::kVanillaGlobal : Kind::kNone;
        }
        logger::info("Warmth backend: {}", Backend());
    }

    void Restore(bool a_entry)
    {
        const auto amount = Settings::Get().coldRestoreAmount;
        switch (g_kind) {
        case Kind::kSMI:
            {
                // SMI clamps the cold need to [0, max] and refreshes its stage, so a large amount means "fully warm".
                auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
                if (!vm) {
                    return;
                }
                auto* args = RE::MakeFunctionArguments(static_cast<float>(amount));
                RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> result;
                const bool ok = vm->DispatchStaticCall("SurvivalModeImprovedApi"sv, "RestoreColdLevel"sv, args, result);
                if (a_entry || Settings::Get().verboseLog) {
                    logger::info("Warmth: RestoreColdLevel({}) dispatched={}", amount, ok);
                }
                break;
            }
        case Kind::kVanillaGlobal:
            if (g_coldGlobal) {
                const float before = g_coldGlobal->value;
                g_coldGlobal->value = std::max(0.0f, before - amount);
                if (a_entry) {
                    logger::info("Warmth: Survival_ColdNeedValue {} -> {}", before, g_coldGlobal->value);
                }
            }
            break;
        default:
            break;
        }
    }
}
