# Third-party notices

Renzo-Hearthward as a whole is GPL-3.0-or-later since 0.5.0 (see `COPYRIGHT.md` and `LICENSE`).
That is the only license for this repository and its releases.

- **SkyBuild** by Sokco (https://github.com/Sokco/SkyBuild, Nexus 196275, upstream commit 802b7a1),
  GPL-3.0-or-later. Copyright (C) 2026 sokco816. Its terrain subsystem (`src/terrain`) is included,
  modified, in `src/skybuild/terrain` and linked into `Renzo-Hearthward.dll`: native terrain chunk
  meshes and collision (MOPP), landscape sampling, the density field and level edits, the
  edited-terrain load-recovery hook, grass clearing and grass re-heighting. Modified files carry a
  notice; changes are listed in `src/skybuild/README.md`.
  0.16.4: its runtime navmesh (`src/navmesh`: Recast generation from collision, stitching into the
  cell's own navmesh, native publication, the per-cell cache) is included, lightly modified, in
  `src/skybuild/navmesh` and linked into `Renzo-Hearthward.dll`.
- **Recast** (recastnavigation 1.6.0, https://github.com/recastnavigation/recastnavigation, tag v1.6.0,
  commit 6dc1667) by Mikko Mononen, zlib license, in `third_party/recast` (unmodified; the `Recast`
  library only, as SkyBuild uses it through vcpkg). License: `third_party/recast/License.txt`.
- **MC33++ 5.4** by David E. Vega M. (https://github.com/dvega68/MC33_cpp_library, commit 252dabd), MIT,
  in `third_party/mc33` (unmodified, as vendored by SkyBuild). License: `third_party/mc33/LICENSE.txt`.
- **MinHook** by Tsuda Kageyu (https://github.com/TsudaKageyu/minhook, commit 8af6b4a), BSD-2-Clause,
  in `third_party/minhook` (unmodified). License: `third_party/minhook/LICENSE.txt`.
- **CommonLibSSE-NG** (https://github.com/alandtse/CommonLibSSE-NG) is statically linked. GPL-3.0-or-later
  with its Modding Exception and GPL-3.0 Linking Exception; see its `COPYING.txt` and `EXCEPTIONS.md`.
- **SKSE Menu Framework 3 API header** (`SKSEMenuFramework.h`) by Thiago099 / QTR-Modding
  (https://github.com/QTR-Modding/SKSE-Menu-Framework-3-API, commit 1dcb701), LGPL-2.1, in
  `third_party/skse-menu-framework` (unmodified). License: `third_party/skse-menu-framework/LICENSE`. It loads
  SKSE Menu Framework (optional runtime dependency) at run time; no Menu Framework code is linked in.
- **spdlog**, **fmt** (MIT), pulled in through CommonLibSSE-NG's dependencies.
- **Survival Mode Improved** (optional runtime dependency) is called only through its registered Papyrus function by name. No SMI code is included.
- **Wintersun - Faiths of Skyrim** (optional runtime dependency) is referenced only by plugin name and form ID for its shrine activators (centre-shrine choices). No Wintersun files are included.
- **Campfire** (optional runtime dependency) is looked up by plugin name and form ID. No Campfire files are included.
- **Simple Hunting Overhaul** and **Survival Mode** (optional runtime dependencies, 0.7.0 Hunter's Camp) are looked up by plugin name and form ID (skinning-time globals; the raw-meat list and hunger effect). No files from either are included.
- **Tentapalooza** inspired the mod. From 0.3.0 to 0.16.0 the dome STATs referenced its mesh `Ruse\necrosphere.nif` by path (never included); since 0.16.1 they use Hearthward's own mesh.

The Nexus archive carries `SKSE/Plugins/Renzo-Hearthward-licenses/` with the GPL text, this file,
the MC33++, MinHook and SKSE Menu Framework header licenses, and `SOURCE.txt` saying where the complete corresponding source is.
