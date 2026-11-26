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
#include <map>
#include <memory>
#include <mutex>

namespace SkyBuild::Terrain {
// Cache keys never keep source textures or materials alive. Chunks own the
// returned record; expired entries are pruned on subsequent acquisitions.
template <class Key, class Value> class WeakMaterialCache {
  std::mutex mutex;
  std::map<Key, std::weak_ptr<Value>> entries;

public:
  template <class Create>
  std::shared_ptr<Value> Acquire(const Key &key, Create &&create) {
    {
      std::lock_guard guard(mutex);
      if (const auto it = entries.find(key); it != entries.end())
        if (auto value = it->second.lock())
          return value;
    }
    // Native material setup may invoke external hooks; keep it outside locks.
    auto value = create();
    if (!value)
      return {};
    std::lock_guard guard(mutex);
    if (const auto it = entries.find(key); it != entries.end())
      if (auto existing = it->second.lock())
        return existing;
    std::erase_if(entries,
                  [](const auto &entry) { return entry.second.expired(); });
    entries[key] = value;
    return value;
  }
};
} // namespace SkyBuild::Terrain
