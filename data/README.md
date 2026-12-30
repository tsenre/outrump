# Data

`build.sh` puts these folders in one file, `outrump.dat`. A `data` folder next to the program has priority over that file, so a drawing or a sound can be changed without building anything.

| Folder | |
|---|---|
| `art` | objects of the road. The file name says which object, which side and which stage: see `src/dibujos.h` |
| `backgrounds` | animated scenes in the background of each stage, moved by `src/fondo.cpp` |
| `dancers`, `ending` | the troupe and the two endings |
| `menu`, `music`, `sounds` | music and effects, all made for this project |
| `voices` | voices. **Not covered by the GPL**: see `voices/NOTICE.txt` |
| `patch.bin` | the changes to the game itself |

## patch.bin

Drawings that start from the game's own graphics, and the changes to its program, are not here as such, because that would be giving away parts of the game. `patch.bin` says which pieces of the player's ROM set to copy and where, and which pixels and bytes are new. It is of no use without the ROM set. `tools/patch.py` makes it and explains its format.
