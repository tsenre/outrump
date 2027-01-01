// SPDX-License-Identifier: GPL-3.0-or-later
#include "video.h"
#include <cstring>
#include <cmath>
#include <map>
#include <algorithm>
#include <cstdlib>
#include "datos.h"
#include "dibujos.h"
#include "fondo.h"

void Video::load(const uint8_t* g, const uint8_t* s, const uint8_t* r) {
    tiles_.resize(0x2000 * 64);
    for (int n = 0; n < 0x2000; n++) for (int y = 0; y < 8; y++) {
        int a = n * 8 + y;
        for (int x = 0; x < 8; x++) { int b = 7 - x;
            tiles_[n * 64 + y * 8 + x] = ((g[a] >> b) & 1) | (((g[a + 0x10000] >> b) & 1) << 1) | (((g[a + 0x20000] >> b) & 1) << 2); }
    }
    spr_.resize(0x40000);
    for (int i = 0; i < 0x40000; i++) spr_[i] = s[i*4] | s[i*4+1] << 8 | s[i*4+2] << 16 | (uint32_t)s[i*4+3] << 24;
    road_.assign(513 * 512, 3);
    for (int y = 0; y < 512; y++) { const uint8_t* p = r + (y & 0xff) * 0x40 + (y >> 8) * 0x8000;
        for (int x = 0; x < 512; x++) { int b = ~x & 7; uint8_t v = ((p[x/8] >> b) & 1) | (((p[x/8 + 0x4000] >> b) & 1) << 1);
            if (x >= 248 && x < 256 && v == 3) v |= 4;               // centre line
            road_[y * 512 + x] = v; } }
}

