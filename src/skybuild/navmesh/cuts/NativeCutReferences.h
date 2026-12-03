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
#include "navmesh/cuts/CutReferenceGraph.h"
namespace SkyBuild::Navmesh {
// Read-only adapter for a caller-retained cohort at a native transaction
// boundary. It includes every undo input, current owner and saved owner,
// regardless of shared undo status. Tokens never escape into save data.
// Complete describes enumeration of this cohort, not exclusion of all native
// writers or borrowers outside it. No native slot addresses or write API
// escape.
enum class CutMembershipCapture { CohortOnly, RetainExternalTokens };
// RetainExternalTokens records outside memberships as opaque identities. It
// never dereferences or authorizes changing those outside navigation infos.
// retainedBindings supplies caller-retained infos for a native-cleared
// backlink; the info's mesh and ID must still agree. Capture never repairs the
// backlink.
[[nodiscard]] CutReferenceGraph CaptureNativeCutReferences(
    const RE::BSTArray<RE::BSTSmartPointer<RE::BSNavmesh>> &cohort,
    const std::vector<RE::NiPointer<RE::NiRefObject>> &retainedInputs = {},
    CutMembershipCapture membershipScope = CutMembershipCapture::CohortOnly,
    const std::map<const RE::BSNavmesh *, const RE::BSNavmeshInfo *>
        *retainedBindings = nullptr);
} // namespace SkyBuild::Navmesh
