// SPDX-License-Identifier: GPL-3.0-or-later
#include "rom.h"
#include "inflate.h"
#include "../third_party/mame/fd1094_decrypt.h"
#include <cstdio>
#include <map>

namespace {
typedef std::vector<uint8_t> Bytes;
struct Chip { const char* name; uint32_t size, crc; };
const Chip KEY = {"317-0118.key", 0x2000, 0x083d7d56},
    MAIN[] = {{"epr-12513.133", 0x10000, 0xae8835a5}, {"epr-12512.118", 0x10000, 0xf90372ad}, {"epr-12515.132", 0x10000, 0x1f047df4}, {"epr-12514.117", 0x10000, 0x5539e9c3}, {"epr-12293.131", 0x10000, 0xf4321eea}, {"epr-12292.116", 0x10000, 0x51d98af0}},
    SUB[] = {{"opr-12295.76", 0x10000, 0xd43a3a84}, {"opr-12294.58", 0x10000, 0x27cdcfd3}, {"opr-12297.75", 0x10000, 0x1d9b5677}, {"opr-12296.57", 0x10000, 0x0a513671}},
    GFX[] = {{"opr-12323.102", 0x10000, 0x4de43a6f}, {"opr-12324.103", 0x10000, 0x24607a55}, {"opr-12325.104", 0x10000, 0x1405137a}},
    ROAD[] = {{"epr-12298.11", 0x8000, 0xfc9bc41b}, {"epr-12299.47", 0x8000, 0xfc9bc41b}},
    SPRITES[] = {{"mpr-12336.9", 0x20000, 0xdda465c7}, {"mpr-12337.10", 0x20000, 0x828233d1}, {"mpr-12338.11", 0x20000, 0x46b4b5f4}, {"mpr-12339.12", 0x20000, 0x0d7e3bab}, {"mpr-12364.13", 0x20000, 0xa4b83e65}, {"mpr-12365.14", 0x20000, 0x4a80b2a9}, {"mpr-12366.15", 0x20000, 0x385cb3ab}, {"mpr-12367.16", 0x20000, 0x4930254a}},
    PCM[] = {{"opr-12301.66", 0x10000, 0x6e78ad15}, {"opr-12302.67", 0x10000, 0xe72928af}, {"opr-12303.68", 0x10000, 0x8384205c}, {"opr-12304.69", 0x10000, 0xe1762ac3}, {"opr-12305.70", 0x10000, 0xba9ce677}, {"opr-12306.71", 0x10000, 0xe49249fd}},
    Z80[] = {{"epr-12300.88", 0x10000, 0xe8ff7011}};

uint32_t crc32(const Bytes& b) {
    static uint32_t t[256]; if (!t[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xedb88320 : c >> 1; t[i] = c; }
    uint32_t c = ~0u; for (uint8_t x : b) c = c >> 8 ^ t[(c ^ x) & 255]; return ~c;
}

class Zip {
    Bytes d; struct Entry { uint32_t packed, size, at; int method; }; std::map<uint32_t, Entry> byCrc;
    uint32_t n(size_t a, int k) const { uint32_t v = 0; for (int i = 0; i < k; i++) v |= (uint32_t)d[a + i] << 8 * i; return v; }
public:
    std::string missing;
    bool open(const std::string& path) {
        FILE* f = fopen(path.c_str(), "rb"); if (!f) return false;
        uint8_t b[65536]; for (size_t k; (k = fread(b, 1, sizeof b, f)) > 0; ) { d.insert(d.end(), b, b + k); if (d.size() > (64u << 20)) break; } fclose(f);
        if (d.size() < 22) return false;
        size_t e = d.size() - 22; while (n(e, 4) != 0x06054b50) if (!e-- || d.size() - e > 65557) return false;
        size_t a = n(e + 16, 4);
        for (uint32_t i = n(e + 10, 2); i--; ) {
            if (a + 46 > d.size() || n(a, 4) != 0x02014b50) return false;
            byCrc[n(a + 16, 4)] = {n(a + 20, 4), n(a + 24, 4), n(a + 42, 4), (int)n(a + 10, 2)}; a += 46 + n(a + 28, 2) + n(a + 30, 2) + n(a + 32, 2);
        }
        return true;
    }
    Bytes read(const Chip& c) {
        auto it = byCrc.find(c.crc); if (it != byCrc.end() && it->second.size == c.size && (size_t)it->second.at + 30 <= d.size()) {
            const Entry& e = it->second; size_t a = (size_t)e.at + 30 + n(e.at + 26, 2) + n(e.at + 28, 2); Bytes o;
            if (a + e.packed <= d.size()) {
                if (e.method == 0) o.assign(d.begin() + a, d.begin() + a + e.packed); else if (e.method == 8) { Infla z{d.data() + a, e.packed}; if (z.corre()) o.swap(z.o); }
                if (o.size() == c.size && crc32(o) == c.crc) return o;
            }
        }
        missing += std::string(missing.empty() ? "" : ", ") + c.name; return Bytes(c.size, 0);
    }
};

// Joins chips that share a bus: byte 0 of each one, then byte 1 of each one...
template <size_t N> Bytes join(Zip& z, const Chip (&c)[N], size_t together, size_t size, uint8_t fill = 0) {
    Bytes o; for (size_t i = 0; i < N; i += together) { size_t at = o.size(); o.resize(at + c[i].size * together); for (size_t k = 0; k < together; k++) { Bytes b = z.read(c[i + k]); for (size_t j = 0; j < b.size(); j++) o[at + j * together + k] = b[j]; } }
    o.resize(size, fill); return o;
}
}

bool readRom(const std::string& path, Rom& r, std::string& error) {
    Zip z; if (!z.open(path)) { error = "This file is not a .zip, or it cannot be read."; return false; }
    r.key = z.read(KEY);
    r.main = join(z, MAIN, 2, 0x60000); r.sub = join(z, SUB, 2, 0x60000); r.gfx = join(z, GFX, 1, 0x30000); r.road = join(z, ROAD, 1, 0x10000);
    r.sprites = join(z, SPRITES, 4, 0x100000); r.pcm = join(z, PCM, 1, 0x80000, 0xff); r.z80 = join(z, Z80, 1, 0x10000);
    if (!z.missing.empty()) { error = "This is not the expected ROM set (MAME \"toutrun\"). Missing or different: " + z.missing; return false; }
    decryptRom(r); return true;
}
void decryptRom(Rom& r) {
    const std::vector<uint8_t>& key = r.key; const uint8_t state[4] = {0x00, 0x11, key[0], 0x33};
    for (int s = 0; s < 4; s++) { r.op[s].resize(0x40000); for (uint32_t a = 0; a < 0x40000; a += 2) { uint16_t v = fd1094::decrypt_one(a / 2, r.main[a] << 8 | r.main[a + 1], key.data(), state[s], a < 8); r.op[s][a] = v >> 8; r.op[s][a + 1] = v & 255; } }
}