// Each definition in the ROM is 5 sizes of 10 bytes: width, height, words per line, bank and address. Our drawing is fitted over the painted part of each size
bool Video::fondos(const Datos& d, std::string& aviso) { fondo_ = std::make_shared<Fondo>(); if (!fondo_->carga(d, aviso)) fondo_.reset(); return !!fondo_; }
int Video::dibujos(const Datos& D, const uint8_t* rom, std::string& aviso) {
    poli_[0].clear(); poli_[1].clear();
    if (Lector h{D.busca("art/ice.bin")}; h.b) { uint8_t q[8]; ice_[0].assign(spr_.begin(), spr_.begin() + 0x10000); ice_[1] = ice_[0]; while (h.lee(q, 8)) ice_[q[0] & 1][q[2] | q[3] << 8] = q[4] | q[5] << 8 | q[6] << 16 | (uint32_t)q[7] << 24; }
    for (const char* n : {"art/policia.bin", "art/matricula.bin"}) if (Lector h{D.busca(n)}; h.b) { uint8_t q[8]; if (poli_[0].empty()) poli_[0] = poli_[1] = spr_; while (h.lee(q, 8)) poli_[q[0] & 1][(q[1] & 3) << 16 | q[2] | q[3] << 8] = q[4] | q[5] << 8 | q[6] << 16 | (uint32_t)q[7] << 24; }     // side, bank, address and eight pixels
    jen_.clear(); jen3_.clear(); if (Lector h{D.busca("art/jensen.bin")}; h.b) { const size_t n = 0x8380 - 0x74de; std::vector<uint32_t> q(n); if (h.lee(colj_, 32) && h.lee(q.data(), 4 * n)) { jen_.assign(spr_.begin() + 0x10000, spr_.begin() + 0x20000); std::copy(q.begin(), q.end(), jen_.begin() + 0x74de); q.resize(0xd830 - 0xd644); if (h.lee(q.data(), 4 * q.size())) { jen3_.assign(spr_.begin() + 0x30000, spr_.begin() + 0x40000); std::copy(q.begin(), q.end(), jen3_.begin() + 0xd644); } } }
    propio_.clear(); suelto_.clear(); memset(hay_, 0, sizeof hay_); std::vector<std::string> n; for (const std::string& s : D.nombres("art")) if (s.size() > 4 && s.substr(s.size() - 4) == ".png") n.push_back(s.substr(0, s.size() - 4));
    auto w = [&](unsigned a) { return rom[a] << 8 | rom[a + 1]; };
    std::vector<std::pair<std::string, std::string>> hacer; for (auto& s : n) { if (s.find('.') != std::string::npos) continue; std::string u = s; if (u.size() > 6 && u.substr(u.size() - 6) == "-vario") u.resize(u.size() - 6); size_t q = u.find("-recto"); if (q == std::string::npos) hacer.push_back({s, u}); else { std::string a = u.substr(0, q), z = u.substr(q + 6); hacer.push_back({s, a + z}); hacer.push_back({s, a + "-esp" + z}); } }
    for (auto& par : hacer) { const std::string &s = par.first, &clave = par.second; auto mal = [&](const std::string& q) { aviso += s + ".png: " + q + "\n"; };
        const bool suelto = clave.compare(0, 3, "rom") == 0;      // rom27d36: the definition, by its address in the ROM (for what is not in the table of objects)
        char* fin; unsigned k = strtoul(clave.c_str() + (suelto ? 3 : 0), &fin, 16); std::string r = fin; if (r.size() > 2 && r[0] == '-' && r[1] == 'e' && isdigit((uint8_t)r[2])) { char* z; int et = strtol(r.c_str() + 2, &z, 10); if (et < 1 || et > 16) { mal("the stage goes from 1 to 16"); continue; } r = std::string(z); }
        if (r.compare(0, 4, "-izq") == 0 || r.compare(0, 4, "-der") == 0) r.erase(0, 4); const bool esp = r.compare(0, 4, "-esp") == 0; if (esp) r.erase(0, 4);
        auto gira = [&](Imagen& I) { if (esp) for (int y = 0; y < I.h; y++) std::reverse(I.px.begin() + y * I.w, I.px.begin() + (y + 1) * I.w); };       // the game draws it mirrored: it is kept the other way round so that it comes out as in the PNG
        if (fin == clave.c_str() || (!suelto && k > 0x3ff) || (r != "" && r != "-b")) { mal("unknown name"); continue; }
        unsigned e = 0x28038 + k * 16, def = suelto ? k : w(e) << 16 | w(e + 2); if (def < 0x20000 || def > 0x2ff00) { mal("that object has no picture"); continue; }
        auto P = std::make_shared<Propio>(); int caja[5][4]; Imagen im[5]; std::string er; bool ok = true;
        for (int t = 0; t < 5 && ok; t++) { auto& T = P->t[t]; unsigned a = def + t * 10; T.p = w(a + 4); T.h = w(a + 2); T.banco = w(a + 6); T.dir = w(a + 8); if (T.p < 1 || T.p > 40 || T.h < 1 || T.h > 255 || T.banco > 3) { T = Propio::Talla(); if (!t) ok = false; continue; }
            int* c = caja[t]; c[0] = c[1] = 999; c[2] = c[3] = -1; for (int y = 0; y < T.h; y++) for (int x = 0; x < T.p * 8; x++) { int v = spr_[T.banco * 0x10000 + ((T.dir + y * T.p + x / 8) & 0xffff)] >> (28 - 4 * (x & 7)) & 15; if (v && v != 15) { c[0] = std::min(c[0], x); c[1] = std::min(c[1], y); c[2] = std::max(c[2], x); c[3] = std::max(c[3], y); } } }
        if (!ok) { mal("strange definition"); continue; }
        if (!D.png("art/" + s + ".png", im[0], er)) { mal(er); continue; }
        gira(im[0]);
        if (im[0].w != P->t[0].p * 8 || im[0].h % P->t[0].h) { mal("size must be " + std::to_string(P->t[0].p * 8) + "x" + std::to_string(P->t[0].h) + " (or that height several times, if it is animated)"); continue; }
        P->n = im[0].h / P->t[0].h;
        auto c5 = [&](uint32_t v) { if (suelto && (v >> 8 & 0xffff) == 0xff00 && (v & 255) < 16) return (uint16_t)(0x8000 | (v & 15));       // ff000c = "whatever colour 12 is in the game at that moment": the sleeve of the mechanic
            auto f = [](int x) { return (x * 31 + 127) / 255; }; int R = f(v >> 16 & 255), G = f(v >> 8 & 255), B = f(v & 255); return (uint16_t)(R >> 1 | (R & 1) << 12 | (G >> 1) << 4 | (G & 1) << 13 | (B >> 1) << 8 | (B & 1) << 14); };
        int nc = 0; for (uint32_t v : im[0].px) if (v >> 24 > 200) { uint16_t q = c5(v); int j = 1; while (j <= nc && P->col[j] != q) j++; if (j > nc) { if (nc == 15) { nc = 99; break; } P->col[++nc] = q; } }
        if (nc == 99) { mal("has more than 15 colours"); continue; }
        auto cerca = [&](uint32_t v) { if (v >> 24 <= 200) return v >> 24 < 50 ? 0 : 16; uint16_t q = c5(v); for (int j = 1; j <= nc; j++) if (P->col[j] == q) return j; int m = 1, md = 1 << 30; for (int j = 1; j <= nc; j++) { int cc = P->col[j], d = 0; int s5[3] = {(cc << 1 & 30) | (cc >> 12 & 1), (cc >> 3 & 30) | (cc >> 13 & 1), (cc >> 7 & 30) | (cc >> 14 & 1)}; for (int z = 0; z < 3; z++) { int u = (int)(v >> (16 - 8 * z) & 255) - s5[z] * 255 / 31; d += u * u; } if (d < md) { md = d; m = j; } } return m; };
        for (int t = 0; t < 5; t++) { auto& T = P->t[t]; if (!T.p) continue; T.px.assign(T.p * 8 * T.h * P->n, 0); const Imagen* I = &im[0]; bool suya = !t;
            if (t) { std::string f = "art/" + s + "." + std::to_string(t + 1) + ".png"; if (D.hay(f)) { if (!D.png(f, im[t], er) || im[t].w != T.p * 8 || im[t].h != T.h * P->n) mal("size " + std::to_string(t + 1) + " must be " + std::to_string(T.p * 8) + "x" + std::to_string(T.h * P->n)); else { gira(im[t]); I = &im[t]; suya = true; } } }
            if (suya) { for (size_t i = 0; i < T.px.size(); i++) T.px[i] = cerca(I->px[i]); continue; }
            if (caja[t][2] < 0 || caja[0][2] < 0) continue; double ex = double(caja[0][2] - caja[0][0] + 1) / (caja[t][2] - caja[t][0] + 1), ey = double(caja[0][3] - caja[0][1] + 1) / (caja[t][3] - caja[t][1] + 1);
            for (int f = 0; f < P->n; f++) for (int y = 0; y < T.h; y++) for (int x = 0; x < T.p * 8; x++) { const int h0 = P->t[0].h; const uint32_t* foto = &I->px[f * h0 * I->w]; uint8_t& sale = T.px[(f * T.h + y) * T.p * 8 + x]; double x0 = caja[0][0] + (x - caja[t][0]) * ex, y0 = caja[0][1] + (y - caja[t][1]) * ey, sm[3] = {}, tot = 0, op = 0, so = 0;       // average of the pixels that fall inside
                for (int j = std::max(0, (int)floor(y0)); j < std::min<double>(h0, y0 + ey); j++) for (int i = std::max(0, (int)floor(x0)); i < std::min<double>(I->w, x0 + ex); i++) { double k = (std::min(i + 1., x0 + ex) - std::max((double)i, x0)) * (std::min(j + 1., y0 + ey) - std::max((double)j, y0)); if (k <= 0) continue; tot += k; uint32_t v = foto[j * I->w + i]; if (v >> 24 <= 200) { if (v >> 24 >= 50) so += k; continue; } op += k; for (int z = 0; z < 3; z++) sm[z] += k * (v >> (16 - 8 * z) & 255); }
                if (tot > 0 && op * 2 < ex * ey) { if ((op + so) * 2 >= ex * ey) sale = 16; } else if (tot > 0) sale = cerca(0xff000000u | (uint32_t)lround(sm[0] / op) << 16 | (uint32_t)lround(sm[1] / op) << 8 | (uint32_t)lround(sm[2] / op)); } }
        P->vario = s != clave && s.size() > 6 && s.substr(s.size() - 6) == "-vario"; propio_[clave] = P; if (suelto) suelto_.push_back(P); else hay_[k] = true; }
    return (int)propio_.size();
}
// ---- The disco troupe that dances at the last finish line and in the picture of the ending, in place of the band
static const int BW = 40, BH = 64, PASOS = 14; enum { BYD, GRUA, CORRE, RIGGED, FGANA, FPIERDE, TURBA, MAGNATE = 12, RECORDS = 18 };
int Video::grupo(const Datos& D, std::string& aviso) {
    int n = 0; for (int k = 0; k < 7; k++) { bailan_[k].clear(); std::string f = "dancers/" + std::to_string(k + 1) + ".png", e; if (!D.hay(f)) continue; Imagen I; if (!D.png(f, I, e)) { aviso += f + ": " + e + "\n"; continue; }
        if (I.w != BW || I.h != BH * PASOS) { aviso += f + ": size must be " + std::to_string(BW) + "x" + std::to_string(BH * PASOS) + "\n"; continue; }
        std::vector<uint8_t> v(I.px.size()); int nc = 0; for (size_t i = 0; i < v.size(); i++) { uint32_t q = I.px[i]; if (q >> 24 <= 200) continue; auto c = [&](int s) { return ((int)(q >> s & 255) * 31 + 127) / 255; }; int R = c(16), G = c(8), B = c(0); uint16_t w = R >> 1 | (R & 1) << 12 | (G >> 1) << 4 | (G & 1) << 13 | (B >> 1) << 8 | (B & 1) << 14; int j = 1; while (j <= nc && colb_[k][j] != w) j++; if (j > nc) { if (nc == 15) { nc = 99; break; } colb_[k][++nc] = w; } v[i] = j; }
        if (nc == 99) { aviso += f + ": has more than 15 colours\n"; continue; } bailan_[k] = std::move(v); n++; }
    if (n < 7) for (auto& b : bailan_) b.clear();
    // the pieces of the two endings: name, size and frames. The big pictures are optional: without them, the one of the game is shown
    static const struct { const char* n; int w, h, f, col; } Q[19] = {{"byd", 104, 56, 4, 30}, {"grua", 224, 60, 4, 30}, {"corre", 40, 54, 6, 30}, {"rigged", 214, 46, 5, 30}, {"foto-gana", 572, 224, 1, 255}, {"foto-pierde", 572, 224, 1, 255}, {"turba1", 64, 54, 2, 30}, {"turba2", 64, 54, 2, 30}, {"turba3", 64, 54, 2, 30}, {"turba4", 64, 54, 2, 30}, {"turba5", 64, 54, 2, 30}, {"turba6", 64, 54, 2, 30}, {"magnate1", 64, 54, 2, 30}, {"magnate2", 64, 54, 2, 30}, {"magnate3", 64, 54, 2, 30}, {"magnate4", 64, 54, 2, 30}, {"magnate5", 64, 54, 2, 30}, {"magnate6", 64, 54, 2, 30}, {"records", 572, 224, 1, 255}};
    for (int k = 0; k < 19; k++) { Lamina L; std::string f = std::string("ending/") + Q[k].n + ".png", e; pieza_[k] = L; if (!D.hay(f)) continue; Imagen I; if (!D.png(f, I, e)) { aviso += f + ": " + e + "\n"; continue; } if (I.w != Q[k].w || I.h != Q[k].h * Q[k].f) { aviso += f + ": wrong size\n"; continue; }
        std::map<uint16_t, int> hay; L.w = I.w; L.h = Q[k].h; L.n = Q[k].f; L.col.assign(1, 0); L.px.resize(I.px.size()); bool muchos = false; for (size_t i = 0; i < I.px.size() && !muchos; i++) { uint32_t q = I.px[i]; if (q >> 24 <= 200) continue; auto c = [&](int s) { return ((int)(q >> s & 255) * 31 + 127) / 255; }; int R = c(16), G = c(8), B = c(0); uint16_t w = R >> 1 | (R & 1) << 12 | (G >> 1) << 4 | (G & 1) << 13 | (B >> 1) << 8 | (B & 1) << 14; auto r = hay.insert({w, (int)L.col.size()}); if (r.second) { L.col.push_back(w); muchos = (int)L.col.size() > Q[k].col + 1 + (Q[k].col == 30 && L.col.size() > 16); if (Q[k].col == 30 && L.col.size() == 16) L.col.push_back(0); /* 16 is the transparent colour of the second palette */ } L.px[i] = r.first->second; }
        if (muchos) { aviso += f + ": has too many colours\n"; continue; } pieza_[k] = std::move(L); }
    return n;
}
// The two endings. If you win, a tow truck takes the blue car away with its tariff and the tycoons run after it; if the rival wins, he drives across the screen with the girl and Trump runs after them
void Video::escena(const VideoMem& m) {
    auto pinta = [&](int k, double x, int pie, int f) { const Lamina& L = pieza_[k]; if (!L.n) return; if (apunta_ && k != RIGGED) { apunta_->push_back({k, f % L.n, x, (double)(pie - L.h), L.w, L.h}); return; } const int U = (k < FGANA ? 96 + k * 2 : 104 + (k - TURBA) % 6 * 2) /* two palettes for each piece, from 96 to 115; the mob and the tycoons are never on screen together */; std::copy(L.col.begin(), L.col.end(), colp_ + U * 16); const uint8_t* p = &L.px[f % L.n * L.w * L.h]; const int x0 = (int)std::floor(x), y = pie - L.h;
        for (int j = 0; j < L.h; j++) for (int i = 0; i < L.w; i++) { const int c = p[j * L.w + i], X = x0 + i, Y = y + j; if (c && X >= -M && X < 320 + M && Y >= 0 && Y < H) buf_[Y * W + X + M] = 0xb000 | U << 4 | c; } };
    const double t = (m.foto - 1 + adelanto_) / 60.; const int SUELO = 206, f = m.foto / 4;
    if (!m.pierde) { const double u = std::fmod(t, (2 * M + 320 + 530) / 66. + 2) - 1, x = 320 + M - 66 * u;       // behind the tow truck, the tycoons: first, the owner of the car
        if (u > 0) { for (int k = 5; k >= 0; k--) pinta(MAGNATE + k, x + 226 + k * 47 + (k ? 3 : 2) * std::sin(t * (1.1 + k * .17) + k * 2), SUELO + 1 + (k & 1) * 3, (m.foto + k * 5) / 7); pinta(GRUA, x, SUELO, f); } return; }
    // the rival's car with the girl, Trump losing ground behind it and, a few metres away, the mob
    const double s = std::fmod(t, (2 * M + 320 + 640) / 80. + 2.5) - 1, x = 320 + M - 80 * s;
    if (s > 0) { static const int fila[6] = {0, 3, 2, 1, 4, 5}; for (int k = 5; k >= 0; k--) { const int q = fila[k]; pinta(TURBA + q, x + 206 + 6 * s + k * 46 + 3 * std::sin(t * (1.1 + q * .17) + q * 2), SUELO + 1 + (k & 1) * 3, (m.foto + q * 5) / 7); } pinta(CORRE, x + 116 + 5 * s, SUELO + 2, m.foto / 5); pinta(BYD, x, SUELO, f / 2); }
    const int g = m.foto / 4 % 30; pinta(RIGGED, 53, 53, g < 5 ? g : 0);
}
void Video::baila(const VideoMem& m, int donde) {
    const int ANCHO = 112, x0 = donde == 1 ? -M + 2 : 320 + M - ANCHO - 2, suelo = donde == 1 ? 82 : 208, U0 = 120 /* palettes: 120-125 the troupe, 126 the dance floor, 127 Trump */; const double g = std::max(0, m.baile - 1) / m.compas; const int golpe = (int)g, medio = (int)(g * 2) & 1; const bool triste = m.pierde && m.baile > 130;       // if the rival wins, the party lasts two seconds
    auto pon = [&](int x, int y, int hueco, int c) { if (x >= -M && x < 320 + M && y >= 0 && y < H) buf_[y * W + x + M] = 0xb000 | hueco << 4 | c; };
    // the dance floor: tiles in perspective that change colour on each beat, and its edge
    static const uint8_t luz[6][3] = {{31, 6, 10}, {31, 27, 4}, {6, 28, 10}, {5, 22, 31}, {24, 8, 31}, {31, 15, 3}}; uint16_t* c = colp_ + (U0 + 6) * 16; auto col = [](int R, int G, int B) { return (uint16_t)(R >> 1 | (R & 1) << 12 | (G >> 1) << 4 | (G & 1) << 13 | (B >> 1) << 8 | (B & 1) << 14); };
    for (int k = 0; k < 6; k++) for (int t = 0; t < 2; t++) c[1 + k + t * 6] = col(luz[k][0] * (5 - 2 * t) / 5, luz[k][1] * (5 - 2 * t) / 5, luz[k][2] * (5 - 2 * t) / 5); c[13] = col(5, 5, 8); c[14] = col(12, 12, 17); c[15] = col(25, 26, 31);
    const int alto = 14, arr = suelo - alto + 3; for (int y = 0; y < alto; y++) { const int dentro = 8 - y * 8 / alto, fila = y < 4 ? 0 : y < 8 ? 1 : 2; const bool junta = y == 3 || y == 7; for (int x = dentro; x < ANCHO - dentro; x++) { double u = (x - dentro) * 8. / (ANCHO - 2 * dentro); int b = (int)u; bool j = junta || b != (int)((x - dentro - 1) * 8. / (ANCHO - 2 * dentro)) || x == dentro; pon(x0 + x, arr + y, U0 + 6, j ? 13 : 1 + (b * 5 + fila * 7 + golpe * (1 + (b + fila) % 2)) % 6 + ((b + fila + golpe) & 1 ? 6 : 0)); } }
// the edge: a LED sign that changes every four beats
    static const struct { char l; uint8_t f[7]; } LED[] = {{'A', {14, 17, 17, 31, 17, 17, 17}}, {'B', {30, 17, 17, 30, 17, 17, 30}}, {'C', {14, 17, 16, 16, 16, 17, 14}}, {'D', {30, 17, 17, 17, 17, 17, 30}}, {'E', {31, 16, 16, 30, 16, 16, 31}}, {'G', {14, 17, 16, 23, 17, 17, 14}}, {'H', {17, 17, 17, 31, 17, 17, 17}}, {'I', {28, 8, 8, 8, 8, 8, 28}}, {'M', {17, 27, 21, 21, 17, 17, 17}}, {'N', {17, 25, 21, 19, 17, 17, 17}}, {'O', {14, 17, 17, 17, 17, 17, 14}},
        {'R', {30, 17, 17, 30, 20, 18, 17}}, {'S', {15, 16, 16, 14, 1, 1, 30}}, {'T', {31, 4, 4, 4, 4, 4, 4}}, {'U', {17, 17, 17, 17, 17, 17, 14}}, {'V', {17, 17, 17, 17, 17, 10, 4}}, {'W', {17, 17, 17, 21, 21, 27, 17}}, {'Y', {17, 17, 10, 4, 4, 4, 4}}, {'.', {0, 0, 0, 0, 0, 0, 16}},
        {'F', {31, 16, 16, 30, 16, 16, 16}}, {'K', {17, 18, 20, 24, 20, 18, 17}}, {'L', {16, 16, 16, 16, 16, 16, 31}}, {'P', {30, 17, 17, 30, 16, 16, 16}}, {'0', {14, 17, 19, 21, 25, 17, 14}}, {'2', {14, 17, 1, 6, 8, 16, 31}}, {'%', {25, 26, 2, 4, 8, 11, 19}}};
    static const char* const DICE[2][4] = {{"NO Y.M.C.A. RIGHTS", "SO WE MADE OUR OWN", "MUCH BETTER SONG", "EVERYBODY SAYS SO"}, {"STOP THE COUNT", "FAKE FINISH LINE", "WE WANT A RECOUNT", "200% TARIFFS"}}; const int pag = golpe / 4 % 4; const char* txt = DICE[triste][pag]; auto ancho = [](char q) { return q == ' ' ? 4 : q == '.' ? 2 : q == 'I' ? 4 : 6; };
    for (int y = 0; y < 11; y++) for (int x = 0; x < ANCHO; x++) pon(x0 + x, arr + alto + y, U0 + 6, y == 0 || y == 10 ? ((x + golpe * 3) % 6 < 2 ? 15 : 14) : x == 0 || x == ANCHO - 1 ? 14 : 13);
    int lx = -1; for (const char* q = txt; *q; q++) lx += ancho(*q); lx = x0 + (ANCHO - lx) / 2; for (const char* q = txt; *q; lx += ancho(*q++)) for (auto& L : LED) if (L.l == *q) for (int y = 0; y < 7; y++) for (int x = 0; x < 5; x++) if (L.f[y] >> (4 - x) & 1) pon(lx + x, arr + alto + 2 + y, U0 + 6, pag == 0 && medio ? 15 : pag == 0 ? 1 : 2);
    // the steps: eight beats of dancing, two of clapping and the letters U, S, A with the arms
    static const int8_t orden[7] = {1, 4, 0, 2, 3, 5, 6}, SITIO[7] = {9, 23, 36, 75, 88, 101, 56}, SUBE[7] = {1, 8, 2, 2, 8, 1, -1}; const int t = golpe % 16;
    for (int q : orden) { if (q == 6 && m.pierde && donde == 2) continue;      // Trump is running after the car
        const int H7 = U0 + (q == 6 ? 7 : q); memcpy(colp_ + H7 * 16, colb_[q], 32); int p = t < 8 ? ((q == 6 ? t : t + q) & 1) * 2 + medio : t < 10 ? 4 + medio : 6 + (t - 10) / 2 * 2 + medio; if (triste) p = 12 + ((m.baile / 40 + q * 2) % 5 == 0); const uint8_t* f = &bailan_[q][p * BW * BH]; const int bx = x0 + SITIO[q] - BW / 2, by = suelo - SUBE[q] - 62; if (apunta_) { apunta_->push_back({100 + q, p, (double)bx, (double)by, BW, BH}); continue; }
        for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) if (f[y * BW + x]) pon(bx + x, by + y, H7, f[y * BW + x]); }
}
const Propio* Video::propio(const Trozo& t, int etapa) const {
    if (!t.obj && propios) for (auto& P : suelto_) for (auto& q : P->t) if (q.p && t.banco == q.banco && t.dir >= q.dir && t.dir < q.dir + q.p * q.h) return P.get();
    if (!t.obj || !propios || !hay_[((t.obj & 0x7ff) - 1) & 0x3ff]) return nullptr; char b[2][16]; snprintf(b[0], 16, "%x-e%d", (t.obj & 0x7ff) - 1, etapa); snprintf(b[1], 16, "%x", (t.obj & 0x7ff) - 1); const char* lado = t.obj & 0x8000 ? "-izq" : "-der"; const bool e = (t.xd > 0) == t.flip, p = t.obj & 0x4000;
    for (int k = etapa ? 0 : 8; k < 16; k++) { if ((!(k & 4) && !e) || (!(k & 2) && !p)) continue;                      // from the most specific to the most general
        auto i = propio_.find(std::string(b[k >> 3]) + (k & 1 ? "" : lado) + (k & 4 ? "" : "-esp") + (k & 2 ? "" : "-b")); if (i != propio_.end()) return i->second.get(); }
    return nullptr;
}

