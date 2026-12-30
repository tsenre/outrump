# OUTRUMP

![OUTRUMP trailer](docs/trailer.webp)

Trailer with sound, to download: [small (10 MB)](https://github.com/tsenre/outrump/raw/main/docs/trailer.mp4), [full HD (68 MB)](https://github.com/tsenre/outrump/releases/download/v1.0/outrump-trailer.mp4)

**[Download OUTRUMP for Windows](https://github.com/tsenre/outrump/releases/latest)**

A free, unofficial, fan-made parody of the 1989 arcade game Turbo OutRun, for PC. The same race from New York to Los Angeles, on the same roads, as it might look in 2026. It runs the original program, with a patch, on its own graphics, sound and input code.

**The game is not included.** You need your own copy of the arcade ROM set (MAME name `toutrun`) in a `.zip` file. What this project adds is applied over it when the program starts; your file is never changed.

## What it does

- New car, new rival, new scenery in all 16 stages, new voices, music and two new endings
- The menu runs the same race in 1989 and in 2026, side by side
- The original picture, pixel by pixel, with an optional CRT filter
- 4:3 like the arcade, or 16:9 and 21:9 with more road, more scenery and more traffic in view
- Smooth motion at the refresh rate of your display (the arcade moves at 30 pictures per second), or the original motion
- Start the race on any of the 16 stages
- Keyboard and Xbox compatible gamepads

## Installing it

Download `outrump-setup.exe` from the releases page. To check the download, compare its SHA-256 with the one in `outrump-setup.exe.sha256`:

```
certutil -hashfile outrump-setup.exe SHA256
```

The installer is not signed, so Windows may show a warning the first time.

## Running it

Windows 10 or later, with OpenGL 3. The installer asks for your ROM set, compares every chip by checksum, and installs only if it is the original. To run the program without installing it, keep `outrump.dat` next to `outrump.exe`, start it and choose your ROM set the first time. A `toutrun.zip` next to the program is found by itself. The chips are recognised by checksum, so the names inside the `.zip` do not matter, but the ROM set must be unmodified. F1 in the menu shows all the controls.

| Option | |
|---|---|
| `file.zip` | use this ROM set |
| `--window` | start in a window |
| `--mute` | no sound |
| `--record` | save the controls of each game in `recordings`, to repeat it later |

## Building

With [w64devkit](https://github.com/skeeto/w64devkit) or any MinGW-w64 in the path, from a POSIX shell:

```
sh build.sh
```

The program is left in `build/outrump.exe`, and its drawings and sounds in `build/outrump.dat`. No other library is needed.

`build/outrump-setup.exe` is the installer, with the program inside. Silent: `outrump-setup.exe /S /ROM=file.zip`, optionally `/D=folder` and `/NODESKTOP`; it returns 2 if the ROM set is not valid.

`build/replay.exe set.zip game.bin 60 1 build/outrump.dat` repeats a recording without a window and prints checksums of the machine, the picture (every 60 frames) and the sound, starting at stage 1: the same recording must always give the same ones.

## Source

| File | |
|---|---|
| `rom` | reads the ROM set and decrypts the main processor (FD1094) |
| `datos` | reads `outrump.dat` and applies the patch to the ROM set |
| `placa` | the board: two 68000 processors, memory and controls |
| `video` | tiles, road and sprites, and the new drawings in their place |
| `fondo` | animated backgrounds |
| `sonido` | Z80, YM2151 and Sega PCM |
| `suave` | smooth motion: in-between pictures |
| `menu`, `ventana`, `altavoz` | menu, window and audio output |

Names in the code are in Spanish; comments are in English. The drawings, sounds and the patch are in `data`, with their own `README.md`.

## License

GPL-3.0-or-later, see `LICENSE`. It covers this project's own work: not the original game, and not the voices in `data/voices`, which are recordings that belong to others (see `data/voices/NOTICE.txt`; they will be removed on request). The trailer in `docs` shows the game and includes some of those voices, so it is not covered either. Third-party code keeps its own license: see `THIRD_PARTY.md`.

## Made with AI tools

Code, music and pixel art were made with Claude, and several drawings start from sheets made with Gemini. The arcade scene and the narrator of the trailer were made with ElevenLabs. No voice was imitated or generated to sound like a real person.

## Parody

This project is not affiliated with or endorsed by SEGA. OutRun and Turbo OutRun are trademarks of SEGA. Nobody shown here took part in this game or endorses it. All other names and brands belong to their owners. Made for fun, not for sale.
