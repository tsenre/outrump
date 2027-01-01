// SPDX-License-Identifier: GPL-3.0-or-later
// Puts a folder in a .zip without compression: pack folder file.dat      (outrump.dat, made from data). With a third word, every file goes in, under that name: pack hd file.zip hd
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <dirent.h>
#include <string>
#include <vector>
typedef std::vector<uint8_t> Bytes;
static uint32_t crc(const Bytes& b) { static uint32_t t[256]; if (!t[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xedb88320 : c >> 1; t[i] = c; } uint32_t c = ~0u; for (uint8_t x : b) c = c >> 8 ^ t[(c ^ x) & 255]; return ~c; }
static void n(Bytes& o, uint32_t v, int k) { while (k--) { o.push_back(v); v >>= 8; } }
static bool all = false;      // otherwise, without the .md and .txt files
static void look(const std::string& root, const std::string& at, std::vector<std::string>& f) {
    DIR* d = opendir((root + "/" + at).c_str()); if (!d) return;
    while (dirent* q = readdir(d)) { if (q->d_name[0] == '.') continue; const std::string s = at + q->d_name; if (DIR* e = opendir((root + "/" + s).c_str())) { closedir(e); look(root, s + "/", f); } else if (all || s.size() < 4 || (s.substr(s.size() - 3) != ".md" && s.substr(s.size() - 4) != ".txt")) f.push_back(s); }
    closedir(d);
}
int main(int c, char** v) {
    if (c < 3) { puts("pack folder file.dat [name]"); return 2; } const std::string under = c > 3 ? std::string(v[3]) + "/" : ""; all = c > 3;
    std::vector<std::string> f; look(v[1], "", f); std::sort(f.begin(), f.end()); if (f.empty()) { puts("The folder is empty"); return 1; }
    Bytes o, dir; for (auto& q0 : f) { const std::string s = under + q0; Bytes b; FILE* h = fopen((std::string(v[1]) + "/" + q0).c_str(), "rb"); if (!h) return 1; static uint8_t q[65536]; for (size_t k; (k = fread(q, 1, sizeof q, h)) > 0; ) b.insert(b.end(), q, q + k); fclose(h);
        const uint32_t at = o.size(), r = crc(b); auto common = [&](Bytes& w) { n(w, 20, 2); n(w, 0x800, 2); n(w, 0, 2); n(w, 0, 2); n(w, 0x5c21, 2); n(w, r, 4); n(w, b.size(), 4); n(w, b.size(), 4); n(w, s.size(), 2); n(w, 0, 2); };
        n(o, 0x04034b50, 4); common(o); o.insert(o.end(), s.begin(), s.end()); o.insert(o.end(), b.begin(), b.end());
        n(dir, 0x02014b50, 4); n(dir, 20, 2); common(dir); n(dir, 0, 2); n(dir, 0, 2); n(dir, 0, 2); n(dir, 0, 4); n(dir, at, 4); dir.insert(dir.end(), s.begin(), s.end()); }
    const uint32_t at = o.size(); o.insert(o.end(), dir.begin(), dir.end()); n(o, 0x06054b50, 4); n(o, 0, 4); n(o, f.size(), 2); n(o, f.size(), 2); n(o, dir.size(), 4); n(o, at, 4); n(o, 0, 2);
    FILE* h = fopen(v[2], "wb"); if (!h || fwrite(o.data(), 1, o.size(), h) != o.size() || fclose(h)) { puts("Cannot write the file"); return 1; } printf("%d files, %d KB\n", (int)f.size(), (int)(o.size() / 1024));
}