// The backgrounds are strips of 4 pages (0-3 and 4-7) or 3 (8-a and b-d), and the game only sets up two: the visible one and the one on its left. A wide screen also needs the one on its right
static int derecha(int q0, int q1) {
    if (q0 < 8) return q1 == ((q0 & 4) | ((q0 + 1) & 3)) ? (q0 & 4) | ((q0 + 3) & 3) : q1;
    int b = q0 < 11 ? 8 : 11; return q0 < 14 && q1 == b + (q0 - b + 1) % 3 ? b + (q0 - b + 2) % 3 : q1;
}
// The final picture (CONGRATULATIONS) is only drawn for 4:3: on the right the plain background goes on and on the left the treetop and the shadow, using their own pieces back and forth
static int foto(int x, int y) {
    if (x >= 320) return 319;
    int w = y < 96 ? 48 : y >= 176 && y < 216 ? 24 : 0; if (x >= 0 || !w) return std::max(x, 0);
    int k = (-1 - x) % (2 * w); return k < w ? k : 2 * w - 1 - k;
}
// The picture of the high score table (the car with the couple) is cut by the left edge of the screen: on a wide screen it is moved to that edge, with the driver, the wheel and the
// headlight (which are separate drawings), and the plain background goes on at the right
static bool records(const Vista& v) {
    const uint16_t* t = v.m->text; return !v.xs[0] && !v.xs[1] && !v.ys[0] && !v.ys[1] && t[0x740] == 0 && t[0x741] == 0x8888 && (v.m->tile[8 * 0x800 + 7 * 64 + 28] & 0x1fff) == 0x1331;
}
void Video::plane(const Vista& v, int which, int cat, uint8_t p) {
    const VideoMem& m = *v.m; const uint16_t *t = m.text; uint16_t xs = v.xs[which], ys = v.ys[which], pg = t[0x740 + which];
    const bool fin = M && !xs && !ys && pg == 0x8888 && (m.tile[8 * 0x800 + 9 * 64 + 24] & 0x1fff) == 0x1149;
    const bool rec = M && !mesa_ && records(v); const Fondo* F = fondo_ && propios && fondo_->activo() ? fondo_.get() : nullptr;
    for (int y = 0; y < H; y++) for (int x = -M; x < 320 + M; ) {
        uint16_t ex = xs, ey = ys, ep = pg; int run = 320 + M - x;
        if (ys & 0x8000) { int col = (x + 8 + 256) / 16 - 16; ey = t[0x78b + 0x20 * which + (col < 0 ? 0 : col > 20 ? 20 : col)]; run = 16 - (x + 8 + 256) % 16; if (run > 320 + M - x) run = 320 + M - x; }
        if (xs & 0x8000) { ex = t[0x7c0 + 0x20 * which + y / 8]; 
            if (ex & 0x8000) { ex = t[0x74e + which]; ey = t[0x74a + which]; ep = t[0x742 + which]; } }
        int sy = (y + ey) & 0x1ff;
        for (int k = 0; k < run; k++, x++) {
            int sx = ((fin ? foto(x, y) : rec ? std::min(x + M, 319) : x) + 0xc0 - ex) & 0x3ff;               // the screen starts at column 24
            int q = (sy >> 8 & 1) * 2 + (sx >> 9 & 1);
            int page = (ep >> (4 * q)) & 15;
            if (M && x >= 320 && x + 0xc0 - (ex & 0x3ff) >= 512 && x + 0xc0 - (ex & 0x3ff) < 1024) page = derecha((ep >> (4 * (q & 2))) & 15, page);
            uint16_t w = m.tile[page * 0x800 + (sy >> 3 & 31) * 64 + (sx >> 3 & 63)];
            if ((w >> 15) != cat) continue;
            int c = tiles_[(w & 0x1fff) * 64 + (sy & 7) * 8 + (sx & 7)];
            if (F && sy < 256) { const uint16_t* f = F->capa(which, page); if (f) { uint16_t q = f[sy * Fondo::ANCHO + (sx & 511)]; if (q == Fondo::BORRA) continue; if (q == Fondo::LUZ) { if (!c) { idx[y*W+x+M] |= 0x2000; continue; } } else if (q && (q & 0x8000 || !c)) { idx[y*W+x+M] = 0x4800 | ((q & 0xfff) - 1); pri_[y*W+x+M] |= p; continue; } } }
            if (c && mesa_ && which) { const uint16_t q = m.pal[(w >> 6 & 0x7f) * 8 + c]; if (x < 120 || x > 276 || !((q & 15) > (q >> 8 & 15) + 3 || (x > 228 && y > 183 && (q >> 8 & 15) > 6))) continue; }      // all that is left of the car of the game are the shadows of the girl and her shoes, which are in the same layer
            if (c) { idx[y*W+x+M] = (w >> 6 & 0x7f) * 8 + c; pri_[y*W+x+M] |= p; }
        }
    }
}

