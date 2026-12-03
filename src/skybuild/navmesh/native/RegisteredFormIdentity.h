// Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo (port and modifications)
// Based on SkyBuild by Sokco, https://github.com/Sokco/SkyBuild - Copyright (C) 2026 sokco816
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

#pragma once
#include <utility>

namespace SkyBuild::Navmesh {
// File history belongs to the form identity, including every contributing
// plugin. Move the complete container with that identity; SetFile(lastFile)
// would reconstruct only one entry and its null inverse retains a wrapper.
template <class Form>
void ExchangeFormIdentityFiles(Form &source, Form &work) noexcept {
  std::swap(source.sourceFiles.array, work.sourceFiles.array);
}
// Native SetFormID skips registry removal/insertion when bit 0x4000 is set.
// Factory drafts are registered before acquiring that temporary flag. Identity
// transfer must therefore update their existing registry entry as well as ID.
template <class Form, class Assign>
void AssignRegisteredFormIdentity(Form &form, unsigned id, Assign assign) {
  const auto flags = form.formFlags;
  struct RestoreFlags {
    Form &form;
    decltype(form.formFlags) savedFlags;
    ~RestoreFlags() { form.formFlags = savedFlags; }
  } restore{form, flags};
  form.formFlags &= ~0x4000u;
  assign(&form, id);
}
} // namespace SkyBuild::Navmesh
