# Ironrope: structure and first-week plan

"Ironrope" and every name below are working titles. None has been trademark-checked.

## Assumptions

| Topic | Choice | Why |
|---|---|---|
| Engine | UE 5.9.x, starting at 5.9.0 | Its source is public, so APIs can be checked. It was released on 10 December 2026: take each 5.9.x hotfix, and use no experimental features. |
| Build settings | `V8`, include order `Unreal5_9` | Same as Epic's 5.9 C++ templates |
| Compiler | MSVC 14.50.35723+ or 14.44.35211+ | 14.51 is banned in the engine's `Windows_SDK.json` |
| Platform | Windows (DirectX 12) and Linux (Vulkan), keyboard and gamepad | Both are first targets, so test both every week |
| Team | One developer, full time | |

## One rule that shapes the project

**Game logic decides; Unreal shows it.** `MatchCore` is standard C++20 and knows nothing about actors. It takes requests ("fighter 0 starts a pin"), advances 60 fixed ticks per second and reports events ("count 2"). Unreal turns input into requests, and events into animation, sound and UI.

This gives fast tests on ordinary CI machines, AI-versus-AI matches without rendering, and repeatable bugs. The cost is a thin layer copying positions and events between the two.

## Structure

    Ironrope.uproject
    Config/                    Engine and project settings
    Content/                   Unreal assets (Git LFS)
    Source/
      MatchCore/               Engine-free logic: rules, movement, combat, AI
        Public/  Private/      Private/Tests holds the scenarios
      Ironrope/                Everything that uses the engine
        Match/                 Game mode, input, camera
        Fighter/  Arena/       Bodies, poses, ring, crowd, lights
        Promotion/  UI/  Rendering/
    Tools/MatchCoreTests/      Runs the scenarios without Unreal
    Tools/Unreal/              Editor script that builds the materials
    Docs/

Two modules are enough for now. Items, championships and career start as folders and become modules only when a real boundary appears.

Do not put C++ in `<Module>/Tests`. Under `V8`, Unreal Build Tool can skip that top-level folder. `Private/Tests` is compiled normally.

## Who owns what

| System | Where | Notes |
|---|---|---|
| Match rules, movement, combat, input buffer, AI decisions | C++ `MatchCore` | Must be repeatable and testable |
| Input | C++ with Enhanced Input | Bindings are made in code; move them to assets when rebinding is added |
| Animation | Poses in C++ now, Animation Blueprints with real characters | Follows combat state and never decides whether a hit lands |
| Companies | `DefaultGame.ini`, through a C++ settings class | Look and house rules |
| Materials | HLSL in `Tools/Unreal/build_materials.py` | Procedural, so no texture licenses |
| Camera | C++ framing, Blueprint tuning | |
| UI | C++ canvas HUD now, UMG widgets once menus exist | Displays state only |
| Wrestlers | `DefaultGame.ini`, through a C++ settings class | Look and stats |
| Audio | C++ synthesizer in `Audio/ArenaSynth` | Nothing to license. Recorded sounds can replace it one at a time |
| Impact effects | Blueprints reacting to match events | |
| Move, item and title tuning | Data assets | Copied into plain structs for `MatchCore` |
| Saves | C++ `USaveGame` | Versioned from the first save file |
| Asset validation, data conversion | Rust, offline tools | First tool when there are enough assets to check, about milestone 3 |
| Online | None | Later, if needed: Rust with Axum and PostgreSQL. No Redis without a measured need. |

Gameplay Ability System is left out for now. It would tie combat to Unreal actors and break engine-free testing. Reconsider it only if status effects outgrow simple structs.

## One-week prototype

Goal: one gray-box arena, two playable wrestlers, one AI opponent, a full match and a results screen.

| Day | Build | State |
|---|---|---|
| 1 | Project, match rules, tests | Done |
| 2 | Arena, movement, input, camera, ring-out | Done, runs on Windows and Linux |
| 3 | Strikes, stamina, grapples, reversals | Done and tested |
| 4 | Pins, kick-outs, submissions, HUD | Done |
| 5 | AI opponent, AI-versus-AI batch runs | Done: 2,000 matches all finished |
| 6 | Results, rematch, hit pause, camera shake, sound, wrestler select | Done, runs on Windows and Linux |
| 7 | Package on Windows and Linux, playtest with 3+ people, fix the worst problems | Package scripts and playtest sheet written; first package not built yet |

Do not cut the playtest.

### Match rules

- A pin wins on the third count, one second apart. A kick-out on the final tick beats the count.
- Each fighter has a separate ten count outside. Returning resets it. Both reaching ten together is a draw.
- A pin pauses the ring-out count and holds off the time limit, so a last-second pin can still win.
- The default time limit is ten minutes, and reaching it is a draw.
- Counts, intervals, time limit, ring-outs and pins outside the ring are all settings.

### Combat numbers (ticks at 60 per second)

