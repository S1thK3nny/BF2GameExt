# BF2GameExt

A DLL extension for Star Wars Battlefront II (2005) that exposes new modding capabilities by hooking into the game engine at runtime. It adds custom Lua functions, ODF properties, HUD events, loading screen parameters, bug fixes, and engine limit extensions, on the Modtools, Steam and GOG builds.

<img width="800" height="450" alt="Prone" src="docs/images/Prone.webp" />

**Playing with it**

- **[Features](docs/user/FEATURES.md)** - everything it adds and fixes
- **[Configuration](docs/user/CONFIGURATION.md)** - `BF2GameExt.ini` reference
- **[Controller](docs/user/CONTROLLER.md)** - gamepad bindings, inputs and actions
- **[Troubleshooting](docs/user/TROUBLESHOOTING.md)** - it did not load, or a feature does nothing
- **[Changelog](CHANGELOG.md)** - what changed in each release
- **[Roadmap](ROADMAP.md)** - planned work, and what will not be attempted

**Modding with it**

- **[Tutorials](docs/tutorials/README.md)** - step-by-step guides with munge-ready example assets
- **[Lua API](docs/user/LUA_API.md)** - functions callable from mission scripts
- **[ODF Properties](docs/user/ODF_PROPERTIES.md)** - custom properties for soldier, weapon, ordnance and vehicle classes
- **[Acklay Creatures](docs/user/ACKLAY.md)** - `IsAcklay` creature switches: check sphere, melee stop distance, footsteps
- **[Loading Screen](docs/user/LOADING_SCREEN.md)** - custom loading screen parameters
- **[HUD System](docs/user/HUD.md)** - new HUD events, `TransformNumberMath` and `FillFrom` for `.hud` files
- **[HUD Properties](docs/user/HUD_PROPERTIES.md)** - every event, property and transform parameter added to `.hud` files


## Installation

1. Download the latest release zip.
2. Open it. Inside you get a `GameData` folder, `LICENSE.txt` and `README.txt`.
3. Drag `GameData` onto your Star Wars Battlefront II folder - the one that already contains a `GameData` - and let Windows merge it.

That is the whole install. Launch the game normally.

A simple drag and drop patch. To switch it off, set `Enabled=0` in `GameData\BF2GameExt.ini`; the game then runs fully stock with the files still in place.

Works with Steam, GOG and Modtools builds. Compatible with other dinput8 proxy DLLs such as ReShade via automatic chain-loading.

**The game executable must be the clean original.** BF2GameExt patches the exe in memory at launch and expects stock bytes, so an executable that has already been modified by another patcher, whether it's MemExt, a no-CD exe or an older hex-edited copy. Any of these will very likely make the patches fail to apply and features silently do nothing. If yours has been patched before, restore the original executable first (verify the game files on Steam, reinstall on GOG, or copy `BattlefrontII.exe` back from a fresh install).

If it does not seem to be running, see [Troubleshooting](docs/user/TROUBLESHOOTING.md).

## Goal

Fully reverse-engineer Star Wars Battlefront II (2005) and produce a complete Ghidra decompilation of the game engine - then use that knowledge to push the boundaries of what's possible in SWBF2 modding. Re-enable cut features, fix long-standing engine bugs, and add entirely new capabilities through the game's existing Lua and ODF systems.

Aspyr's Classic Collection, outsourced to Dragons Lake Entertainment, failed to deliver even basic fixes the community had been requesting for years, while simultaneously taking from modders without credit. Every feature listed in [Features](docs/user/FEATURES.md) was achieved by patching raw assembly in a 20-year-old binary without source code access. Consider what a studio with the actual source code could have accomplished in a single afternoon and then ask why they didn't.

## Compatibility

