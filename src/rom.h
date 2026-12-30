// SPDX-License-Identifier: GPL-3.0-or-later
// Reads the arcade ROM set that the player provides. This project contains no ROM data.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct Rom {
    std::vector<uint8_t> main, sub, gfx, road, sprites, z80, pcm;   // the chips, joined the way each processor sees them
    std::vector<uint8_t> op[4];                                     // main program decrypted: reset, normal (11), interrupt, setup (33)
    std::vector<uint8_t> key;                                       // of the FD1094
};

// Finds the chips inside a .zip by checksum, so file names and folders do not matter.
void decryptRom(Rom& rom);                                          // makes op from main and the key
bool readRom(const std::string& zip, Rom& rom, std::string& error);