| Action | Startup | Active | Recovery | Damage | Stamina |
|---|---|---|---|---|---|
| Strike | 8 | 3 | 14 | 2.5 | 4 |
| Running strike | 10 | 6 | 28 | 5 | 9 |
| Grapple and throw | 12 | 4 | 24 | 6 | 7 |

| Hold | Button | Character |
|---|---|---|
| Choke | S | Drains stamina |
| Armlock | A | Most damage |
| Leglock | Z | Cheapest |
| Back stretch | T | Tightens fastest, costs most |

- Input buffer: 8 ticks. Reversal window: 10 ticks.
- A timed reversal beats a strike or a grapple.
- Kick-outs need more presses as health and stamina fall.
- AI-versus-AI matches average 69 seconds: 80% end by pin, 19% by submission, 1% by ring-out. Human matches will differ, so judge pace in playtests.

## Look

Dark arena, bright ring, wet skin, a polished floor and LED color for each company.

- **Ray tracing:** Lumen lighting and reflections use ray tracing hardware when present, and a software path otherwise. Three key lights have ray-traced soft shadows.
- **Materials:** sweat, woven canvas, LED panels and the crowd are procedural shaders.
- **Exposure** is held near EV 8.4 to match the light levels. Change both together.
- MegaLights is still experimental in 5.9, so it is not used.

Convincing characters need real models and motion capture. That is the largest remaining visual step, and shaders cannot replace it.

## Companies

| Company | Direction | House rules |
|---|---|---|
| Crown Monument Wrestling | Stadium spectacle | Ten count, 15 minutes |
| Night Freight Wrestling | Gritty loading-dock underdog | Seven count, 10 minutes |
| Rooftop Riot Wrestling | Loud, modern, high-rise | Fifteen count, 20 minutes |
| Cenote Libre | Mythic, underground temple | Falls count anywhere; no ring-out or time limit |
| Tetsukaze Pro-Wrestling | Sport-first, stark white and red | Twenty count, 30 minutes |

A quick web search found no wrestling promotions with these names. That is not a trademark search; get one before announcing anything.

## Wrestlers

| Wrestler | Style | Speed | Power | Endurance |
|---|---|---|---|---|
| Mara Quill | Ring technician | 1.04 | 1.00 | 1.00 |
| Tobin Vane | Dockyard brawler | 0.95 | 1.06 | 0.95 |
| Lumbre Vega | Masked high flyer | 1.15 | 0.93 | 1.05 |
| Big Harbor | Immovable object | 0.85 | 1.13 | 0.88 |
| Ryoko Strand | Strong-style striker | 0.98 | 1.08 | 0.92 |
| Saint Cinder | Never stays down | 0.98 | 0.95 | 1.18 |

Over 600 AI matches per pairing, each wrestler wins 48% to 51% overall, and no pairing is more one-sided than 54 to 46. The names had no obvious clashes in a quick web search, which is not a trademark check.

## After the prototype

1. **Items.** Each item defines who can hold it, where it works, its uses, and whether it is legal in this match type. Start with one held item and one worn item.
2. **Championships.** A title definition sets eligibility, match rules, defense deadline and whether it changes hands on a ring-out. Reigns go into an append-only history; the current champion is the last entry. The belt is an equippable item linked to its title.
3. **Career slice.** Four wrestlers, a weekly booking and one rivalry. Match results become recorded facts, and relationships are calculated from them.
4. **Sandbox.** The same systems with player-set rules, rosters and relationships, and no forced story.
5. **Presentation.** Final art, animation, crowd, lighting and commentary.

### Original ideas to test

- **The house remembers:** each arena's crowd keeps its own opinion of a wrestler, based on what happened there.
- **Debts:** relationships track specific favors and betrayals that a rival can call in mid-match, rather than one friendship score.
- **Scarred belts:** a title belt gains visible marks from notable defenses.
- **Saltworks Hall:** Night Freight's converted salt warehouse, with white dust that jumps on impact.
- **First wrestlers:** Mara Quill, a fast counter-fighter, and Tobin Vane, a slow power grappler.

## Performance targets

Measured in a packaged build with two wrestlers and a full crowd. The hardware classes are proposals to confirm.

| Preset | Hardware class | Target |
|---|---|---|
| Low | GTX 1660 | 1080p, 60 fps; no Lumen, simple crowd |
| High | RTX 3060 | 1080p, 60 fps with upscaling; Lumen |
| Cinematic | RTX 4070 or better | 1440p, 60 fps with upscaling |

Gameplay timing must be identical at every preset and frame rate.

## Main risks

| Risk | Response |
|---|---|
| Paired grapple animation is expensive and hard to align | Prototype with snapped positions and simple poses; test one real paired move before planning a large move list |
| 5.9 is new | Hotfixes only, committed separately, with tests run before and after |
| Scope | Nothing from "After the prototype" starts until playtesters choose to play a second match |
| Unreal builds need a large machine for CI | Free hosted CI covers `MatchCore`; add a self-hosted Unreal runner once the project has a permanent machine |