void Video::text(const VideoMem& m, int cat, uint8_t p) {
    for (int y = 0; y < H; y++) for (int x = 0; x < 320; x++) {
        uint16_t w = m.text[(y >> 3) * 64 + 24 + (x >> 3)];
        if ((w >> 15) != cat) continue;
        int c = tiles_[(w & 0x1ff) * 64 + (y & 7) * 8 + (x & 7)];
        if (c) { idx[y*W+x+M] = (w >> 9 & 7) * 8 + c; pri_[y*W+x+M] |= p; }
    }
}

void lineas(const uint16_t* r, Linea* l) {
    for (int y = 0; y < 224; y++) { int a = r[y], b = r[0x100 + y]; l[y] = {(uint16_t)a, (uint16_t)b, r[0x200 + (a & 0x1ff)], r[0x400 + (b & 0x1ff)], r[0x600 + (a & 0x1ff)], r[0x600 + (b & 0x1ff)]}; }
}
void Video::roadLayer(const Vista& v, bool fg) {
    static const uint8_t pm[2][8] = {{0x80,0x81,0x81,0x87,0,0,0,0x00},{0x81,0x81,0x81,0x8f,0,0,0,0x80}};
    int ctl = v.m->roadctl & 3;
    for (int y = 0; y < H; y++) {
        const Linea& L = v.road[M && y == H - 1 && (v.road[y - 1].d0 & v.road[y - 1].d1 & 0x800) ? y - 1 : y]; int d0 = L.d0, d1 = L.d1; uint16_t* o = idx + y * W;
        if (!fg) {
            int c = -1;
            if (ctl <= 1) { if (d0 & 0x800) c = d0 & 0x7f; else if (ctl == 1 && (d1 & 0x800)) c = d1 & 0x7f; }
            else { if (d1 & 0x800) c = d1 & 0x7f; else if (ctl == 2 && (d0 & 0x800)) c = d0 & 0x7f; }
            if (c >= 0) for (int x = 0; x < W; x++) o[x] = 0x780 | c;
            continue;
        }
        if ((d0 & 0x800) && (d1 & 0x800)) continue;
        const uint8_t* s0 = &road_[((d0 & 0x800) ? 512 : (d0 >> 1 & 0xff)) * 512];
        const uint8_t* s1 = &road_[((d1 & 0x800) ? 512 : 256 + (d1 >> 1 & 0xff)) * 512];
        int h0 = L.h0 & 0xfff, h1 = L.h1 & 0xfff, c0 = L.c0, c1 = L.c1;
        uint16_t t[0x18] = {};
        t[0] = 0x400 ^ (c0 & 1); t[1] = 0x402 ^ (c0 >> 1 & 1); t[2] = 0x404 ^ (c0 >> 2 & 1);
        t[3] = (d0 & 0x200) ? t[0] : (0x420 ^ (c0 >> 8 & 15)); t[7] = 0x406 ^ (c0 >> 3 & 1);
        t[16] = 0x408 ^ (c1 >> 4 & 1); t[17] = 0x40a ^ (c1 >> 5 & 1); t[18] = 0x40c ^ (c1 >> 6 & 1);
        t[19] = (d1 & 0x200) ? t[16] : (0x430 ^ (c1 >> 8 & 15)); t[23] = 0x40e ^ (c1 >> 7 & 1);
        if (ctl == 0 && (d0 & 0x800)) continue;
        if (ctl == 3 && (d1 & 0x800)) continue;
        h0 = (h0 - 0x5f8 - M) & 0x7ff; h1 = (h1 - 0x5f8 - M) & 0x7ff;
        for (int x = 0; x < W; x++) {
            int p0 = h0 < 0x200 ? s0[h0] : 3, p1 = h1 < 0x200 ? s1[h1] : 3;
            bool one = ctl == 3 || (ctl != 0 && ((pm[ctl == 2][p0] >> p1) & 1));
            o[x] = one ? t[16 + p1] : t[p0];
            h0 = (h0 + 1) & 0x7ff; h1 = (h1 + 1) & 0x7ff;
        }
    }
}

