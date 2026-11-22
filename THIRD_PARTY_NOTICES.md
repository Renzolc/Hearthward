# Third-party notices

Hearthward's own source code is MIT licensed (see `LICENSE`).

- **CommonLibSSE-NG** (https://github.com/alandtse/CommonLibSSE-NG) is statically linked. GPL-3.0-or-later with its Modding Exception and GPL-3.0 Linking Exception; see its `COPYING.txt` and `EXCEPTIONS.md`.
- **spdlog**, **fmt** (MIT), pulled in through CommonLibSSE-NG's dependencies.
- **Survival Mode Improved** (optional runtime dependency) is called only through its registered Papyrus function by name. No SMI code is included.
- **Wintersun - Faiths of Skyrim** (optional runtime dependency) is referenced only by plugin name and form ID for its shrine activators (centre-shrine choices). No Wintersun files are included.
- **Tentapalooza** inspired the mod. Since 0.3.0 the dome STATs reference its mesh `Ruse\necrosphere.nif` by path; the mesh is not included.
- **SkyBuild** (Nexus 196275, GPL-3.0): technique reference only for ground shaping and grass re-registration. No SkyBuild code or assets are included.
