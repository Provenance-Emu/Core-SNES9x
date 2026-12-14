# Core-SNES9x

Static [Snes9x](https://github.com/snes9xgit/snes9x) engine for Apple
platforms, built for [Provenance](https://provenance-emu.com), the
multi-system emulator for iPhone, iPad and Apple TV
([App Store](https://apps.apple.com/us/app/provenance-app/id1596862805),
[source](https://github.com/Provenance-Emu/Provenance)). It plays Super
Nintendo / Super Famicom games, including Super FX, SA-1, DSP and other
enhancement-chip cartridges.

Provenance's Swift and Objective-C++ wrappers live in the Provenance repository.
This repository builds only the emulator engine.

## Use

Add `https://github.com/Provenance-Emu/Core-SNES9x.git` at an exact version and
depend on the `libsnes9x` product. Snes9x is C++, so include its headers from
C++ or Objective-C++: `#include <libsnes9x/snes9x.h>`, `<libsnes9x/memmap.h>`,
`<libsnes9x/apu/apu.h>` and so on, with the engine's own tree under
`libsnes9x/`. Add `.linkedLibrary("z")` and `.linkedLibrary("c++")` to the
consuming target.

The frontend implements Snes9x's port functions (`S9xDeinitUpdate`,
`S9xOpenSnapshotFile`, `S9xGetDirectory`, `S9xPollButton` and the rest;
`smoke/main.cpp` has the full list).

| Platform | Minimum OS | Architectures |
| --- | --- | --- |
| iOS | 17 | arm64 device, arm64 and x86_64 simulator |
| tvOS | 17 | arm64 device, arm64 and x86_64 simulator |
| macOS | 14 | arm64 and x86_64 |
| Mac Catalyst | 17 | arm64 and x86_64 |
| visionOS | 1 | arm64 device and simulator |
| watchOS | 9 | arm64_32 device, arm64 and x86_64 simulator |

## Layout

- `snes9x/`: submodule, Provenance's fork of Snes9x
  ([snes9x](https://github.com/Provenance-Emu/snes9x), branch
  `Provenance/master`), pinned in `engine.json`.
- `engine.json`: source allowlist, compiler flags, exported headers.
- `smoke/main.cpp`: test program. It boots a generated SNES program, checks the
  picture and the sound rate, and checks that a loaded save state replays the
  same frames.

## Build and release

The build and release tooling is shared by every `Core-*` repository and lives
in [Provenance-Emu/.github](https://github.com/Provenance-Emu/.github/tree/main/scripts/core),
at the commit pinned in `.github/workflows/package.yml`.

1. Update the submodule and `engine.json` together.
2. Merge to `master`. **Package XCFramework** builds every slice, links the
   test program for every architecture, runs it on macOS and again as a SwiftPM
   consumer, then releases that exact ZIP as the next patch version.

A merge that changes only CI, docs or `smoke/` releases nothing. For a minor or
major version, run **Package XCFramework** by hand on `master` with the tag
(`vMAJOR.MINOR.PATCH`); later merges count up from it. The first release,
v0.1.0, needs this once.

The release commit points `Package.swift` at the new archive and carries the
tag. It sits on no branch, so `Package.swift` on `master` keeps naming an older
release; depend on a version tag, not on the branch.

## License

Snes9x is distributed under its own license, in `snes9x/LICENSE`, which
forbids commercial use without the authors' permission. The file ships inside
the XCFramework.
