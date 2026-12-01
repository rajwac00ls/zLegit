# zLegit Fabric AutoCrystal

This is a separate Fabric client mod for Minecraft 1.21.11. It does not replace the native zLegit DLL.

## Build

From the repository root, run:

```powershell
gradle -p .\zLegit\fabric build
```

Install `zlegit-autocrystal-0.1.0.jar` from `build/libs/` into a Fabric 1.21.11 `mods` folder.
Press **F6** in-game to toggle AutoCrystal. Settings are written to
`config/zlegit-autocrystal.properties` on first launch.

The module supports randomized action delay, in-air use, damage-tick gating,
pause-on-kill, automatic hotbar switching, head-bob crystal targeting, target
outlines, and breaking a targeted crystal before disabling. Crystal placement
checks the two air blocks above obsidian or bedrock. Damage-tick uses a
lightweight client-side estimate and is not an exact server explosion-damage
calculation.

Settings can be edited while the game is closed:

| Property | Default | Description |
| --- | --- | --- |
| `delayMin` / `delayMax` | `30` / `130` | Random action delay in milliseconds |
| `inAir` | `false` | Allow actions while airborne |
| `damageTick` | `false` | Wait for estimated damage to recover before another attack |
| `pauseOnKill` | `false` | Pause near valuable dropped items |
| `autoSwitch` | `false` | Select an End Crystal from the hotbar when needed |
| `headBob` | `false` | Aim at a nearby crystal by briefly adjusting movement-packet pitch |
| `render` | `true` | Outline the current attack target |
| `alwaysBreakLast` | `true` | Finish breaking the targeted crystal when toggled off |

## Reference attribution

AutoCrystal behavior was adapted from the `freeopensource` reference under its included
LOL V2 permission notice. Attribution: LOL.
