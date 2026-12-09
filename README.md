# HITMAN 2 (2018) Internal Cheat

Internal DLL for game version 2.72, DirectX 11, using Dear ImGui and MinHook, vibecoded with Claude Code.

## Please read
🚨 Use at your own risk. 🚨
I also want to make it clear this is not affiliated with millionware.vip / any other millionware products. I liked the old menu for millionware v1 csgo cheat so I decided to recreate and use it

## Use

1. Select DirectX 11 in the game launcher.
2. Inject `millionware-hitman.dll` into `HITMAN2.exe`.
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


## Images
<img width="519" height="428" alt="1" src="https://github.com/user-attachments/assets/3c166675-d606-4ff0-996d-da6acb75551e" />
<img width="287" height="333" alt="image" src="https://github.com/user-attachments/assets/6fdc355f-2fb1-479e-9129-51def0e1c7c9" />


