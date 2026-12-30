// SPDX-License-Identifier: GPL-3.0-or-later
// Reads a ROM set and compares it with a folder of reference dumps: rom set.zip [folder]
#include "../src/rom.h"
#include <cstdio>
int main(int c, char** v) {
    Rom r; std::string e; if (c < 2) return 2; if (!readRom(v[1], r, e)) { puts(e.c_str()); return 1; } puts("ROM set read"); if (c < 3) return 0;
    const struct { const char* n; const std::vector<uint8_t>& b; } T[] = {{"main", r.main}, {"sub", r.sub}, {"gfx", r.gfx}, {"road", r.road}, {"sprites", r.sprites}, {"z80", r.z80}, {"pcm", r.pcm}, {"op1", r.op[0]}, {"op2", r.op[1]}, {"op3", r.op[2]}, {"op4", r.op[3]}};
    int bad = 0; for (auto& t : T) { std::vector<uint8_t> o; FILE* f = fopen((std::string(v[2]) + "/" + t.n + ".bin").c_str(), "rb"); if (f) { int x; while ((x = fgetc(f)) != EOF) o.push_back(x); fclose(f); } size_t d = 0, first = 0; for (size_t i = 0; i < t.b.size() && i < o.size(); i++) if (o[i] != t.b[i] && !d++) first = i; bool ok = !d && o.size() == t.b.size(); bad += !ok; printf("%-8s %s", t.n, ok ? "identical\n" : ""); if (!ok) printf("%zu different, first at %zx, sizes %zu %zu\n", d, first, t.b.size(), o.size()); }
    return bad ? 1 : 0;
}
