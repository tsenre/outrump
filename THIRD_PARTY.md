# Third-party work

## Voices

The recordings in `data/voices` are **not** covered by the license of this project. Most are short clips of public remarks by Donald Trump, from recordings published by others; three are spoken by a Windows voice. `data/voices/NOTICE.txt` lists them. They will be removed if their owners ask for it, and nothing else depends on them.

## Code

| Part | Where | License |
|---|---|---|
| Musashi, the 68000 emulator, by Karl Stenerud | `third_party/musashi` | MIT, in `readme.txt` and in each file |
| FD1094 decryption, from MAME (Nicola Salmoria, Andreas Naive, Charles MacDonald) | `third_party/mame/fd1094_decrypt.h` | BSD-3-Clause, `third_party/mame/LICENSE.BSD-3-Clause` |

Musashi is an unmodified copy of the commit in `third_party/musashi/COMMIT`, without its FPU, its MMU and the SoftFloat library, which the 68000 does not use. `src/cpu` has small stand-ins for them, written for this project. SoftFloat 2b is left out on purpose: its license is not compatible with the GPL.

## Hardware knowledge

The board, video and sound code was written for this project. How the hardware behaves, and some small tables that describe it (road priorities, YM2151 envelope steps), is known thanks to the MAME team and to [ymfm](https://github.com/aaronsgiles/ymfm) by Aaron Giles, both under the BSD-3-Clause license.
