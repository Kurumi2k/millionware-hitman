# HITMAN 2 (2018) offline trainer

Internal DLL for game version 2.72, DirectX 11, using Dear ImGui and MinHook. For offline play only.

## Build

Push to GitHub. The `build` workflow produces `Hitman2Trainer.dll` as a downloadable artifact.

Locally (Visual Studio with the C++ workload):

    cmake -S . -B build -A x64
    cmake --build build --config Release

## Use

1. Select DirectX 11 in the game launcher and play offline.
2. Inject `Hitman2Trainer.dll` into `HITMAN2.exe`.
3. `Insert` shows or hides the menu, `End` unloads.

Configs and `trainer.log` are stored in `C:\millionware-hw`, created on first injection. The log
is replaced each time the DLL loads. The Settings tab can add actor and weapon dumps to it.

## Status

| Feature | State |
| --- | --- |
| Overlay, configs | working |
| millionware menu with hotkeys | working |
| Speedhack | working (scales the Windows clocks) |
| Box ESP with names | working |
| Health bar, targets-only ESP | working |
| Flags (target, enforcer, down) | working |
| Teleport to target | working |
| Kill all targets, as accidents | working; people only, not objects such as the Sapienza virus |
| Unlimited bullet piercing | working through most walls; a bullet is removed after 48 hits |
| Chams (visible, behind walls) | working; some window reflections get painted, and people the game does not draw (indoors) are not shown |
| Infinite ammo (all firearms you hold) | working |
| Auto pistol (any single shot firearm) | working |
| No spread, no recoil (all firearms you hold) | working |
| Freeze bots, no bot action | working |
| Super stealth | working, except that NPCs still notice and wake unconscious bodies |

## Layout

    src/core      logging, hotkeys and safe memory reads
    src/config    settings and config files
    src/hooks     MinHook wrapper, DX11 overlay and input
    src/features  one file per feature, no raw game access
    src/game      everything that touches HITMAN 2 memory
    src/ui        theme, widgets, watermark and menu layout
