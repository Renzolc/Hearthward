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
#include "navmesh/native/InfoGeometryPayload.h"
#include "navmesh/native/RegisteredFormIdentity.h"
#include <stdexcept>

namespace SkyBuild::Navmesh {
// The caller retains both forms, both infos and the native publication barrier.
// This is an identity/payload transition, not a borrower-retirement
// certificate. Advance the journal before native calls so an ordinary failure
// after mutation remains reversible. Native faults still require retained-owner
// quarantine.
template <class Entry, class Assign, class Bind>
void AdoptFormIdentity(Entry &entry, Assign assign, Bind bind) {
  if (entry.phase)
    throw std::logic_error("Identity transfer already has an active journal");
  entry.phase = 1;
  assign(entry.source, 0);
  entry.phase = 2;
  assign(entry.work, entry.sourceID);
  ExchangeFormIdentityFiles(*entry.source, *entry.work);
  entry.phase = 3;
  entry.work->formFlags = entry.sourceFlags;
  ExchangeInfoGeometryPayload(*entry.stable, *entry.scratch);
  entry.phase = 4;
  bind(*entry.stable, *entry.work);
  bind(*entry.scratch, *entry.source);
}

// Must finish before releasing the native barrier. Assign and Bind have their
// native no-throw contract here. No allocation or lookup policy lives in this
// inverse; it restores the exact owners retained by the caller's journal.
template <class Entry, class Assign, class Bind>
void RestoreFormIdentity(Entry &entry, Assign assign, Bind bind) noexcept {
  if (!entry.phase)
    return;
  if (entry.phase >= 2)
    assign(entry.work, 0);
  assign(entry.source, entry.sourceID);
  bind(*entry.stable, *entry.source);
  if (entry.phase >= 4)
    ExchangeInfoGeometryPayload(*entry.stable, *entry.scratch);
  assign(entry.work, entry.scratchID);
  entry.work->unk110 = entry.scratch;
  bind(*entry.scratch, *entry.work);
  if (entry.phase >= 3)
    ExchangeFormIdentityFiles(*entry.source, *entry.work);
  entry.source->formFlags = entry.sourceFlags;
  entry.work->formFlags = entry.scratchFlags;
  entry.phase = 0;
}
} // namespace SkyBuild::Navmesh
