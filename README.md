# OUTRUMP

[![Watch the OUTRUMP 2.0 trailer: multiplayer available](docs/trailer.jpg)](https://youtu.be/Rm8O7TxD8Ko)

**[Download OUTRUMP for Windows](https://github.com/tsenre/outrump/releases/latest)** · [Watch the trailer in 4K on YouTube](https://youtu.be/Rm8O7TxD8Ko) · [What is new](CHANGELOG.md)

A free, unofficial, fan-made parody of the 1989 arcade game Turbo OutRun, for PC. The same race from New York to Los Angeles, on the same roads, as it might look in 2026. It runs the original program, with a patch, on its own graphics, sound and input code, and shows it in 3D or with its 16-bit look.

**The game is not included.** You need your own copy of the arcade ROM set (MAME name `toutrun`) in a `.zip` file: [which one](#which-rom-set). What this project adds is applied over it when the program starts; your file is never changed.

## What it does

- The whole race in 3D, in high resolution, at 60 pictures per second. F7 changes to the 16-bit look and back at any moment; F8 moves the camera
- Race against the computer, against the ghost of your best run, against a second PC in the same house, or against someone online, each with their own three or four letters on the number plate (3D only)
- New car, new rival, new scenery in all 16 stages, new voices, music and two new endings
- The menu runs the same race in 1989 and in 2026, side by side
- In 16 bits, the original picture, pixel by pixel, with an optional CRT filter
- 4:3 like the arcade, or 16:9 and 21:9 with more road, more scenery and more traffic in view
- Smooth motion at the refresh rate of your display (the arcade moves at 30 pictures per second), or the original motion
- Start the race on any of the 16 stages
- Keyboard and Xbox compatible gamepads

## Installing it

Download `outrump-setup.exe` (about 730 MB, because of the 3D drawings) from the releases page. To check the download, compare its SHA-256 with the one in `outrump-setup.exe.sha256`:

```
certutil -hashfile outrump-setup.exe SHA256
```

The installer is not signed, so Windows may show a warning the first time.

## Which ROM set

The main Turbo OutRun set of MAME, called `toutrun`: "Turbo Out Run (Out Run upgrade) (FD1094 317-0118)". It is the same in every MAME version checked, from 0.139 to the current one, and in FBNeo.

| Your file | |
|---|---|
| `toutrun.zip` from MAME or FBNeo | works |
| The same set with other file names, inside a folder, or together with the other versions of the game | works |
| Only another version: `toutrun1`, `toutrun2`, `toutrun3`, the Japanese ones (`toutrunj`, `toutrunj1`) or the bootlegs (names ending in `d`) | does not work |
| `toutrun.zip` for MAME 2003-Plus | does not work: it has the same name, but it is the bootleg |
| An old set without `317-0118.key` | does not work: that file is the key of the main processor |
| A `.7z` file | extract it and make a normal `.zip` with the same files |
| A modified ROM set | does not work |

If the message says "Missing or different" and names a few chips, your file is most likely one of those other versions. Please do not ask for the ROM set here, or post links to it.

## Running it

Windows 10 or later, with OpenGL 3. The 3D version uses about 4 GB of graphics memory; on a modest computer, delete the `hd` folder and the program stays in 16 bits. The installer asks for your ROM set, compares every chip by checksum, and installs only if it is the original. To run the program without installing it, keep `outrump.dat` and the `hd` folder next to `outrump.exe`, start it and choose your ROM set the first time. A `toutrun.zip` next to the program is found by itself. The chips are recognised by checksum, so the names inside the `.zip` do not matter, but the ROM set must be unmodified. F1 in the menu shows all the controls.

| Option | |
|---|---|
| `file.zip` | use this ROM set |
| `--window` | start in a window |
| `--mute` | no sound |
| `--record` | save the controls of each game in `recordings`, to repeat it later |

## Two players

Choose the rival after pressing play. Each player drives the white car and sees the other one in the blue car.

- **Your ghost**: your best run from each starting stage is saved in the `ghosts` folder and drives the blue car
- **Second PC**: both computers find each other on the home network (UDP). Windows may ask for permission the first time. If they do not find each other, write the address of the other PC in `network.txt`, next to the program
- **Online**: with anyone starting at the same stage, or with a friend: one of you creates a room, which is named after your number plate, and the other one types that plate to join. The races go through a small server, `salas.60frames.app`, which passes on where each car is and the letters of its plate. It keeps nothing, and players do not see each other's address

The program connects to the internet only if you choose to race online. Your ROM set is never sent.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit) or any MinGW-w64 in the path, from a POSIX shell:

```
sh build.sh
```

The program is left in `build/outrump.exe`, and its drawings and sounds in `build/outrump.dat`. No other library is needed.

The 3D drawings are not in the repository, because they take 680 MB. To build with them, copy the `hd` folder of an installed copy here, next to `build.sh`. Without it, the program and the installer are in 16 bits only.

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
| `hd`, `hd_*` | the 3D version: what is on the road, living things, screens, scenery and dashboard |
| `rival` | who drives the blue car: the computer, a ghost or another player |
| `red`, `nube` | the two players, on the home network and online |
| `menu`, `ventana`, `ventana3d`, `altavoz` | menu, window and audio output |

Names in the code are in Spanish; comments are in English. The drawings, sounds and the patch are in `data`, with their own `README.md`.

## License

GPL-3.0-or-later, see `LICENSE`. It covers this project's own work: not the original game, and not the voices in `data/voices`, which are recordings that belong to others (see `data/voices/NOTICE.txt`; they will be removed on request). The trailer shows the game and includes some of those voices, so it is not covered either. Third-party code keeps its own license: see `THIRD_PARTY.md`.

## Made with AI tools

Code, music and pixel art were made with Claude, and several drawings start from sheets made with Gemini. Most drawings of the 3D version start from pictures made with the image models in ElevenLabs. The arcade scene and the narrator of the trailer were made with ElevenLabs. No voice was imitated or generated to sound like a real person.

## Parody

This project is not affiliated with or endorsed by SEGA. OutRun and Turbo OutRun are trademarks of SEGA. Nobody shown here took part in this game or endorses it. All other names and brands belong to their owners. Made for fun, not for sale.
