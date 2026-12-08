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

Configs are stored in `C:\millionware-hw`, created on first injection. `trainer.log` is written
next to the DLL.

## Status

| Feature | State |
| --- | --- |
| Overlay, configs | working |
| millionware menu with hotkeys | written, needs in-game testing |
| Speedhack | working (scales the Windows clocks) |
| Box ESP with names | working |
| Health bar, targets-only ESP | working |
| Flags (target, enforcer, down) | working; armed not detected yet |
| Teleport to target | working |
| Chams | not implemented |
| Infinite ammo (all firearms you hold) | working; automatic fire fix needs testing |
| Auto pistol (any single shot firearm) | written, needs in-game testing |
| No spread, no recoil | not implemented |
| Airwalk, super stealth, freeze bots, no bot action | not implemented |

## Layout

    src/core      logging
    src/config    settings and config files
    src/hooks     MinHook wrapper, DX11 overlay and input
    src/features  one file per feature, no raw game access
    src/game      everything that touches HITMAN 2 memory
    src/ui        theme, widgets, watermark and menu layout