Three builds are supported: 
- **Modtools** (from the official mod tools)
- **[Steam](https://store.steampowered.com/app/6060)**
- **[GOG](https://www.gog.com/en/game/star_wars_battlefront_ii)**

Steam and GOG here mean the 2017 update. The original 2006 executable (v1.1), which some GOG installs and the SWBFSpy exe still use, is not supported; see [Troubleshooting](docs/user/TROUBLESHOOTING.md#i-have-the-gog-version-and-it-says-it-cannot-identify-the-executable).

A runtime build-dispatch layer resolves per-build addresses, so features light up per executable as their addresses are derived. Binary patches apply everywhere; hook-based features are ported build by build.

| Area | Modtools | Steam | GOG |
|------|:--------:|:-----:|:---:|
| Engine limit extensions | ✅ | ✅ | ✅ |
| Engine and rendering fixes | ✅ | ✅ | ✅ |
| Retail-only fixes (screenshot, error dialog, game logging) | n/a | ✅ | ✅ |
| Modtools-only fixes (map queue, sound warnings) | ✅ | n/a | n/a |
| Lua API | ✅ | ✅ | ✅ |
| Prone stance | ✅ | ✅ | ✅ |
| First-person animation banks and FP sprint | ✅ | ✅ | ✅ |
| Soldier and weapon systems | ✅ | ✅ | ✅ |
| Vehicle fixes (carrier, droideka, hover, view toggle) | ✅ | ✅ | ✅ |
| Flyer boost animation | ✅ | ✅ | ✅ |
| Aim assist | ✅ | ✅ | ✅ |
| Gamepad bindings and rumble | ✅ | ✅ | ✅ |
| Loading screen system | ✅ | ✅ | ✅ |
| HUD events, `TransformNumberMath`, `FillFrom` | ✅ | ✅ | ✅ |
| Grappling hook *(experimental)* | ✅ | ❌ | ❌ |
| Additional debug console commands | ✅ | n/a | n/a |

## Where to get it

The only official downloads are the [GitHub releases page](https://github.com/S1thK3nny/BF2GameExt/releases) and the ModDB page. Every release publishes a SHA-256 for the zip, so you can check yours against it.

The licence is MIT, so anyone may fork and redistribute this. A third-party build is simply not this project: verify it yourself and report anything wrong with it to whoever built it.

## Building from Source

Requirements:
- Visual Studio 2022 (v143 toolset)
- Windows 10 SDK
- C++20

```
git clone https://github.com/S1thK3nny/BF2GameExt.git
```

Open `BF2GameExt.sln` and build the solution. Output goes to `bin\Debug\` or `bin\Release\`: `dinput8.dll` from the DInput8Proxy project and `BF2GameExt.dll` from PatcherDLL.

To produce a release zip, run `python tools/package_release.py`. It does a clean Release build, checks the version stamped into each binary against `version.h`, and writes `dist/BF2GameExt-<version>.zip` with the install layout above.

### Project Structure

```
DInput8Proxy/src/    DInput8 proxy loader (dinput8.dll)
PatcherDLL/src/
  core/               Entry point, patching, address registry, resolve helpers
  entity/             EntitySoldier, EntityFlyer, cloth collision fixes
  weapon/             Grappling hook, disguise model override
  render/             Particle fixes and density, HUD widescreen, screenshot and water fixes
  lua/                Lua API hooks and custom function registration
  loading_screen/     Loading screen system (config, renderer, lifecycle)
  shell/              Galactic Conquest visual limit extensions
  debug_commands/     Console commands
  controller/         Controller support, aim assist, rumble
  util/               File helpers, slim_vector, class limit patch, INI config/registry
dist/                 Default BF2GameExt.ini (generated by generate_ini.py)
docs/user/            User documentation
docs/RE/              Reverse-engineering research notes
```

## Contributors

- **[PrismaticFlower](https://github.com/PrismaticFlower)** - Author of the original project this was forked from. Creator of numerous essential tools for the BF2 modding community.
- **[phantom567459](https://github.com/phantom567459)** - BF1 engine research and decompilation. His work on the BF1 binary made the loading screen system possible.
- **[Ryan Hank](https://github.com/RJP1992)** - Reverse engineering, decompilation, implementation.
- **[S1thK3nny](https://github.com/S1thK3nny)** - Reverse engineering, decompilation, implementation.

> Built with AI assistance.
