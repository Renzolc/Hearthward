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

// 0.42.0: camps can stand in interiors. A camp, a site frame or a foundation remembers "where" as one form id: the
// worldspace outdoors (as before), the cell itself indoors. PlaceOf gives the same id for a reference, wrapped so the
// old `ws && ws->GetFormID() == x` checks read unchanged.
#pragma once

namespace HW
{
    struct Place
    {
        RE::FormID         id{ 0 };
        bool               interior{ false };
        explicit           operator bool() const { return id != 0; }
        const Place*       operator->() const { return this; }
        RE::FormID         GetFormID() const { return id; }
    };
    inline Place PlaceOf(RE::TESObjectREFR* a_ref)
    {
        if (!a_ref) {
            return {};
        }
        if (auto* cell = a_ref->GetParentCell(); cell && cell->IsInteriorCell()) {
            return Place{ cell->GetFormID(), true };
        }
        auto* ws = a_ref->GetWorldspace();
        return Place{ ws ? ws->GetFormID() : 0, false };
    }
    // a saved place id that names an interior cell (not a worldspace)
    inline bool IsInteriorPlace(RE::FormID a_id)
    {
        auto* form = a_id ? RE::TESForm::LookupByID(a_id) : nullptr;
        return form && form->GetFormType() == RE::FormType::Cell;
    }
}
