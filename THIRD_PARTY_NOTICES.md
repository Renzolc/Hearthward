# Third-party notices

Hearthward's own source code is MIT licensed (see `LICENSE`).

- **CommonLibSSE-NG** (https://github.com/alandtse/CommonLibSSE-NG) is statically linked. GPL-3.0-or-later with its Modding Exception and GPL-3.0 Linking Exception; see its `COPYING.txt` and `EXCEPTIONS.md`.
- **spdlog**, **fmt** (MIT), pulled in through CommonLibSSE-NG's dependencies.
- **Survival Mode Improved** (optional runtime dependency) is called only through its registered Papyrus function by name. No SMI code is included.
- **Tentapalooza** (optional runtime dependency for the M0 dome visual) is referenced only by mesh path. No Tentapalooza files are included.