// Stripes of grass, sand or sea: drawings made for each size, never stretched. They and the clouds end just outside the 4:3 area: on a wide screen they go on mirrored
// Hedges and fences are wide drawings too, but they are stretched (some well above their natural size): those are normal objects
static void marca(std::vector<Trozo>& t) {
    struct Fam { std::map<int, std::pair<int, int>> e; bool estira = false; int id = 0; }; std::map<int, Fam> F;      // by colour and width: drawings of different heights at the same scale
    static std::map<int, int> hace;                        // stripes seen a moment ago: do not switch them off for a single step (the water of the puddles, 24 wide, is not one)
    for (auto& h : hace) if (h.second) h.second--;
    auto clave = [](const Trozo& q) { return q.cp << 8 | std::abs(q.pitch); };
    for (auto& q : t) if (std::abs(q.pitch) >= 24) { Fam& f = F[clave(q)]; f.estira |= q.hz > 39000; f.id = q.banco << 8 | std::abs(q.pitch); auto r = f.e.insert({q.hz, {q.alto, q.alto}}); auto& e = r.first->second; e.first = std::min(e.first, q.alto); e.second = std::max(e.second, q.alto); }
    for (auto& [k, f] : F) if (!f.estira && (f.id & 255) >= 28) for (auto& e : f.e) if (e.first > 30000 && e.first < 34500 && e.second.second > e.second.first + 1) hace[f.id] = 40;
    auto normal = [&](const Trozo& q) { return std::abs(q.pitch) < 24 || F[clave(q)].estira; };
    for (auto& q : t) if (!normal(q) && hace[F[clave(q)].id]) { q.franja = 2; q.espejo = true; }
    for (auto& q : t) if (!normal(q) && !q.espejo) for (auto& r : t) if (r.xd == -q.xd && r.cp == q.cp && r.hz == q.hz && r.top == q.top && r.dir == q.dir && std::abs(r.x - q.x) < 100) { q.espejo = r.espejo = true; break; }
}
// In the stone tunnel, the game gives the first arch of a bend its two pillars and half a beam: complete it with its twin
static void viga(std::vector<Trozo>& v) {
    static struct { int hz = 0, xd = 0, vida = 0; } ant; if (ant.vida) ant.vida--;
    auto es = [](const Trozo& q) { int p = std::abs(q.pitch); return q.banco == 2 && q.dir >= 0xc500 && q.dir < 0xd300 && (p == 31 || p == 16 || p == 8); };
    for (size_t i = 0; i < v.size(); i++) { const Trozo o = v[i]; if (!es(o)) continue; int n = 0, iz = 999, de = -999, pi = 0; for (auto& q : v) if (q.hz == o.hz && q.cp == o.cp && q.banco == 2) { if (es(q)) n++; else if (q.dir >= 0xb000 && q.dir < 0xc500 && std::abs(q.pitch) >= 6) { iz = std::min(iz, q.x); de = std::max(de, q.x); pi++; } }
        if (n != 1) continue; int p = std::abs(o.pitch), fin = o.x + o.xd * (int)(p * 8 * 32768L / o.hz); bool sigue = ant.vida && o.xd == ant.xd && o.hz <= ant.hz && o.hz * 4 > ant.hz * 3; if (o.hz > ant.hz && ant.vida && o.xd == ant.xd && o.hz * 3 < ant.hz * 4) sigue = pi < 2;
        if (!sigue && (pi != 2 || (o.xd < 0 ? de - o.x : o.x - iz) < 40 * 32768L / o.hz || (o.xd < 0 ? fin > iz + 20 : fin < de - 20))) continue;
        Trozo g = o; g.xd = -o.xd; g.x += o.xd * (int)((p == 31 ? 22 : p == 16 ? 17 : 9) * 32768L / o.hz); v.insert(v.begin() + i + 1, g); ant.hz = o.hz; ant.xd = o.xd; ant.vida = 12; i++; }
}
// Start at Chicago: cars go over the bridge above, behind two buildings that reach the edge in 4:3. On a wide screen the buildings end earlier and the cars came out on the other side,
// floating in the sky: remove them while the building still covers them (it is 152 pixels wide; the widest piece of a car, about 90). In 4:3 that spot is not visible
static void puente(std::vector<Trozo>& v) {
    int iz = 0, de = 0, hz = 0, bajo = 0; bool pu = false; auto an = [](const Trozo& q) { return (int)(std::abs(q.pitch) * 8 * 32768L / q.hz); };
    for (auto& q : v) if (q.banco == 2) { if (q.dir == 0xd3a9) pu = true; if (q.dir != 0x8990 || std::abs(q.pitch) != 22) continue; hz = q.hz; bajo = q.top + q.alto * 2 / 5; if (q.xd < 0) iz = q.x - an(q) + 10; else de = q.x + an(q) - 10; }
    if (!pu || !iz || !de) return;
    v.erase(std::remove_if(v.begin(), v.end(), [&](const Trozo& q) { return q.banco == 3 && q.hz > hz && q.top + q.alto < bajo && ((q.xd < 0 ? q.x - an(q) : q.x) < iz || (q.xd < 0 ? q.x : q.x + an(q)) > de); }), v.end());
}
void lista(const uint16_t* s, std::vector<Trozo>& v, const uint16_t* obj) {
    v.clear();
    for (int i = 0; i + 8 <= 0x800; i += 8) {
        const uint16_t* d = s + i; if (d[0] & 0x8000) break; if (d[0] & 0x5000) continue;
        Trozo t; t.banco = d[0] >> 9 & 3; t.top = (d[0] & 0x1ff) - 0x100; t.dir = d[1];
        t.pitch = (int16_t)((d[2] >> 1) | ((d[4] & 0x1000) << 3)) >> 8;
        t.x = d[2] & 0x1ff; int vz = d[3] & 0x7ff, hz = d[4] & 0x7ff;
        t.yd = d[4] & 0x8000 ? 1 : -1; t.xd = d[4] & 0x2000 ? 1 : -1; t.flip = !(d[4] & 0x4000);
        t.cp = (d[3] & 0x7000) | (d[5] & 0x7f) << 4; t.alto = (d[5] >> 8) + 1;
        t.vz = (vz < 0x40 ? 0x40 : vz) * 64; t.hz = (hz < 0x40 ? 0x40 : hz) * 64;
        if (d[6] == 1 || (t.x < 0x80 && t.xd < 0 && d[6] != 2)) t.x += 0x200;
        t.x -= 0xbd; if (obj) t.obj = obj[i / 8]; v.push_back(t);
    }
    viga(v); puente(v); marca(v);
}
// Indianapolis: the traffic is painted as ICE. It is only paint (for the game they are still normal cars): addresses of each model and its colours; brake lights and wheels are still those of the game
static const struct { uint16_t de, a, col[15]; } PINTURA[] = {      // sedan, corvette, porsche, off-roader, mini and truck
    {0xa8dd, 0xc232, {0, 0x2744, 0x2a77, 0x1ecb, 0x1fed, 0x4fff, 0x7fff, 0x7fff, 0x3632, 0x4532, 0x0008, 0x0005, 0x4000, 0x0777, 0x7fff}},
    {0xc232, 0xdae0, {0, 0x2744, 0x2744, 0x2a77, 0x6edd, 0x4fff, 0x7fff, 0x7fff, 0x4976, 0x4532, 0x006d, 0x0008, 0x4000, 0x0888, 0x0444}},
    {0xdae0, 0xf031, {0, 0x7fff, 0x2a77, 0x2ecc, 0x4fff, 0x7fff, 0x7fff, 0x6edd, 0x1005, 0x4532, 0x006d, 0x0008, 0x4000, 0x0888, 0x0444}},
    {0x8edc, 0xa8dd, {0, 0x356a, 0x5357, 0x2744, 0x2a77, 0x6edd, 0x7fff, 0x075a, 0x7999, 0x0555, 0x2a21, 0x0008, 0x4000, 0x0888, 0x0444}},
    {0x77c2, 0x8edc, {0, 0x4fff, 0x7fff, 0x2744, 0x2a77, 0x6edd, 0x4fff, 0x7fff, 0x3854, 0x4532, 0x006d, 0x0008, 0x4000, 0x0888, 0x0444}},
    {0x607c, 0x77c2, {0, 0x2a21, 0x2966, 0x4fff, 0x6caa, 0x7fff, 0x4000, 0x2744, 0x6977, 0x2caa, 0x4000, 0x104f, 0x4000, 0x0888, 0x0444}}};
