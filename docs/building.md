# Building and testing

## Prerequisites

- Visual Studio 2022 with the "Desktop development with C++" workload (MSVC v143, Windows 10/11 SDK, Test Adapter for Google Test).
- vcpkg, cloned and bootstrapped, with `vcpkg integrate install` run once. Dependencies (nlohmann/json, GoogleTest) come from `vcpkg.json` and are installed automatically on the first build (manifest mode).

## Command line

From the repo root (PowerShell):

```powershell
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" Dungeon.sln /p:Configuration=Debug /p:Platform=x64 /m
.\bin\x64\Debug\DungeonTests.exe
```

Use `/p:Configuration=Release` and `.\bin\x64\Release\...` for a release build. The game is `.\bin\x64\Debug\Dungeon.exe` (WASD to move, Esc to quit).

Outputs go to `bin\x64\<Configuration>\`, intermediates to `obj\`, vcpkg packages to `vcpkg_installed\` (all git-ignored).

## Visual Studio

Open `Dungeon.sln`, pick `x64`, build. Tests appear in Test Explorer through the Google Test adapter.

## Layout and conventions

- `Directory.Build.props` holds the shared strict flags (`/std:c++20 /W4 /permissive- /WX`, x64) and enables vcpkg manifest mode for every project.
- `src/DungeonCore/` is the rules library, one folder per module (`Core`, `Data`, `World`, `Entities`, `Combat`, `Items`, `Magic`, `Game`). It must not include Win32 headers. Include paths are rooted here: `#include "World/Floor.h"`.
- `src/Dungeon/` is the console executable (Win32 rendering in `Console/`, input in `Input/`, drawing the snapshot in `View/`).
- `tests/DungeonTests/` holds GoogleTest tests, mirroring the module folders (`Game/MovementTests.cpp`, ...). `Support/TestGame.h` builds a seeded `Game` for tests.
- `data/` holds the game data (JSON). The build copies it to `bin\x64\<Configuration>\data\`, where `Dungeon.exe` loads it at startup; invalid data stops startup with a message naming the file and field. Loading lives in `src/DungeonCore/Data/` (`loadContent` / `loadContentDirectory` -> `ContentSet`, errors are `ContentError`); `config.json` fills `Settings`.
- Test fixtures live in `tests/DungeonTests/Fixtures/<name>/*.json` and are copied to `bin\x64\<Configuration>\testdata\fixtures\` (the real `data/` goes to `testdata\game\`). Tests build a `Game` from them with `makeGameFromFixture("<name>")`, or from inline JSON with `makeGameFromContent(...)` / `makeGameFromConfigJson(...)` (`Support/TestGame.h`).
- The `.vcxproj` files use wildcards (`**\*.cpp`, `**\*.h`), so new source and test files are picked up without editing project files.
