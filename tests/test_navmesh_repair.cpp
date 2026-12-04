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

// Host test for the 0.24.5 authored-navmesh repair: a local edge whose neighbour does not link back becomes a border edge in the working
// copy, the audit then passes, reciprocal edges are untouched, and out-of-range links are still left for the audit to reject.
// Build/run: tests/run_tests.sh
#include "navmesh/generation/AuthoredTopology.h"
#include <cstdio>

using namespace SkyBuild::Navmesh;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static AuthoredMesh Square()
{
    // two triangles sharing the edge 0-2: t0 = (0,1,2), t1 = (0,2,3)
    AuthoredMesh m;
    m.formID = 0x401B42B;
    m.vertices = { { 0, 0, 0 }, { 1, 0, 0 }, { 1, 1, 0 }, { 0, 1, 0 } };
    AuthoredTriangle a, b;
    a.vertices = { 0, 1, 2 };
    b.vertices = { 0, 2, 3 };
    a.edges = { 0xFFFF, 0xFFFF, 1 };  // edge 2 = vertices 2 -> 0
    b.edges = { 0, 0xFFFF, 0xFFFF };  // edge 0 = vertices 0 -> 2
    m.triangles = { a, b };
    return m;
}

int main()
{
    {
        auto m = Square();
        std::map<std::uint32_t, AuthoredMesh> one{ { m.formID, m } };
        CHECK(AuditAuthoredTopology(one).Valid());
        CHECK(RepairNonReciprocalLocalEdges(m) == 0);
        CHECK(m == Square());
    }
    {
        auto m = Square();
        m.triangles[1].edges[0] = 0xFFFF;  // t1 no longer links back to t0
        std::map<std::uint32_t, AuthoredMesh> one{ { m.formID, m } };
        CHECK(!AuditAuthoredTopology(one).Valid());
        CHECK(RepairNonReciprocalLocalEdges(m) == 1);
        CHECK(m.triangles[0].edges[2] == 0xFFFF);
        CHECK(m.triangles[1].edges[0] == 0xFFFF);
        std::map<std::uint32_t, AuthoredMesh> fixed{ { m.formID, m } };
        CHECK(AuditAuthoredTopology(fixed).Valid());
        CHECK(RepairNonReciprocalLocalEdges(m) == 0);
    }
    {
        auto m = Square();
        m.triangles[1].edges[0] = 1;  // points at itself with the wrong vertices
        CHECK(RepairNonReciprocalLocalEdges(m) == 2);  // t1's bad edge, then t0's now one-sided edge
        std::map<std::uint32_t, AuthoredMesh> fixed{ { m.formID, m } };
        CHECK(AuditAuthoredTopology(fixed).Valid());
    }
    {
        auto m = Square();
        m.triangles[0].edges[2] = 77;  // out of range: not repaired, still rejected
        CHECK(RepairNonReciprocalLocalEdges(m) == 1);  // only t1's now one-sided edge
        CHECK(m.triangles[0].edges[2] == 77);
        std::map<std::uint32_t, AuthoredMesh> one{ { m.formID, m } };
        CHECK(!AuditAuthoredTopology(one).Valid());
    }
    {
        // two meshes joined by one portal pair; mesh A's portal leads to a triangle that mesh B does not have
        AuthoredMesh a = Square(), b = Square();
        a.formID = 0xA;
        b.formID = 0xB;
        a.triangles[0].flags |= 1U;  // edge 0 of a.t0 is external
        a.triangles[0].edges[0] = 0;
        a.portals.push_back({ 0, 0xB, 9, 0 });  // B has 2 triangles: 9 does not exist
        b.triangles[1].flags |= 2U;  // edge 1 of b.t1 is external and leads back to a.t0
        b.triangles[1].edges[1] = 0;
        b.portals.push_back({ 0, 0xA, 0, 0 });
        std::map<std::uint32_t, AuthoredMesh> g{ { 0xA, a }, { 0xB, b } };
        CHECK(!AuditAuthoredTopology(g).Valid());
        std::map<std::uint32_t, std::size_t> rep;
        CHECK(RepairDanglingPortalDestinations(g, &rep) == 2);  // a's edge, and b's edge back at it
        CHECK(rep[0xA] == 1 && rep[0xB] == 1);
        CHECK(g[0xA].triangles[0].edges[0] == 0xFFFF && !(g[0xA].triangles[0].flags & 1U));
        CHECK(g[0xB].triangles[1].edges[1] == 0xFFFF && !(g[0xB].triangles[1].flags & 2U));
        CHECK(AuditAuthoredTopology(g).Valid());
        CHECK(RepairDanglingPortalDestinations(g) == 0);
    }
    {
        // a good reciprocal portal pair is left alone
        AuthoredMesh a = Square(), b = Square();
        a.formID = 0xA;
        b.formID = 0xB;
        a.triangles[0].flags |= 1U;
        a.triangles[0].edges[0] = 0;
        a.portals.push_back({ 0, 0xB, 1, 0 });
        b.triangles[1].flags |= 2U;
        b.triangles[1].edges[1] = 0;
        b.portals.push_back({ 0, 0xA, 0, 0 });
        std::map<std::uint32_t, AuthoredMesh> g{ { 0xA, a }, { 0xB, b } };
        const auto before = g;
        CHECK(RepairDanglingPortalDestinations(g) == 0);
        CHECK(g == before);
    }
    std::printf(fails ? "FAILED: %d failure(s)\n" : "PASSED: 0 failure(s)\n", fails);
    return fails ? 1 : 0;
}
