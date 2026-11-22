# Credits

Inspired by Tentapalooza. Since 0.3.0 the force-field dome uses Tentapalooza's sphere, `Ruse\necrosphere.nif`
(by Ruse), referenced by path only. It is not included; install Tentapalooza's assets to see the dome.

Ground shaping and the grass re-registration (0.3.0) follow the technique of **SkyBuild** (Nexus 196275).
SkyBuild edits terrain heights, rebuilds the rendered and collision ground, and re-registers grass groups so
that Community Shaders recaptures them. Hearthward's implementation (`src/Terrain.cpp`, `src/Ground.cpp`) is
written from scratch. No SkyBuild code is copied, linked or included.

Everything else in the lairs is a vanilla, Dawnguard or Dragonborn form placed by reference, or one of
Wintersun's shrine activators, looked up at runtime when Wintersun is installed.

Built on CommonLibSSE-NG, SKSE and Address Library for SKSE Plugins. Warmth uses the public
`SurvivalModeImprovedApi.RestoreColdLevel` Papyrus function from Survival Mode Improved when it is installed.
