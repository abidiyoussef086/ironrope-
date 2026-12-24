# Ironrope (codename)

Original 3D wrestling career and sandbox game. Unreal Engine 5.9, C++, Windows and Linux. The design and schedule are in [Docs/PLAN.md](Docs/PLAN.md).

**Current state:** increment 3, wrestler select, then a singles match against the AI. Fighters are jointed placeholder figures posed in code. All sound is generated in code, so there are no audio files.

## Controls

| Keyboard | Gamepad (Xbox) | Standing | Close to an opponent on the floor |
|---|---|---|---|
| Arrow keys | Left stick | Move; push against the ropes to climb out or in | Move |
| A | X | Attack; the third hit in a row knocks down | Armlock |
| S | A | Grapple and throw; pressed just before a hit, reverses it | Choke |
| T | Y | Taunt; the next hit does 50% more damage | Back stretch |
| Z | Right trigger | Hold to run; attack while running to knock down | Leglock |
| X | B | | Pin |
| Space | Left trigger | Hold to refill the purple stamina bar | |

Tap Space to kick out, escape a hold or get up faster.

| Keyboard | Gamepad (Xbox) | Wrestler select | Match |
|---|---|---|---|
| Left, Right | Left stick | Change wrestler | |
| Enter | Start | Confirm (S or gamepad A also works) | Restart |
| X | B | Back to your own wrestler | |
| Backspace | Left bumper | | Return to wrestler select |
| Escape | | Quit | Return to wrestler select |
| Tab | Back | Change company | Change company and restart |
| G | | Graphics quality | Graphics quality |
| M | | Mute | Mute |

## Set up

Both systems need Unreal Engine 5.9 and Git LFS. In the project folder:

    git init -b main
    git lfs install

**Windows:** install Visual Studio 2026 with "Game development with C++" and the **MSVC 14.50** toolset, 14.50.35723 or newer. UE 5.9 bans 14.51 because of an optimizer bug. VS 2022 17.14 with MSVC 14.44.35211 or newer also works.

**Linux:** download Epic's Linux build of the engine and unpack it. Ray tracing needs a Vulkan driver that supports it.

## Build and play

Run these from the project folder. On Windows use Command Prompt, not PowerShell, which treats quotes differently.

**Windows**

    set "UE=C:\Program Files\Epic Games\UE_5.9"
    "%UE%\Engine\Build\BatchFiles\Build.bat" IronropeEditor Win64 Development -Project="%CD%\Ironrope.uproject" -WaitMutex
    "%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%CD%\Ironrope.uproject" -run=pythonscript -script="%CD%\Tools\Unreal\build_materials.py" -AllowCommandletRendering
    "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%CD%\Ironrope.uproject" -game -windowed -ResX=1920 -ResY=1080

**Linux** (set `UE` to where you unpacked the engine)

    export UE="$HOME/UnrealEngine-5.9"
    "$UE/Engine/Build/BatchFiles/Linux/Build.sh" IronropeEditor Linux Development -Project="$PWD/Ironrope.uproject" -WaitMutex
    "$UE/Engine/Binaries/Linux/UnrealEditor" "$PWD/Ironrope.uproject" -run=pythonscript -script="$PWD/Tools/Unreal/build_materials.py" -AllowCommandletRendering
    "$UE/Engine/Binaries/Linux/UnrealEditor" "$PWD/Ironrope.uproject" -game -windowed -ResX=1920 -ResY=1080

These build the game, build its materials, then start a match. Repeat the materials step only after editing `Tools/Unreal/build_materials.py`. Without it the match still runs, but with plain surfaces. The first start compiles shaders, so expect a wait.

You can also open `Ironrope.uproject` and press Play in the empty map that opens; the arena is built in code.

## Browser preview

`Packages/Web/index.html` is the match in one offline file, with no Unreal needed. It runs this project's own rules, AI, poses, sounds and `DefaultGame.ini`, compiled to WebAssembly; only the drawing and menus are separate (`Tools/WebPreview`). Use it to try combat changes quickly. It does not show Unreal's lighting or ray tracing.

To rebuild it, install Node 20+ and the Zig compiler (`python3 -m pip install ziglang`), then:

    cd Tools/WebPreview
    npm install
    npm run build

**Change a wrestler's look:** on the select screen press C or click "Change look". Looks are saved in that browser. The starting looks are in `Config/WrestlerLooks.json`, and the choices in `Tools/WebPreview/looks.js`.

The wrestler models are already built. Only redo these if you change bodies, hair or the crowd:

- `python3 build_people.py <makehuman data folder> <asset packs folder>` needs NumPy and Pillow. Sources and licences are in `Tools/WebPreview/people/LICENSES.md`.
- `node build_crowd.mjs` redraws the crowd from the wrestler models. It needs Playwright with Chromium (`npm install --no-save playwright`, `npx playwright install chromium`) and Pillow.

These models, looks and hold poses are in the browser version only. The Unreal project still uses its placeholder wrestlers.

## Package for playtesters

A package runs on a computer without Unreal. Build each system's package on that system, with `UE` set as above:

- **Windows:** `Tools\package.bat`, which writes `Packages\Windows\Ironrope.exe`
- **Linux:** `Tools/package.sh`, which writes `Packages/Linux/Ironrope.sh`

Send testers the whole `Windows` or `Linux` folder. Add `Development` to the command for a build with logs and the console, where `stat unit` shows frame times. Then follow [Docs/PLAYTEST.md](Docs/PLAYTEST.md).

## Test

**In Unreal, Windows**

    "%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%CD%\Ironrope.uproject" -ExecCmds="Automation RunTests Ironrope;Quit" -unattended -nullrhi -nosplash -stdout

**In Unreal, Linux**

    "$UE/Engine/Binaries/Linux/UnrealEditor" "$PWD/Ironrope.uproject" -ExecCmds="Automation RunTests Ironrope;Quit" -unattended -nullrhi -nosplash -stdout

Expect 35 tests under `Ironrope.MatchCore` and `**** TEST COMPLETE. EXIT CODE: 0 ****`.

**Without Unreal** (needs CMake 3.20+ and a C++20 compiler)

    cmake -S Tools/MatchCoreTests -B Tools/MatchCoreTests/build
    cmake --build Tools/MatchCoreTests/build --config Debug
    ctest --test-dir Tools/MatchCoreTests/build -C Debug --output-on-failure

This also builds `SoundPreview`, which checks sound levels and writes every sound to `sounds.wav` in the folder it runs from.

## Change things

- **Companies:** names, colors and house rules are in `Config/DefaultGame.ini`, or Project Settings > Game > Promotions.
- **Wrestlers:** names, colors, masks and stats are in the same file, or Project Settings > Game > Roster. The select screen picks up new ones by itself.
- **Sounds:** `Source/Ironrope/Audio/ArenaSynth.cpp`. Listen with `SoundPreview`, without starting Unreal.
- **Combat numbers:** the constants at the top of `Source/MatchCore/Private/WrestlingMatch.cpp`. Rerun the tests afterwards.
- **AI difficulty:** `FBrainTuning` in `Source/MatchCore/Public/OpponentBrain.h`.
