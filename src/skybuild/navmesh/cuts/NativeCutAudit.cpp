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

#include "navmesh/cuts/NativeCutAudit.h"
namespace SkyBuild::Navmesh::NativeCutAudit {
namespace {
// The inspected ObstacleTaskData dispatch vtable204262 slot2 (30612) is
// void Execute(task). It clones source geometry via30245, sharing undo objects
// via30269, performs cuts, then queues its result through30456.
using Execute = void (*)(void *);
Execute original{};
WriterObserver observer;
std::atomic_bool available{};
void ExecuteObserved(void *task) {
  observer.Enter();
  struct Leave {
    ~Leave() { observer.Leave(); }
  } leave;
  original(task);
}
} // namespace
void Initialize() {
  if (available.load())
    return;
  const REL::Relocation<std::uintptr_t> table{REL::RelocationID(254794, 204262)};
  const REL::Relocation<std::uintptr_t> method{REL::RelocationID(29795, 30612)};
  const auto slot = table.address() + 2 * sizeof(std::uintptr_t);
  if (*reinterpret_cast<const std::uintptr_t *>(slot) != method.address()) {
    spdlog::warn("Native cut writer audit unavailable: task execution slot "
                 "replaced. No audit hook installed.");
    return;
  }
  original = reinterpret_cast<Execute>(method.address());
  REL::safe_write(slot, reinterpret_cast<std::uintptr_t>(&ExecuteObserved));
  available.store(true);
  spdlog::info(
      "Installed passive ObstacleTaskData writer audit (204262/30612). It "
      "neither blocks writers nor certifies capture coherence.");
}
Report Snapshot() noexcept { return {observer.Snapshot(), available.load()}; }
} // namespace SkyBuild::Navmesh::NativeCutAudit
