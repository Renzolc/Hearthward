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
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace SkyBuild::Terrain::Grass {
// Original renderer uploads, kept separate from the terrain-adjusted GPU data.
// Tracks whole valid records across partial uploads and GPU compaction copies.
struct BufferShadow {
  std::size_t stride;
  std::vector<std::byte> source, gpu;
  std::vector<bool> valid;
  static constexpr std::size_t BlockRecords = 256;
  std::vector<std::uint64_t> changed;
  std::uint64_t epoch{1};
  BufferShadow(std::size_t size, std::size_t stride)
      : stride(stride), source(size), gpu(size), valid(size / stride),
        changed((size / stride + BlockRecords - 1) / BlockRecords) {}
  void Mark(std::size_t offset, std::size_t size) {
    ++epoch;
    if (size)
      std::fill(changed.begin() + offset / stride / BlockRecords,
                changed.begin() +
                    ((offset + size - 1) / stride / BlockRecords) + 1,
                epoch);
  }
  bool Write(std::size_t offset, std::size_t size, const void *bytes) {
    if (!bytes || offset > source.size() || size > source.size() - offset ||
        offset % stride || size % stride)
      return false;
    std::memcpy(source.data() + offset, bytes, size);
    std::memcpy(gpu.data() + offset, bytes, size);
    std::fill(valid.begin() + offset / stride,
              valid.begin() + (offset + size) / stride, true);
    Mark(offset, size);
    return true;
  }
  bool Copy(std::size_t dest, const BufferShadow &from, std::size_t start,
            std::size_t size) {
    if (stride != from.stride || dest % stride || start % stride ||
        size % stride || dest > source.size() || size > source.size() - dest ||
        start > from.source.size() || size > from.source.size() - start)
      return false;
    const std::vector<bool> known(from.valid.begin() + start / stride,
                                  from.valid.begin() + (start + size) / stride);
    std::memmove(source.data() + dest, from.source.data() + start, size);
    std::memmove(gpu.data() + dest, from.gpu.data() + start, size);
    std::copy(known.begin(), known.end(), valid.begin() + dest / stride);
    Mark(dest, size);
    return true;
  }
};
} // namespace SkyBuild::Terrain::Grass