// Miami: the ceiling of clouds is made of strips with gaps. In 1989 there was only sky behind; now bits of Mar-a-Lago, the sun and the palm trees showed through, like a glitch: the gaps between strips take the darkest colour of the cloud
static bool nube(const Trozo& t) { return t.banco == 1 && t.dir >= 0x9c79 && t.dir < 0xae32 && std::abs(t.pitch) == 31; }
void Video::tapa(const Vista& v) {
    struct B { int a, b; uint16_t cp; }; std::vector<B> f; for (auto& t : v.spr) if (nube(t) && t.yd > 0) f.push_back({t.top, t.top + t.alto, t.cp}); if (f.size() < 4) return;
    std::sort(f.begin(), f.end(), [](const B& p, const B& q) { return p.a < q.a; }); const int alta = f.front().a, baja = f.back().a; int de = alta <= 2 ? 0 : (f.front().a + f.front().b) / 2, ha = 0; for (auto& q : f) { if (q.a < baja - 2 || q.b - q.a <= 3) ha = std::max(ha, q.b); }
    for (int y = std::max(0, de); y < std::min(H, ha); y++) for (int x = 0; x < W; x++) buf_[y * W + x] = f.front().cp | 13;
}
void Video::sprites(const Vista& v) {
    const VideoMem& m = *v.m; uint16_t *const buf = buf_, *const fila = fila_; memset(buf_, 0xff, sizeof buf_); const int X0 = -M, X1 = 320 + M; const int U = 0x200 * 64; const bool rec = M && !mesa_ && records(v); int usados = 0; const Propio* quien[128]; bool bailado = false; const bool tropa = m.baile && propios && !bailan_[0].empty();
    const bool fin = tropa && m.foto; if (fin) { escena(m); baila(m, 2); }
    auto color = [&](const Trozo& t, int j) { return m.pal[0x800 | (t.cp & 0x7f0) | j] & 0x7fff; };       // the game hands out palettes as it goes: each car is recognised by its colours, not by the number
    const bool techo = propios && fondo_ && m.etapa == 9; if (techo) tapa(v);
    // whatever overtakes the car goes in its place among the objects, which come from the farthest to the nearest: those with their foot lower than its own cover it
    double cerca = fondo_ && propios ? fondo_->delante(v, nullptr, W) : 0; const double pie = 246 - v.ys[1] + 1.9 * cerca;
    for (const Trozo& t0 : v.spr) {
        if (cerca > 0 && (t0.cp & 0x7f0) && (t0.yd > 0 ? t0.top + t0.alto : t0.top) > pie) { fondo_->delante(v, buf_, W); cerca = 0; }
        // The Roadster has no flames: its nozzles release compressed air. The pictures of the player's turbo come out white and the steady jet as wide as the four nozzles
        const bool gas = propios && !jen_.empty() && t0.banco == 1 && t0.dir >= 0x1700 && t0.dir < 0x2da0 && (t0.cp >> 4 & 0x7f) < 0x60 && color(t0, 4) == 0x308f; Trozo tg; if (gas) { tg = t0; if (t0.dir >= 0x2c80) { const int mas = (int)(t0.pitch * 8LL * U / t0.hz * 3 / 10); tg.hz = t0.hz * 10 / 16; tg.x -= t0.xd * mas; tg.top -= t0.yd * 6; } }
        // The BYE BYE sign grows from three tiny copies that still say GAME OVER in the ROM: they are drawn with the next one, which is already right. And half a row of the old picture showed under the big letters
        const bool adios = propios && fondo_ && t0.banco == 3 && t0.dir >= 0xc7e5 && t0.dir < 0xcd20; int filas = 1000; if (adios) { const bool dos = t0.dir >= 0xca7c; const int d = t0.dir - (dos ? 0xccf2 : 0xca51), veces = d < 0 ? 1 : d < (dos ? 0x24 : 0x22) ? 2 : d < (dos ? 0x2c : 0x29) ? 4 : 8; tg = t0; if (veces > 1) { tg.dir = dos ? 0xcc74 : 0xc9d6; tg.pitch = t0.pitch < 0 ? -7 : 7; tg.hz *= veces; tg.vz *= veces; } filas = tg.dir == 0xc7e5 || tg.dir == 0xca7c ? 35 : 18; }
        const Trozo& t = gas || adios ? tg : t0; if (mesa_ && t.banco == 1 && (t.dir == 0xb54c || t.dir == 0xb58f)) continue;      // the headlight and the wheel of the car of the game
        if (fin && (m.pierde || t.banco != 3 || t.dir < 0xcd20 || t.dir >= 0xd220)) continue;       // only the title is left of the game's picture
        const int mus = M || tropa ? musico(t) : 0; if (mus && tropa) { if (!bailado) baila(m, mus); bailado = true; continue; }       // at the last finish line and in the ending, the dancers are others
        const Propio::Talla* T = nullptr; int hueco = 0;                     // does it have a drawing of ours? The shadows of the object use other pictures and still come from the ROM
        int foto = 0; if (const Propio* P = propio(t, m.etapa)) { for (auto& q : P->t) if (q.p && t.banco == q.banco && t.dir >= q.dir && t.dir < q.dir + q.p * q.h) T = &q;
            if (T) { while (hueco < usados && quien[hueco] != P) hueco++; if (hueco == 128) T = nullptr; else if (hueco == usados) { quien[usados++] = P; memcpy(colp_ + hueco * 16, P->col, sizeof P->col); for (int j = 1; j < 16; j++) if (P->col[j] & 0x8000) colp_[hueco * 16 + j] = m.pal[0x800 | (t.cp & 0x7f0) | (P->col[j] & 15)]; } }
            if (T && P->n > 1) { if (m.reloj - P->visto > 60 || m.reloj < P->visto) P->desde = m.reloj; P->visto = m.reloj; foto = ((m.reloj - P->desde) / 3 + (P->vario ? (t.obj >> 11 & 7) * P->n / 8 : 0)) % P->n * T->p * T->h * 8; } }
        const bool poli = propios && !poli_[0].empty() && ((t.banco == 0 && color(t, 5) == 0x2cbb) || (t.banco == 1 && t.dir >= 0x1441 && t.dir < 0x14af) || (t.banco == 0 && t.dir >= 0xf026 && color(t, 4) == 0x4c62));        // police car, its roof lights and the number plate of the rival
        const bool solo = propios && !jen3_.empty() && t.banco == 3 && color(t, 4) == 0x51bd && t.dir >= 0xd644 && t.dir < 0xd830;       // at the start line, when the girl changes cars (he cries, or hearts come out)
        const bool jen = solo || (propios && !jen_.empty() && t.banco == 1 && color(t, 4) == 0x51bd && t.dir >= 0x74de && t.dir < 0x8380); if (jen) memcpy(colp_ + 116 * 16, colj_, sizeof colj_);       // the rival is Jensen Huang
        if (gas) for (int j = 1; j < 15; j++) { const uint16_t q = m.pal[0x800 | (t.cp & 0x7f0) | j]; const int R = (q & 15) << 1 | (q >> 12 & 1), G = (q >> 4 & 15) << 1 | (q >> 13 & 1), B = (q >> 8 & 15) << 1 | (q >> 14 & 1), Y = std::min(31, (R * 3 + G * 6 + B) / 10 + R / 5), r = 17 + Y * 14 / 31, g = 19 + Y * 12 / 31, b = 24 + Y * 7 / 31; colp_[117 * 16 + j] = r >> 1 | (r & 1) << 12 | (g >> 1) << 4 | (g & 1) << 13 | (b >> 1) << 8 | (b & 1) << 14; }
        int hielo = -1; if (propios && m.etapa == 4 && !ice_[0].empty() && t.banco == 0 && color(t, 1) != 0x1765 && color(t, 5) != 0x2cbb) for (int k = 0; k < 6; k++) if (t.dir >= PINTURA[k].de && t.dir < PINTURA[k].a) hielo = k;      // neither the player nor the real police
        if (hielo >= 0) for (int j = 1; j < 15; j++) colp_[(110 + hielo) * 16 + j] = j == 11 || j == 13 || (j == 14 && hielo) ? m.pal[0x800 | (t.cp & 0x7f0) | j] : PINTURA[hielo].col[j];
        const uint32_t* base = hielo >= 0 ? ice_[(t.xd > 0) == t.flip].data() : solo ? jen3_.data() : jen ? jen_.data() : &(poli ? poli_[(t.xd > 0) == t.flip] : spr_)[t.banco * 0x10000]; int ya = 0; uint16_t addr = t.dir; const uint16_t tono = T || jen || gas || hielo >= 0 ? 0x8000 | (t.cp & 0x3000) | (T ? hueco : hielo >= 0 ? 110 + hielo : jen ? 116 : 117) << 4 : t.cp;
        for (int y = t.top, n = 0; n < t.alto; n++, y += t.yd) {
            if (adios && (uint16_t)(addr - t.dir) >= filas * std::abs(t.pitch)) break;
            if (y >= 0 && y < H) {
                uint16_t a = t.flip ? addr + 1 : addr - 1; int xa = 0; uint16_t* o = buf + y * W + M; const bool es = M && t.espejo; if (es) memset(fila, 0xff, sizeof fila_); bool fin = false; int x = rec && t.banco == 1 && (t.dir == 0xb255 || t.dir == 0xb54c || t.dir == 0xb58f) ? t.x - M : mus == 1 ? t.x - M : mus == 2 ? t.x + M : t.x;
                int col = 0; const uint8_t* mia = nullptr; if (T) { int k = addr - T->dir; if (k < 0 || k >= T->p * T->h) { ya += t.vz; addr += t.pitch * (ya / U); ya %= U; continue; } mia = &T->px[foto + k / T->p * T->p * 8]; col = k % T->p; }
                for (; t.xd > 0 ? x < X1 : x >= X0; ) {
                    if (T && (col < 0 || col >= T->p)) { fin = true; break; }
                    uint32_t px = base[t.flip ? --a : ++a];
                    for (int k = 0; k < 8; k++) {
                        int c = t.flip ? (px >> (4 * k)) & 15 : (px >> (28 - 4 * k)) & 15; if (T) c = mia[col * 8 + (t.flip ? 7 - k : k)];
                        while (xa < U) { if (c && (c != 15 || T)) { const uint16_t q = c == 16 ? 0x400a | (t.cp & 0x3000) : tono | c; if (x >= X0 && x < X1) o[x] = q; if (es && x >= -256 && x < 768) fila[x + 256] = q; } x += t.xd; xa += t.hz; }
                        xa -= U;
                    }
                    if (T) { col += t.flip ? -1 : 1; continue; }
                    if (t.flip ? (px & 0x0f000000) == 0x0f000000 : (px & 0xf0) == 0xf0) { fin = true; break; }   // the last but one pixel marks the end
                }
                if (es && fin && (t.xd > 0 ? x >= (techo && nube(t) ? 290 : 316) : x <= (techo && nube(t) ? 30 : 3))) for (int k = 1; x >= X0 && x < X1; x += t.xd, k++) { int d = x - t.xd * (2 * k - 1); if (d < -256 || d >= 768) break; if (fila[d + 256] != 0xffff) o[x] = fila[d + 256]; }
            }
            ya += t.vz; addr += t.pitch * (ya / U); ya %= U;
        }
    }
    if (cerca > 0) fondo_->delante(v, buf_, W);
    for (int i = 0; i < W * H; i++) { uint16_t p = buf[i];
        if (p == 0xffff || (1 << (p >> 12 & 3)) <= pri_[i]) continue;
        if (p & 0x8000) idx[i] = 0x4000 | (p & 0xfff);
        else if ((p & 0x400f) == 0x400a) idx[i] = (idx[i] & 0x4fff) | (!(idx[i] & 0x4000) && (m.pal[idx[i] & 0xfff] & 0x8000) ? 0x2000 : 0x1000);
        else idx[i] = 0x800 | (p & 0x7ff);
    }
}

