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
#include "navmesh/generation/AuthoredGenerationBasis.h"
#include "navmesh/native/WriterObservation.h"
namespace SkyBuild::Navmesh::NativeAuthoredBasis {
// Install before plugin records load, not at DataLoaded. Captures owned data
// after successful NavMesh::Load; no navmesh/registry/cut mutations.
bool Initialize();
bool Available() noexcept;
std::shared_ptr<const AuthoredBasisRecord> Find(std::uint32_t id);
AuthoredBasisSnapshot Snapshot(const std::set<std::uint32_t> &required);
bool Matches(const AuthoredBasisSnapshot &snapshot);
// Generation reads winning records only. Live cut snapshots are deliberately
// absent from this interface. The caller retains/checks the whole-cohort lease.
AuthoredGenerationBasis
PrepareGeneration(const std::set<std::uint32_t> &required,
                  const std::set<std::uint32_t> &selected,
                  AuthoredBasisSnapshot &lease,
                  const std::map<std::uint32_t, AuthoredMesh> &observed);
WriterObservation LoadObservation() noexcept;
std::string Status();
} // namespace SkyBuild::Navmesh::NativeAuthoredBasis
