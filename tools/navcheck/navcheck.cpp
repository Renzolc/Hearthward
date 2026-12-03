// Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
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
// SPDX-License-Identifier: GPL-3.0-or-later
// Offline harness: runs the vendored SkyBuild navmesh generation (the same Build/GenerateRecast/
// AssignConnectedOwners code the DLL runs on its worker thread) on a lair's real collision triangles
// over a Skyrim-like flat native navmesh, then checks connectivity of the result.
#include "navmesh/generation/MeshBuilder.h"
#include "navmesh/generation/recast/RecastBuilder.h"
#include "navmesh/generation/recast/SceneGeometry.h"
#include "navmesh/generation/SurfaceOwnership.h"
#include <cstdio>
#include <cmath>
#include <fstream>
#include <queue>
#include <map>
#include <cstdlib>
using namespace SkyBuild::Navmesh;
static Mesh FlatGround(float z, float half, float step) {
  Mesh m; int n = int(2 * half / step);
  for (int j = 0; j <= n; ++j) for (int i = 0; i <= n; ++i) m.vertices.push_back({-half + i * step, -half + j * step, z});
  auto V = [&](int i, int j) { return std::uint32_t(j * (n + 1) + i); };
  for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) {
    m.triangles.push_back({{V(i, j), V(i + 1, j), V(i + 1, j + 1)}, {-1, -1, -1}, 0, {}});
    m.triangles.push_back({{V(i, j), V(i + 1, j + 1), V(i, j + 1)}, {-1, -1, -1}, 0, {}});
  }
  // neighbours via shared edges
  std::map<std::pair<std::uint32_t, std::uint32_t>, std::pair<int, int>> E;
  for (int t = 0; t < (int)m.triangles.size(); ++t) for (int e = 0; e < 3; ++e) {
    auto a = m.triangles[t].vertices[e], b = m.triangles[t].vertices[(e + 1) % 3];
    auto k = std::minmax(a, b); auto it = E.find({k.first, k.second});
    if (it == E.end()) E[{k.first, k.second}] = {t, e};
    else { m.triangles[t].neighbors[e] = it->second.first; m.triangles[it->second.first].neighbors[it->second.second] = t; }
  }
  for (std::uint32_t t = 0; t < m.triangles.size(); ++t) m.triangles[t].source = {0x00ABC001u, t};
  return m;
}
static int Locate(const Mesh &m, float x, float y, float zlo, float zhi, float *zout) {
  int best = -1; float bz = -1e9f;
  for (int t = 0; t < (int)m.triangles.size(); ++t) {
    const auto &a = m.vertices[m.triangles[t].vertices[0]], &b = m.vertices[m.triangles[t].vertices[1]], &c = m.vertices[m.triangles[t].vertices[2]];
    float d = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y); if (std::fabs(d) < 1e-6f) continue;
    float u = ((x - a.x) * (c.y - a.y) - (c.x - a.x) * (y - a.y)) / d, v = ((b.x - a.x) * (y - a.y) - (x - a.x) * (b.y - a.y)) / d;
    if (u < -1e-4f || v < -1e-4f || u + v > 1 + 1e-4f) continue;
    float z = a.z + u * (b.z - a.z) + v * (c.z - a.z);
    if (z >= zlo && z <= zhi && z > bz) { bz = z; best = t; }
  }
  if (zout) *zout = bz; return best;
}
int main(int argc, char **argv) {
  if (argc < 4) { std::fprintf(stderr, "usage: harness tri ground checks.txt [out.obj]\n"); return 2; }
  std::ifstream f(argv[1], std::ios::binary); std::uint32_t n; f.read((char *)&n, 4);
  std::vector<float> T(n * 9); f.read((char *)T.data(), n * 36);
  const float ground = std::stof(argv[2]);
  // 0.21.0 compound gate: a bigger flat ground, the start outside the palisade's gate, a larger footprint budget
  auto envf = [](const char *k, float d) { const char *v = std::getenv(k); return v ? std::stof(v) : d; };
  const float HALF = envf("HALF", 2048), START_Y = envf("START_Y", -1800);
  const int MAXQ = (int)envf("MAXQ", 256 * 256);
  auto scene = std::make_shared<RecastSceneGeometry>();
  auto base = std::make_shared<Baseline>(); base->formID = 0x00ABC001u; base->mesh = FlatGround(ground, HALF, 256);
  scene->ground.push_back(base);
  // collision as large-triangle compressed shapes (game units, identity transform), <= 60000 vertices each
  float minx = 1e9, miny = 1e9, maxx = -1e9, maxy = -1e9;
  for (std::uint32_t s = 0; s < n; s += 20000) {
    CollisionGeometry g; g.kind = CollisionGeometry::Kind::Compressed; g.compressed.error = 1; g.sourceFormID = 0xFF000800u + s;
    for (std::uint32_t t = s; t < std::min(n, s + 20000); ++t) {
      CompressedGeometry::BigTriangle bt;
      for (int k = 0; k < 3; ++k) { float x = T[t*9+k*3], y = T[t*9+k*3+1], z = T[t*9+k*3+2];
        minx = std::min(minx, x); maxx = std::max(maxx, x); miny = std::min(miny, y); maxy = std::max(maxy, y);
        bt.indices[k] = (std::uint16_t)g.compressed.bigVertices.size(); g.compressed.bigVertices.push_back({x, y, z}); }
      g.compressed.bigTriangles.push_back(bt);
    }
    scene->collisions.push_back(std::move(g));
  }
  BuildInput in; in.revision = 1; in.sceneGeometry = scene; in.originals.push_back(base);
  in.sampledBounds = BuildInput::Bounds{-HALF, -HALF, HALF, HALF};
  const float R = 16;  // AGENT_RADIUS in RuntimeNavmesh.cpp
  auto plan = PlanFootprints({{minx - R, miny - R, maxx + R, maxy + R}}, in.sampledBounds, 16, MAXQ);
  if (!plan.Valid()) { std::printf("PLAN_FAIL %s\n", plan.error.c_str()); return 1; }
  in.footprints = plan.regions;
  if (std::getenv("RAW")) {
    auto raw = GenerateRecast(in);
    std::printf("raw recast: %s %zu tris\n", raw.error.c_str(), raw.mesh.triangles.size());
    std::ofstream o(std::getenv("RAW")); for (auto &v : raw.mesh.vertices) o << "v " << v.x << ' ' << v.y << ' ' << v.z << '\n';
    for (auto &tr : raw.mesh.triangles) o << "f " << tr.vertices[0]+1 << ' ' << tr.vertices[1]+1 << ' ' << tr.vertices[2]+1 << " # 1\n";
  }
  auto res = Build(in, {}, GenerateRecast);
  if (!res.Valid()) { std::printf("BUILD_FAIL %s\n", res.error.c_str()); return 1; }
  std::map<std::uint32_t, std::size_t> counts{{base->formID, base->mesh.triangles.size()}};
  auto own = AssignConnectedOwners(res.mesh, counts);
  std::printf("built: %zu vertices %zu triangles (baseline %zu); source tris %zu; ownership %s, new forms %zu\n",
              res.mesh.vertices.size(), res.mesh.triangles.size(), base->mesh.triangles.size(),
              res.sourceGeometry ? res.sourceGeometry->triangles.size() : 0, own.Valid() ? "OK" : own.error.c_str(), own.newFormComponents.size());
  // BFS from the far ground
  float z; int start = Locate(res.mesh, 0, START_Y, ground - 8, ground + 8, &z);
  std::vector<int> seen(res.mesh.triangles.size(), 0); std::queue<int> q; if (start >= 0) { q.push(start); seen[start] = 1; }
  while (!q.empty()) { int t = q.front(); q.pop(); for (int nb : res.mesh.triangles[t].neighbors) if (nb >= 0 && !seen[nb]) { seen[nb] = 1; q.push(nb); } }
  std::ifstream cf(argv[3]); std::string name; float x, y, zlo, zhi, ring; int ok = 0, all = 0;
  while (cf >> name >> x >> y >> zlo >> zhi >> ring) {
    float zz; int t = Locate(res.mesh, x, y, zlo, zhi, &zz); bool r = t >= 0 && seen[t];
    for (float rr = 32; !r && ring > 0 && rr <= ring; rr += 16)
      for (int a = 0; a < 24 && !r; ++a) { float px = x + rr * std::cos(a * 0.2618f), py = y + rr * std::sin(a * 0.2618f);
        int u = Locate(res.mesh, px, py, zlo, zhi, &zz); if (u >= 0 && seen[u]) { r = true; t = u; } }
    ++all; ok += r;
    std::printf("  %-28s (%7.1f,%7.1f) z[%6.1f,%6.1f]: %s%s\n", name.c_str(), x, y, zlo, zhi, t < 0 ? "no navmesh" : (r ? "REACHABLE z=" : "island z="), t < 0 ? "" : std::to_string(zz).c_str());
  }
  std::printf("RESULT %d/%d reachable from the outside ground\n", ok, all);
  if (argc > 4) { std::ofstream o(argv[4]); for (auto &v : res.mesh.vertices) o << "v " << v.x << ' ' << v.y << ' ' << v.z << '\n';
    for (std::size_t t = 0; t < res.mesh.triangles.size(); ++t) { auto &tr = res.mesh.triangles[t]; o << "f " << tr.vertices[0]+1 << ' ' << tr.vertices[1]+1 << ' ' << tr.vertices[2]+1 << " # " << seen[t] << '\n'; } }
  return ok == all ? 0 : 3;
}