// Levels of the resistor network: normal, shadow and highlight
static uint8_t lev[3][32];
static void levels() {
    static const double R[5] = {3900, 2000, 1000, 500, 250};
    double full = 0; for (double r : R) full += 1 / r;
    for (int v = 0; v < 32; v++) { double on = 0; for (int b = 0; b < 5; b++) if (v >> b & 1) on += 1 / R[b];
        double k = 1 / 470.0;
        lev[0][v] = (uint8_t)std::lround(255 * on / full); lev[1][v] = (uint8_t)std::lround(255 * on / (full + k));
        lev[2][v] = (uint8_t)std::lround(255 * (on + k) / (full + k)); }
}
bool Video::enEtapa(const VideoMem& m, int e) const { const int sx = (160 + 0xc0 - m.text[0x74d]) & 0x3ff, p = (m.text[0x741] >> (sx >> 9 & 1) * 4 & 15) - (e & 1 ? 8 : 11); return fondo_ && m.etapa == e && p >= 0 && p < 3 && fondo_->puesta(m); }
void Video::render(const VideoMem& m, uint32_t* out) {
    static Vista v; v.m = &m; v.ahora = m.reloj; lista(m.spr, v.spr, m.obj); lineas(m.road, v.road);
    for (int k = 0; k < 2; k++) { v.xs[k] = m.text[0x74c + k]; v.ys[k] = m.text[0x748 + k]; }
    render(v, out);
}
void Video::render(const Vista& v, uint32_t* out) {
    const VideoMem& m = *v.m;
    if (!lev[0][31]) levels();
    memset(idx, 0, sizeof idx); memset(pri_, 0, sizeof pri_);
    roadLayer(v, false); if (fondo_ && propios) { if (fondo_.use_count() > 1) fondo_ = std::make_shared<Fondo>(*fondo_); fondo_->prepara(v, tiles_.data(), M, colp_ + 0x800); }       // each machine has its own
    mesa_ = propios && pieza_[RECORDS].n && records(v);                     // in the high score table, the Roadster; Trump and the girl are still those of the game
    if (mesa_) { const Lamina& L = pieza_[RECORDS]; std::copy(L.col.begin(), L.col.end(), colp_ + 0x500); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (const int c = L.px[y * 572 + x + 126 - M]) idx[y * W + x] = 0x4500 | c; }
    plane(v, 1, 0, 1); plane(v, 1, 1, 2); plane(v, 0, 0, 2); plane(v, 0, 1, 4);
    if (m.foto && m.baile && propios && !bailan_[0].empty()) if (const Lamina& L = pieza_[m.pierde ? FPIERDE : FGANA]; L.n) { std::copy(L.col.begin(), L.col.end(), colp_ + 0x500); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { idx[y * W + x] = 0x4500 | L.px[y * 572 + x + 126 - M]; pri_[y * W + x] = 2; } }      // the big picture
    roadLayer(v, true);
    if (letras) { text(m, 0, 4); text(m, 1, 8); }
    sprites(v);
    for (int i = 0; i < W * H; i++) { uint16_t v = idx[i] & 0x4000 ? colp_[idx[i] & 0xfff] : m.pal[idx[i] & 0xfff]; const uint8_t* l = lev[idx[i] >> 12 & 3];
        int r = (v >> 12 & 1) | (v << 1 & 0x1e), g = (v >> 13 & 1) | (v >> 3 & 0x1e), b = (v >> 14 & 1) | (v >> 7 & 0x1e);
        out[i] = 0xff000000u | l[r] << 16 | l[g] << 8 | l[b]; }
}
