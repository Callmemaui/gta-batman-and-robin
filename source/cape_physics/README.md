# Source of cape_physics.asi

Not needed to install. `plugin8.c` is the main file; `bat` and `rob` hold Batman's and Robin's capes.

Build with Zig 0.17, from this folder:

```powershell
zig cc -shared -O2 -o cape_physics.asi plugin8.c bat/bat.c rob/rob.c
```

The exact settings of the installed build were not recorded, so a rebuild compiles but is not byte for byte the same as `mods/cape_physics.asi`, and has not been run in the game.

The code is under the MIT license in [LICENSE](../../LICENSE), which leaves out the glide-wing shape, the bone data and other game material.
