# Batman and Robin for GTA VI

Play as Batman or Robin, with moving capes, a cape glide, flight and a grapnel.

## IMPORTANT: this will not work on its own

**You must install the mods below first.** They are made by other people and are **not included** in this package. Without them Batman will not appear, or he will have no powers.

| Required mod | Version this was built with | What it does for Batman | Where to get it |
|---|---|---|---|
| **VODKA** | 0.9.0 | Runs the game on PC | [vodka.build](https://vodka.build/) only |
| **ViceHook** | 0.36.0 | Loads the plugins | [github.com/0x000NULL/vicehook/releases](https://github.com/0x000NULL/vicehook/releases) |
| **ViceLua** | the one that goes with your ViceHook | Runs the glide, grapnel and flight | No download page recorded. Try the ViceHook releases page first |
| **VI Emotes** (with **ViceLuau**) | 1.2.1 | Plays the glide, grapnel and flight body motions | ViceLuau: as for ViceLua. VI Emotes: no download page recorded |
| **VicePeds** (includes Custom Characters and `vicerpf_mods.dll`) | 1.0.3 | The character menu, and adding Batman and Robin | [github.com/FrosttysBots/VicePeds](https://github.com/FrosttysBots/VicePeds) |

YOU CAN ALSO GET THESE MODS FROM THE GTA6MODS website
Newer versions may work, but they have not been tried.

## What this package contains

- Batman and Robin (`Custom Characters`)
- The cape physics plugin (`cape_physics.asi`)
- The glide, grapnel and flight scripts, their sounds and their body motions

## You also need

- **The game, version 1.0.2.1.** The plugins are made for this version and may crash or do nothing on another.
- A PC that meets VODKA's requirements: Windows 10 or 11 (64-bit), a processor with AVX2, and an NVIDIA RTX or AMD RX 6000 (or newer) graphics card with 8 GB or more. AMD support in VODKA is experimental.
- About 100 MB of free space, besides what the required mods take.

## Install

### Step 1: the required mods

Install them in this order, following each one's own instructions.

1. **VODKA.** Point it at your game folder and check that the game starts.
2. **ViceHook.**
3. **ViceLua** and **ViceLuau.**
4. **VicePeds.**
5. **VI Emotes.**

Your **mods folder** is normally `%LOCALAPPDATA%\VODKA\mods`. Press Windows+R and paste that to open it.

**Plugins (`.asi` files) must sit directly in the mods folder.** ViceHook does not load them from `mods\plugins`, even if a mod's instructions say to put them there. This applies to `vi-emotes-pose.asi` in particular.

Start the game once before going on. F3 should open the VicePeds menu.

### Step 2: this package

1. **Download ZIP** (the green **Code** button on GitHub), and unzip all of it.
2. Close the game.
3. Double-click **`Install-Batman.cmd`**. It tells you if a required mod seems to be missing.
4. Start the game. If Batman is not listed yet, quit completely and start it once more.
5. Press **F3** for the vicepeds menu, choose **Custom Characters**, then **Batman** or **Robin**.

If your mods folder is somewhere else, run this from the unzipped folder instead:

```powershell
powershell -ExecutionPolicy Bypass -File .\Install-Batman.ps1 -ModsDir "X:\path\to\mods"
```

To install by hand, copy everything inside the package's `mods` folder into your mods folder, keeping the folders.

## Controls

The grapnel and glide work only while you are Batman or Robin. Flight works for any character.
Button names are Xbox ones. On a PlayStation pad, A is Cross, B is Circle, RB is R1 and RT is R2.

### Choosing a character

| Key | What |
|---|---|
| F3 | Menu (arrows move, Enter picks, Backspace goes back) |

The cape moves by itself.

### Grapnel

Look at a ledge, roof or vehicle. A small diamond appears when you can reach it (5 to 90 metres).

| Action | Controller | Keyboard |
|---|---|---|
| Fire (only while the diamond shows) | RB | Z |
| Let go | B, or RB again | Z again |
| Boost over the edge into a glide | hold A while being pulled | hold Space |
| Turn the grapnel off or on | | 0 |

On vehicles:

- **A car or boat:** you land on top and ride it. A or Space jumps off. Moving the stick or W A S D walks off.
- **A helicopter or plane in the air:** you hang underneath. A or Space climbs in and throws the pilot out. RB, B or Z lets go.

The grapnel does nothing while you aim (LT or right mouse).

### Glide

Jump from at least 3.5 metres up, then press jump again in the air.

| Action | Controller | Keyboard |
|---|---|---|
| Open the glide | A in the air | Space in the air |
| Turn | left stick left or right | A, D |
| Dive (builds speed) | push the stick forward | W |
| Swoop up | pull the stick back | S |
| Fold the cape | B | X |
| Take off into flight | A again | Space again |

### Flight

| Action | Controller | Keyboard |
|---|---|---|
| Fly where the camera looks | left stick | W A S D |
| Up | A | Space |
| Down and land | B | C |
| Let go and fall | tap B twice | tap C twice |
| Boost | RT | Shift |
| Break the sound barrier | tap RT twice and hold | tap Shift twice and hold |

## If something does not work

| Problem | What to check |
|---|---|
| No F3 menu | ViceHook or VicePeds is not loading. Look in `mods\ViceHook.log` for `VicePeds.asi loaded` |
| Batman is not in the menu | Restart the game once more, then read `mods\Custom Characters\loader\log.txt` |
| The cape does not move | `ViceHook.log` should list `cape_physics.asi` as loaded |
| Jump or RB does nothing | `ViceHook.log` should list `ViceLua.asi` as loaded, and you must be Batman or Robin |
| He glides or grapples standing stiff | `ViceHook.log` should list `vi-emotes-pose.asi` as loaded. Only one mod at a time can control body movement, so turn off any other that does |
| Crash at start | Check the game is version 1.0.2.1, then take out `cape_physics.asi` and try again |

Pressing Insert in the game reloads plugins and scripts.

## Remove

Close the game, then delete from your mods folder:

- the Batman and Robin files in `Custom Characters`
- `cape_physics.asi`
- the folders `scripts\glide`, `scripts\grapple` and `scripts\flight`
- the files starting `fly_`, `glide_` and `grap_` in `scripts\vi_emotes\poses`

If the installer replaced any file, the old copy is in a `batman-backup-` folder inside your mods folder.

## Credits

- **Batman: Arkham Knight**, developed by **Rocksteady Studios** and published by **Warner Bros. Games**. The Batman and Robin models and textures, the glide and grapnel motions and sounds, and the shape of the gliding cape come from that game.
- Batman and Robin are characters of **DC**.
- The mods listed under "you must install first" belong to their own authors.

This is an unofficial fan mod, not made or endorsed by Rocksteady Studios, Warner Bros. or DC. All rights in their material stay with them.
