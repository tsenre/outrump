// SPDX-License-Identifier: GPL-3.0-or-later
#include "datos.h"
#include "inflate.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
typedef Datos::Bytes Bytes;
bool Lector::lee(void* p, size_t n) { if (!b || i + n > b->size()) return false; memcpy(p, b->data() + i, n); i += n; return true; }
static bool leeFichero(const std::string& n, Bytes& o) { FILE* f = fopen(n.c_str(), "rb"); if (!f) return false; o.clear(); static uint8_t b[65536]; for (size_t k; (k = fread(b, 1, sizeof b, f)) > 0; ) o.insert(o.end(), b, b + k); fclose(f); return true; }
static bool leeEntero(const std::string& n, Bytes& o) { FILE* f = fopen(n.c_str(), "rb"); if (!f) return false; fseek(f, 0, SEEK_END); const long k = ftell(f); fseek(f, 0, SEEK_SET); o.resize(k > 0 ? k : 0); const bool va = k > 0 && fread(o.data(), 1, k, f) == (size_t)k; fclose(f); return va; }      // in one go: several threads read at the same time
static uint32_t n4(const Bytes& d, size_t a, int k = 4) { uint32_t v = 0; for (int i = 0; i < k; i++) v |= (uint32_t)d[a + i] << 8 * i; return v; }
bool Datos::abre(const std::string& fichero, const std::string& carpeta, std::string& e) {
    f_.clear(); im_.clear(); Bytes d; if (!leeFichero(fichero, d)) { e = "Missing " + fichero; return false; } e = "Damaged file: " + fichero;
    if (d.size() < 22 || n4(d, d.size() - 22) != 0x06054b50) return false;
    size_t a = n4(d, d.size() - 6);
    for (int i = n4(d, d.size() - 12, 2); i--; ) { if (a + 46 > d.size() || n4(d, a) != 0x02014b50) return false; const size_t q = n4(d, a + 28, 2), k = n4(d, a + 24), at = n4(d, a + 42);
        if (a + 46 + q > d.size() || at + 30 + q > d.size() || n4(d, a + 10, 2)) return false; const size_t b = at + 30 + n4(d, at + 26, 2) + n4(d, at + 28, 2); if (b + k > d.size()) return false;
        f_[std::string((const char*)&d[a + 46], q)] = Bytes(d.begin() + b, d.begin() + b + k); a += 46 + q + n4(d, a + 30, 2) + n4(d, a + 32, 2); }
    e.clear();
    for (const char* c : {"art", "backgrounds", "dancers", "ending", "menu", "music", "sounds", "voices"}) if (DIR* D = opendir((carpeta + "/" + c).c_str())) { while (dirent* q = readdir(D)) { const std::string n = std::string(c) + "/" + q->d_name; Bytes b; if (q->d_name[0] != '.' && leeFichero(carpeta + "/" + n, b)) f_[n] = b; } closedir(D); }
    return true;
}
std::vector<std::string> Datos::nombres(const std::string& c) const {
    std::vector<std::string> r; auto mira = [&](const std::string& n) { if (n.compare(0, c.size() + 1, c + "/") == 0) r.push_back(n.substr(c.size() + 1)); };
    for (auto& p : f_) mira(p.first);
    for (auto& p : im_) if (!f_.count(p.first)) mira(p.first);
    return r;
}
// The sections of patch.bin are explained in tools/patch.py
bool Datos::parche(const Rom& r, Rom& n, std::string& e) {
    e = "Damaged file: patch.bin"; const Bytes* p = busca("patch.bin"); if (!p || p->size() < 8 || memcmp(p->data(), "OTP1", 4)) return false;
    Infla z{p->data() + 4, p->size() - 4}; if (!z.corre()) return false; const Bytes& d = z.o; n = r;
    Bytes todo; for (auto* q : {&r.main, &r.sub, &r.gfx, &r.sprites}) todo.insert(todo.end(), q->begin(), q->end());
    auto spr = [&](size_t a) { return n4(n.sprites, a * 4); }; auto pon = [](Bytes& b, size_t a, uint32_t v) { for (int k = 0; k < 4; k++) b[a + k] = v >> 8 * k; };
    auto ocho = [](const Bytes& b, size_t a, uint32_t v) { for (int i = 0; i < 8; i++) if (b[a + i] < 16) { const int s = 28 - 4 * i; v = (v & ~(15u << s)) | (uint32_t)b[a + i] << s; } return v; };      // eight pixels: ours, or the ones of the game
    for (size_t a = 0; a + 20 <= d.size(); ) {
        const std::string s((const char*)&d[a], strnlen((const char*)&d[a], 16)); const size_t k = n4(d, a + 16); a += 20; if (a + k > d.size()) return false; Bytes b(d.begin() + a, d.begin() + a + k); a += k;
        Bytes* v = s == "main" ? &n.main : s == "sub" ? &n.sub : s == "gfx" ? &n.gfx : s == "sprites" ? &n.sprites : nullptr;
        if (v) { for (size_t i = 0; i + 12 <= k; ) { const size_t at = n4(b, i), l = n4(b, i + 4); const int de = (int)n4(b, i + 8); i += 12; if (at + l > v->size()) return false;
                if (de >= 0) { if (de + l > todo.size()) return false; memcpy(&(*v)[at], &todo[de], l); } else { if (i + 2 * l > k) return false; for (size_t j = 0; j < l; j++, i += 2) { uint8_t& q = (*v)[at + j]; q = v == &n.sprites ? (b[i] < 16 ? b[i] << 4 : q & 0xf0) | (b[i + 1] < 16 ? b[i + 1] : q & 15) : b[i] ? b[i + 1] : q ^ b[i + 1]; } } } }
        else if (s == "ice" || s == "policia" || s == "matricula") { Bytes o(k / 12 * 8); for (size_t i = 0, j = 0; i + 12 <= k; i += 12, j += 8) { memcpy(&o[j], &b[i], 4); pon(o, j + 4, ocho(b, i + 4, spr((s == "ice" ? 0 : (b[i + 1] & 3) << 16) | n4(b, i + 2, 2)))); } f_["art/" + s + ".bin"] = o; }
        else if (s == "jensen") { Bytes o(b.begin(), b.begin() + std::min<size_t>(32, k)); size_t i = 32; for (auto& q : {std::pair<size_t, size_t>(0x174de, 0x18380), std::pair<size_t, size_t>(0x3d644, 0x3d830)}) for (size_t j = q.first; j < q.second && i + 8 <= k; j++, i += 8) { o.resize(o.size() + 4); pon(o, o.size() - 4, ocho(b, i, spr(j))); } f_["art/jensen.bin"] = o; }
        else if (s == "firma") f_["backgrounds/firma.bin"] = b;
        else {                                                                    // a drawing made from a picture of the game: one byte per pixel
            const size_t def = n4(b, 0), h = n4(b, 4, 2), veces = n4(b, 6, 2), nc = n4(b, 8, 2); auto w = [&](size_t q) { return n.main[q] << 8 | n.main[q + 1]; }; if (def + 10 > n.main.size() || w(def + 2) != (int)h) return false;
            const size_t pt = w(def + 4), banco = w(def + 6), dir = w(def + 8), ini = 10 + nc * 4; Imagen I; I.w = pt * 8; I.h = h * veces; if (k != ini + I.w * I.h) return false; I.px.resize(I.w * I.h);
            for (int y = 0; y < I.h; y++) for (int x = 0; x < I.w; x++) { size_t c = b[ini + y * I.w + x]; if (c == 255) c = spr((banco & 3) << 16 | ((dir + y % h * pt + x / 8) & 0xffff)) >> (28 - 4 * (x & 7)) & 15; if (c >= nc) return false; I.px[y * I.w + x] = n4(b, 10 + c * 4); }
            im_["art/" + s + ".png"] = I; } }
    decryptRom(n); e.clear(); return true;
}
// Reader for PNG files with 8 bits per channel or less, not interlaced
static bool leePng(const std::vector<uint8_t>& d, Imagen& im, std::string& e, int maxW = 1024) {
    auto g = [&](size_t a) { return (uint32_t)d[a] << 24 | d[a + 1] << 16 | d[a + 2] << 8 | d[a + 3]; }; if (d.size() < 57 || g(0) != 0x89504e47) { e = "is not a PNG file"; return false; }
    int w = g(16), h = g(20), pr = d[24], tipo = d[25]; int can = tipo == 0 || tipo == 3 ? 1 : tipo == 4 ? 2 : tipo == 2 ? 3 : 4; if (w < 1 || h < 1 || w > maxW || h > 32768 || pr > 8 || (can > 1 && pr != 8) || d[28]) { e = "unsupported PNG format (use 8 bits, not interlaced)"; return false; }
    std::vector<uint8_t> z, pal, tr; for (size_t a = 8; a + 12 <= d.size(); ) { size_t k = g(a); uint32_t t = g(a + 4); if (k > d.size() - a - 12) break; auto* v = t == 0x49444154 ? &z : t == 0x504c5445 ? &pal : t == 0x74524e53 ? &tr : nullptr; if (v) v->insert(v->end(), d.begin() + a + 8, d.begin() + a + 8 + k); a += k + 12; }
    if (z.size() < 6) { e = "empty PNG"; return false; } Infla inf{z.data() + 2, z.size() - 2}; int fila = (w * can * pr + 7) / 8, bp = can * pr / 8; if (!bp) bp = 1; if (!inf.corre() || inf.o.size() < (size_t)(fila + 1) * h) { e = "damaged PNG"; return false; }
    std::vector<uint8_t>& o = inf.o; im.w = w; im.h = h; im.px.assign(w * h, 0);
    for (int y = 0; y < h; y++) { uint8_t *l = &o[y * (fila + 1) + 1], *u = y ? l - fila - 1 : nullptr; int fi = l[-1]; for (int x = 0; x < fila; x++) { int A = x >= bp ? l[x - bp] : 0, B = u ? u[x] : 0, C = u && x >= bp ? u[x - bp] : 0, p = 0;
            if (fi == 1) p = A; else if (fi == 2) p = B; else if (fi == 3) p = (A + B) / 2; else if (fi == 4) { int q = A + B - C, a = abs(q - A), b = abs(q - B), c = abs(q - C); p = a <= b && a <= c ? A : b <= c ? B : C; } l[x] += p; }
        for (int x = 0; x < w; x++) { uint32_t a = 255, r, g, bl; if (can == 1) { int v = l[x * pr / 8] >> (8 - pr - x * pr % 8) & ((1 << pr) - 1); if (tipo == 3) { if (pal.size() < (size_t)v * 3 + 3) v = 0; r = pal[v * 3]; g = pal[v * 3 + 1]; bl = pal[v * 3 + 2]; if ((size_t)v < tr.size()) a = tr[v]; } else r = g = bl = v * 255 / ((1 << pr) - 1); }
            else { uint8_t* q = l + x * can; r = q[0]; g = can > 2 ? q[1] : r; bl = can > 2 ? q[2] : r; if (can == 2 || can == 4) a = q[can - 1]; } im.px[y * w + x] = a << 24 | r << 16 | g << 8 | bl; } }
    return true;
}
bool Datos::png(const std::string& n, Imagen& im, std::string& e) const { if (const Bytes* b = busca(n)) return leePng(*b, im, e); auto i = im_.find(n); if (i == im_.end()) { e = "missing"; return false; } im = i->second; return true; }
bool leePng(const std::string& f, Imagen& im, std::string& e, int maxW) { Bytes b; if (!leeEntero(f, b)) { e = "missing"; return false; } return leePng(b, im, e, maxW); }
