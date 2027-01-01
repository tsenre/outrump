// SPDX-License-Identifier: GPL-3.0-or-later
// What OUTRUMP adds to the game: drawings, sounds and voices, all in outrump.dat (a plain .zip made from the data folder), and the patch for the player's ROM set.
#pragma once
#include "rom.h"
#include <map>
struct Imagen { int w = 0, h = 0; std::vector<uint32_t> px; };                    // ARGB
class Datos {
public:
    typedef std::vector<uint8_t> Bytes;
    bool abre(const std::string& fichero, const std::string& carpeta, std::string& error);      // carpeta: if it exists, its files replace those of the .dat or add to them
    bool parche(const Rom& r, Rom& n, std::string& error);                        // n: the game of 2026. Also makes the drawings that start from pieces of the ROM
    const Bytes* busca(const std::string& nombre) const { auto i = f_.find(nombre); return i == f_.end() ? nullptr : &i->second; }
    std::vector<std::string> nombres(const std::string& carpeta) const;           // the files of a folder, with no folder in the name
    bool hay(const std::string& nombre) const { return busca(nombre) || im_.count(nombre); }
    bool png(const std::string& nombre, Imagen& im, std::string& error) const;
private:
    std::map<std::string, Bytes> f_; std::map<std::string, Imagen> im_;
};
struct Lector { const Datos::Bytes* b; size_t i = 0; bool lee(void* p, size_t n); };      // reads a file bit by bit
bool leePng(const std::string& fichero, Imagen& im, std::string& error, int maxW = 1024);      // a PNG file on disk (the 3D drawings are loose files)
