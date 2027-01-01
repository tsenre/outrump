// SPDX-License-Identifier: GPL-3.0-or-later
#include "fondo.h"
#include "datos.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
static const size_t FIRMA = 4 + 3 * 1024;      // backgrounds/firma.bin, for each stage: how bright its palette is, and one byte for each tile of the lower half of its far background
static uint32_t azar(uint32_t a, uint32_t b = 0) { a = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu; a ^= a >> 15; a *= 0xc2b2ae35u; a ^= a >> 13; a *= 0x27d4eb2fu; return a ^ a >> 16; }
static double suerte(uint32_t a, uint32_t b = 0) { return (azar(a, b) >> 8) / 16777216.; }
static const double SALE51 = 165 / 60. + .25;      // seconds from entering the Grand Canyon until the saucer shows up (the sound starts on frame 165)
static const double SUELO6 = 246;            // the line of the horizon of St. Louis in its background
static const int TRAMA[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
static double entre(double a, double b, double t) { t = std::max(0., std::min(1., (t - a) / (b - a))); return t * t * (3 - 2 * t); }
static int resto(double x, int n) { int r = (int)std::floor(x) % n; return r < 0 ? r + n : r; }

bool Fondo::carga(const Datos& d, std::string& aviso) {
    static const char* N[] = {"dallas", "dallas_b", "dallas_r", "propulsor", "bezos", "bezos_q", "bezos_r", "sombrero", "ovni", "haz", "alien", "ventilador", "avion", "helic", "avioneta", "pajaro", "clawd", "hola", "pancarta1", "pancarta9", "dirigible", "globo0", "globo1", "globo2", "vaca", "f47", "f47t", "platillo", "marine", "acero", "rotulo3", "bomba", "torre13", "cartel13", "starship", "superheavy"};
    dib_.clear(); firma_.clear(); sirve_ = false; const Datos::Bytes* b = d.busca("backgrounds/firma.bin"); if (!b) return false;
    if (b->size() != 16 * FIRMA) { aviso += "backgrounds/firma.bin: wrong size\n"; return false; }
    for (const char* q : N) { auto i = std::make_shared<Imagen>(); std::string e; if (!d.png(std::string("backgrounds/") + q + ".png", *i, e)) { aviso += std::string("backgrounds/") + q + ".png: " + e + "\n"; return false; } dib_[q] = i; }
    firma_ = *b;
    for (int k = 0; k < 2; k++) { capa_[k].assign(ANCHO * 256, 0); sucio_[k].clear(); } cual_.assign(0x8000, -1); gastados_.clear(); return true;
}
const Imagen& Fondo::dib(const char* n) const { static const Imagen vacia{}; auto i = dib_.find(n); return i == dib_.end() ? vacia : *i->second; }
// ---- pixels
void Fondo::marca(int k, int x, int y, uint16_t v) { if (y < 0 || y > 255) return; x = resto(x, largo(k)); uint16_t& p = capa_[k][y * ANCHO + x]; if (!p) sucio_[k].push_back(y * ANCHO + x); p = v; }
int Fondo::tinta(uint32_t c, double luz) {      // the number of that colour among those of this picture, or -1 if there is no room left
    luz *= tono_; auto f = [&](int s) { return std::min(31, (int)((c >> s & 255) * luz * 31 / 255 + .5)); }; const int R = f(16), G = f(8), B = f(0), q = R << 10 | G << 5 | B;
    if (cual_[q] < 0) { if (gastados_.size() >= COLORES) return -1; cual_[q] = gastados_.size(); gastados_.push_back(q); col_[cual_[q]] = R >> 1 | (R & 1) << 12 | (G >> 1) << 4 | (G & 1) << 13 | (B >> 1) << 8 | (B & 1) << 14; }
    return cual_[q];
}
void Fondo::pon(int k, int x, int y, uint32_t c, Modo m, double luz) {
    if (y < 0 || y > 255) return;
    x = resto(x, largo(k)); const uint16_t hay = capa_[k][y * ANCHO + x]; if (m == DETRAS && hay) { if (hay == BORRA) m = ENCIMA; else if (hay & 0x8000) return; }
    const int q = tinta(c, luz); if (q < 0) return;
    marca(k, x, y, (q + 1) | (m == ENCIMA ? 0x8000 : 0));
}
int Fondo::indice(int k, int x, int y) const { x = resto(x, largo(k)); uint16_t w = v_->m->tile[(base_[k] + trozo(k, x / 512)) * 0x800 + (y >> 3 & 31) * 64 + (x >> 3 & 63)]; int c = tiles_[(w & 0x1fff) * 64 + (y & 7) * 8 + (x & 7)]; return c ? (w >> 6 & 0x7f) * 8 + c : 0; }
uint32_t Fondo::rgb(int i) const { uint16_t v = v_->m->pal[i]; auto f = [](int q) { return q * 255 / 31; }; return f((v >> 12 & 1) | (v << 1 & 0x1e)) << 16 | f((v >> 13 & 1) | (v >> 3 & 0x1e)) << 8 | f((v >> 14 & 1) | (v >> 7 & 0x1e)); }
void Fondo::estampa(int k, const char* n, double x, double y, Modo m, int foto, int fotos, bool gira, double luz) {
    const Imagen& g = dib(n); const int h = g.h / fotos, X = (int)std::lround(x), Y = (int)std::lround(y); const uint32_t* p = &g.px[foto % fotos * h * g.w];
    for (int j = 0; j < h; j++) for (int i = 0; i < g.w; i++) { uint32_t c = p[j * g.w + (gira ? g.w - 1 - i : i)]; if (c >> 24 > 127) pon(k, X + i, Y + j, c, m, luz); }
}
void Fondo::quita(int k, const char* n, int x, int y) { const Imagen& g = dib(n); for (int j = 0; j < g.h; j++) for (int i = 0; i < g.w; i++) if (g.px[j * g.w + i] >> 24 > 127) marca(k, x + i, y + j, BORRA); }
void Fondo::bola(int k, double x, double y, double r, uint32_t claro, uint32_t oscuro, double d, Modo m) {
    if (d <= 0 || r <= 0) return;
    for (int j = (int)std::floor(y - r); j <= y + r; j++) for (int i = (int)std::floor(x - r); i <= x + r; i++) { double u = (i - x) / r, w = (j - y) / r, q = u * u + w * w; if (q > 1) continue;
        if (TRAMA[j & 3][i & 3] >= (d * 1.6 - q * .7) * 16) continue; pon(k, i, j, w + u * .5 + (TRAMA[j & 3][i & 3] - 8) / 24. < -.05 ? claro : oscuro, m); }
}
void Fondo::llama(int k, double x, double y, double largo, double ancho, int color) {      // a jet going down from (x, y): 0 orange, 1 blue, 2 pink
    const long f = (long)(T * 40); largo *= .82 + .18 * suerte(f, 3);
    for (int j = 0; j < largo; j++) { double q = j / largo, w = ancho * (q < .15 ? .7 + 2 * q : 1.18 * (1 - q)) + (suerte(f, j) - .5); for (int i = (int)std::ceil(x - w); i <= x + w; i++) { double s = std::fabs(i - x) / std::max(w, .5) * .6 + q; if (q > .6 && TRAMA[(j + f) & 3][i & 3] < (q - .6) * 30) continue;
        pon(k, i, (int)y + j, color == 2 ? (s < .35 ? 0xffffff : s < .7 ? 0xffd8e8 : s < 1. ? 0xf090b8 : 0xb868a8) : color ? (s < .45 ? 0xffffff : s < .8 ? 0xb8e0ff : 0x6090f0) : s < .4 ? 0xffffff : s < .7 ? 0xffe878 : s < 1.05 ? 0xffa020 : 0xe04810, ENCIMA); } }
}
void Fondo::rotulo(int k, int x0, int y0, int x1, int y1, uint32_t claro, bool enciende) {     // the bright letters of a neon sign: fully lit or off
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { int i = indice(k, x, y); if (!i) continue; uint32_t c = rgb(i); int d = 0; for (int s = 0; s < 24; s += 8) d += std::abs((int)(c >> s & 255) - (int)(claro >> s & 255)); if (d < 110) pon(k, x, y, c, ENCIMA, enciende ? 1.25 : .3); }
}
// ---- where and when
double Fondo::pantalla(int k, double x) const { double d = std::fmod(x - x0_[k], largo(k)); if (d > largo(k) / 2) d -= largo(k); if (d < -largo(k) / 2) d += largo(k); return 160 + d; }
bool Fondo::cruza(int id, double periodo, double retraso, double v, int ancho, double& x, double& u) {      // something that crosses the screen every so often: it enters by the edge in view at that moment
    long n = (long)std::floor((H - retraso) / periodo); if (H < retraso) return false;
    Salida& s = cruce_[id]; u = H - retraso - n * periodo; if (s.n != n) { s.n = n; s.x = x0_[1] + (v > 0 ? -(160 + M_ + ancho) + v * u : 160 + M_ + v * u); }
    x = s.x + v * u; double p = pantalla(1, x); return u < std::min(periodo, 1100 / std::fabs(v)) && p > -M_ - ancho - 60 && p < 320 + M_ + 60;
}
bool Fondo::suceso(double x, double espera, double dura) {    // waits until the place is in view and starts; if it is out of view for a good while afterwards, it starts again. desde_: when it started
    const bool ve = alaVista(1, x); if (desde_ < 0) { if (!ve) visto_ = T; if (T < visto_) visto_ = T; if (T - visto_ > espera) { desde_ = T; fuera_ = T; } return desde_ >= 0; }
    if (ve || T < desde_ || T < fuera_) fuera_ = T;
    if (T - fuera_ > 6 && T - desde_ > dura) { desde_ = -1; visto_ = T; return false; } return true;
}
// ---- things in the sky
void Fondo::estrellas(int n, int y0, int y1) {
    static const uint32_t C[] = {0xffffff, 0xc8d8ff, 0x90a8f0, 0xffe8c0, 0x7088c0};
    for (int i = 0; i < n; i++) { int x = azar(i, 1) % 1536, y = y0 + (int)((y1 - y0) * suerte(i, 2)); double w = .5 + .5 * std::sin(T * (1.5 + 4 * suerte(i, 3)) + 6.28 * suerte(i, 4)); uint32_t c = C[azar(i, 5) % 5]; double l = i % 3 ? .75 + .25 * w : .25 + .75 * w; pon(1, x, y, c, DETRAS, l);
        if (i % 17 == 0 && w > .8) for (int q = -1; q < 2; q += 2) { pon(1, x + q, y, c, DETRAS, .45); pon(1, x, y + q, c, DETRAS, .45); } }
}
void Fondo::fugaz(int id, double periodo, double retraso) {
    long n = (long)std::floor((H - retraso) / periodo); if (H < retraso) return; double u = H - retraso - n * periodo - periodo * .6 * suerte(n, id + 40); if (u < 0 || u > .75) return; Salida& s = cruce_[id]; const double v = suerte(n, id + 41) < .5 ? -1 : 1; if (s.n != n) { s.n = n; s.x = x0_[1] - v * 40 + (suerte(n, id + 42) - .5) * (200 + 2 * M_); }
    const double y = v_->ys[1] + 12 + 40 * suerte(n, id + 43); for (int i = 0; i < 26; i++) { double w = u - i * .009; if (w < 0) break; double l = (1 - i / 26.) * (1 - entre(.45, .75, u)); if (l > .12) pon(1, (int)(s.x + v * w * 190), (int)(y + w * 62), i < 3 ? 0xffffff : 0xb0d0ff, DETRAS, l); }
}
// The Starlink trains. They fly at a fixed height of the sky, like the stars and the moon. From far away each satellite is a fat dot that flares when the sun hits it (sol: 0 to 1)
void Fondo::satelite(double q, double y, double sol) {
    const int X = (int)std::floor(q), Y = (int)std::lround(y); const double f = q - X; for (int r = 0; r < 2; r++) { pon(1, X, Y + r, 0xffffff, ENCIMA, 1 - f * .75); pon(1, X + 1, Y + r, 0xffffff, ENCIMA); pon(1, X + 2, Y + r, 0xffffff, ENCIMA, .25 + f * .75); }
    if (sol > .35) for (int r = 0; r < 2; r++) { const double b = sol * .85; pon(1, X + 1, r ? Y + 2 : Y - 1, 0xd0e0ff, ENCIMA, b); pon(1, r ? X + 3 : X - 1, Y, 0xd0e0ff, ENCIMA, b); if (sol > .8) { pon(1, X + 1, r ? Y + 3 : Y - 2, 0x98b8ff, ENCIMA, b); pon(1, r ? X + 4 : X - 2, Y, 0x98b8ff, ENCIMA, b); } }
}
// In the bends the sky moves sideways: until the good part begins, the place (s.x) slowly comes closer to what is in view. x: pixels per second, at most
double Fondo::anda(Salida& s, double x, int k) { const double dt = std::max(0., std::min(.1, H - s.h)), p = pantalla(k, s.x) - 160, e = p > 50 ? p - 50 : p < -50 ? p + 50 : 0; s.h = H; return s.x -= std::max(-x * dt, std::min(x * dt, e)); }
// Two trains that meet head-on, in two rows almost touching: one satellite of each crashes and the others go on, with a gap in the row
void Fondo::choque(int id, double periodo, double retraso) {
    const long n = (long)std::floor((H - retraso) / periodo); if (H < retraso) return; const double u = H - retraso - n * periodo, V = 62, antes = (176 + M_) / V, t = u - antes; Salida& s = cruce_[id]; if (s.n != n) { s.n = n; s.x = x0_[1] + (suerte(n, id + 70) - .5) * 70; s.h = H; } if (t < 0) anda(s, 70);
    const double xc = s.x, yc = 152; const int N = 34, roto[2] = {9, 7};
    for (int l = 0; l < 2; l++) for (int i = 0; i < N; i++) { if (i == roto[l] && t >= 0) continue; const double w = l ? -1 : 1, dx = w * (V * t - (i - roto[l]) * 7.5), p = pantalla(1, xc) + dx; if (p < -M_ - 6 || p > 324 + M_ || std::fabs(dx) > 420) continue; const double d = (dx - 95 * w) / 24; satelite(xc + dx, yc - w * 3, std::exp(-d * d)); }
    if (t < 0 || t > 3) return; auto pinta = [&](double x, double y, uint32_t c, double b) { if (b > .06) pon(1, (int)std::lround(x), (int)std::lround(y), c, ENCIMA, std::min(1., b)); };
    for (int i = 0; i < 46; i++) { const double vida = .7 + 2.1 * suerte(i, 81), k = t / vida; if (k > 1) continue; const double an = 6.283 * suerte(i, 82), r = (8 + 34 * suerte(i, 83)) * (1 - std::exp(-t * 1.7)), x = xc + 1 + r * std::cos(an), y = yc + 1 + r * .8 * std::sin(an) + 3.2 * t * t; const uint32_t c = k < .2 ? 0xffffff : k < .42 ? 0xffe890 : k < .7 ? 0xff9838 : 0xc04020; const double b = (1 - k * .7) * (i % 3 ? 1 : .55 + .45 * std::sin(T * 24 + i)); pinta(x, y, c, b); if (i % 4 == 0 && k < .6) pinta(x + 1, y, c, b); }        // the debris
    if (t < 1.1) { const double r = 3 + 30 * std::pow(t, .6), b = .8 * (1 - t / 1.1); for (int i = 0; i < 72; i++) pinta(xc + 1 + r * std::cos(i * .0873), yc + 1 + r * .5 * std::sin(i * .0873), 0x90c0ff, b); }       // the shock wave
    if (t < .5) { const double k = t / .5, r = 7 * std::sqrt(std::min(1., t / .07)) * (1 - k * k); for (int y = -8; y < 9; y++) for (int x = -8; x < 9; x++) { const double d = std::hypot(x, y); if (d <= r) pinta(xc + 1 + x, yc + 1 + y, d < r * .55 ? 0xffffff : d < r * .8 ? 0xffec98 : 0xffa840, 1); } if (t < .16) for (int q = -15; q < 16; q++) { const double b = 1 - std::abs(q) / 18.; pinta(xc + 1 + q, yc + 1, 0xffffff, b); if (std::abs(q) < 11) pinta(xc + 1, yc + 1 + q, 0xffffff, b); } }       // the flash
}
void Fondo::reactor(int id, double periodo, double retraso, double v, int y, bool noche) {
    double x, u; if (!cruza(id, periodo, retraso, v, 32, x, u)) return; const double yy = y - u * std::fabs(v) * .05; const int X = (int)std::lround(x), Y = (int)std::lround(yy); estampa(1, "avion", x, yy, DETRAS, 0, 1, v < 0, noche ? .22 : 1); if (!noche) return;
    const int a = v > 0 ? X + 29 : X + 2, c = X + 15; for (int i = 0; i < 5; i++) if (i % 2 == 0) pon(1, X + (v > 0 ? 6 + i * 4 : 25 - i * 4), Y + 4, 0xffe8a0, DETRAS, .8);
    pon(1, a, Y + 5, 0xffffe0, DETRAS); pon(1, a + (v > 0 ? 1 : -1), Y + 5, 0xffffff, DETRAS); if (std::fmod(T, 1.1) < .12) for (int q = -1; q < 2; q++) { pon(1, c + q, Y + 7, 0xffffff, DETRAS); pon(1, c, Y + 7 + q, 0xffffff, DETRAS); } if (std::fmod(T + .5, 1.1) < .3) { pon(1, c, Y + 2, 0xff2020, DETRAS); pon(1, c + 1, Y + 2, 0xff2020, DETRAS); }
}
void Fondo::estela(int id, double periodo, double retraso, double v, int y) {      // a very high jet with its contrail
    double x, u; if (!cruza(id, periodo, retraso, v, 6, x, u)) return; const int s = v > 0 ? 1 : -1, X = (int)std::lround(x); const double L = std::min(u * std::fabs(v), 230.);
    for (int i = 5; i < L; i++) { double q = i / 230.; int Y = y + (int)((i - u * std::fabs(v)) * .12); if (TRAMA[(X - s * i) & 3][Y & 3] < 15 * (1.15 - q)) { pon(1, X - s * i, Y, 0xffffff, DETRAS, 1); if (i > 60 && TRAMA[Y & 3][(X - s * i) & 3] < 14 * (1 - q)) pon(1, X - s * i, Y + 1, 0xe8f0ff, DETRAS); } }
    const int Y = y - (int)(u * std::fabs(v) * .12); for (int i = 0; i < 6; i++) pon(1, X - s * i, Y, i < 5 ? 0xf8f8f8 : 0xc03030, DETRAS); pon(1, X - s * 3, Y + 1, 0x8890a0, DETRAS); pon(1, X - s * 4, Y + 1, 0x8890a0, DETRAS); pon(1, X - s * 5, Y - 1, 0xc03030, DETRAS);
}
void Fondo::bandada(int id, double periodo, double retraso, double v, int y, uint32_t c) {
    double x, u; if (!cruza(id, periodo, retraso, v, 70, x, u)) return; const Imagen& g = dib("pajaro");
    for (int i = 0; i < 9; i++) { int f = (i + 1) / 2, l = i & 1 ? 1 : -1; double px = x + (v > 0 ? 60 - f * 11 : f * 11) + 2 * std::sin(T * .8 + i), py = y + l * f * 4 + 2 * std::sin(T * 1.1 + i * 2) - (l > 0 ? f : 0); int q = (int)(T * 7 + i * 1.7) & 3; for (int b = 0; b < 4; b++) for (int a = 0; a < g.w; a++) if (g.px[(q * 4 + b) * g.w + a] >> 24) pon(1, (int)std::lround(px) + a, (int)std::lround(py) + b, c, DETRAS); }
}
void Fondo::flota(int id, double periodo, double retraso, double v, int y, const char* n, double sube) { double x, u; if (cruza(id, periodo, retraso, v, dib(n).w, x, u)) estampa(1, n, x, y - u * sube + 2 * std::sin(T * .7 + id), DETRAS); }
void Fondo::remolque(int id, double periodo, double retraso, double v, int y, const char* texto) {
    const Imagen& g = dib(texto); double x, u; if (!cruza(id, periodo, retraso, v, g.w + 34, x, u)) return; double b = 1.5 * std::sin(T * 1.3); estampa(1, "avioneta", x + g.w + 16, y - 1 + b, ENCIMA, (int)(T * 16) & 1, 2);
    for (int i = 0; i < 16; i++) pon(1, (int)std::lround(x) + g.w + i, (int)std::lround(y + 4 + b * i / 16), 0x505868, ENCIMA);
    for (int i = 0; i < g.w; i++) { int o = (int)std::lround(y + 1.6 * std::sin(T * 5 - (g.w - i) * .09) * std::min(1., (g.w - i) / 30.)); for (int j = 0; j < g.h; j++) pon(1, (int)std::lround(x) + i, o + j, g.px[j * g.w + i], ENCIMA); }
}
void Fondo::helicoptero(int id, double periodo, double retraso, double v, int y, bool noche) {
    double x, u; if (!cruza(id, periodo, retraso, v, 28, x, u)) return; y += (int)std::lround(2 * std::sin(T * .9)); estampa(1, "helic", x, y, ENCIMA, (int)(T * 18) & 1, 2, v < 0, noche ? .3 : 1); const int X = (int)std::lround(x), s = v > 0 ? 1 : -1, c = v > 0 ? X + 20 : X + 7;
    if (noche) { foco(c, y + 8, .5 * std::sin(T * .8) + .2 * s, .10); pon(1, c, y + 8, 0xffffff, ENCIMA); } if (std::fmod(T, .9) < .2) { pon(1, X + (v > 0 ? 2 : 25), y + 3, 0xff3030, ENCIMA); pon(1, X + (v > 0 ? 3 : 24), y + 3, 0xff3030, ENCIMA); }
}
// ---- lights
void Fondo::apunta() {     // the stars and windows that are already in the picture of the ROM, once per stage
    pun_.clear(); if (etapa_ != 5 && etapa_ != 16 && etapa_ != 9) return;
    for (int k = 0; k < 2; k++) for (int y = 90; y < 256; y++) for (int x = 0; x < largo(k); x++) { int i = indice(k, x, y); if (!i) continue; uint32_t c = rgb(i); int R = c >> 16 & 255, G = c >> 8 & 255, B = c & 255;
        if (k == 1 && etapa_ != 9 && !indice(k, x - 1, y) && !indice(k, x, y - 1) && !indice(k, x + 1, y) && !indice(k, x, y + 1)) { pun_.push_back({k, x, y, c, azar(x, y)}); continue; }
        if (etapa_ == 16 && !(k == 1 && x > 272 && x < 464)) continue;      // in Los Angeles the buildings are in one flat colour: only the windows on the hill
        if (etapa_ == 9 && (k == 0 || x < 352 || x > 512 || y < 216)) continue;      // only Mar-a-Lago: there are clouds on the right
        if (y > 184 && std::max(R, G) > 140 && B < 190 && !(k == 1 && etapa_ == 5 && x > 370 && x < 406 && y > 226 && y < 236)) pun_.push_back({k, x, y, 0, azar((x >> 2) + 2048 * k, y / 3) | 1}); }
}
void Fondo::ventanas() {
    for (auto& p : pun_) { if (p.c) { double w = std::sin(T * (2 + 5 * (p.s & 255) / 255.) + (p.s >> 8 & 255)); if (w < -.55) marca(p.k, p.x, p.y, BORRA); else if (w > .75) pon(p.k, p.x, p.y, p.c, ENCIMA, 1.5); continue; }
        if (p.s % 5 > 1) continue; double per = 5 + (p.s >> 8 & 15), q = std::fmod(T + (p.s >> 12 & 255), per) / per; if (q < .45) pon(p.k, p.x, p.y, rgb(indice(p.k, p.x, p.y)), ENCIMA, .16); }
}
void Fondo::baliza(int k, int x, int y, double fase) { double w = std::sin(T * 3.4 + fase); if (w < 0) return; pon(k, x, y, 0xff2818, ENCIMA); pon(k, x, y - 1, 0xff2818, ENCIMA); if (w > .4) for (int q = -1; q < 2; q += 2) { pon(k, x + q, y, 0xc01010, ENCIMA); pon(k, x + q, y - 1, 0xc01010, ENCIMA); } if (w > .8) { pon(k, x, y - 2, 0x900808, DETRAS); pon(k, x - 2, y, 0x700808, DETRAS); pon(k, x + 2, y, 0x700808, DETRAS); } }
void Fondo::foco(int x, int y, double an, double abre) {       // beam of light; an: 0 = down, pi = up
    const bool sube = std::cos(an) < 0; for (int j = 0; j < 150; j++) { int Y = sube ? y - j : y + j; if (Y < 0 || Y > 250) break; double c = x + std::tan(an) * (sube ? -j : j), w = .8 + j * abre; for (int i = (int)std::ceil(c - w); i <= c + w; i++) if (!capa_[1][Y * ANCHO + resto(i, 1536)] && !(j > 90 && TRAMA[Y & 3][i & 3] < (j - 90) / 4)) marca(1, i, Y, LUZ); }
}
// ---- scenes
void Fondo::dallas() {      // lift-off and, some time later, the tower catches the booster with its arms and leaves it hanging, without touching the base
    const int X = 428, Y = 165, C = 443, S = 241; const double L = 28; const bool ya = suceso(C, 3, 45); const double t = ya ? T - desde_ : -1, r = ya ? L - t : 99;
    const uint32_t A = 0xf8e4c0, B = 0xb88c60, N = dib("dallas").px[60 * 30 + 15] & 0xffffff, G = 0x786848;
    const double cierra = entre(3, 1.9, r), tuerce = 8 * entre(.3, 2.3, r), lado = std::max(0., r - 1.9), bota = r < 0 ? 1.6 * std::exp(r * 2.2) * std::sin(-r * 9) : 0;       // they give way a little when they catch it
    const double xb = X + 15 * entre(1.9, 4.2, r) + .4 * lado * lado, yb = 165 + bota - (r > 0 ? 2.7 * r * r + 1.2 * r : 0);
    auto delante = [&](int x, int y) { const double q = xb + tuerce * (43 - y + yb) / 44; return r < 6 && x >= q + 12 && x < q + 19 && y >= yb && y < yb + 44; };       // whatever goes in front of the booster is drawn lighter
    auto garra = [&](bool cerca) {      // the two catching arms, which look like one from the side: the one behind and the one in front of the booster. A lattice that narrows towards the tip, with the strut below
        const int n = (int)std::lround(7 + 9 * entre(12, 16, t) + 12 * cierra), o = 172 + (int)std::lround(bota);
        for (int i = 0; i < n; i++) { const int h = i < 9 ? 6 : 5, z = i % (2 * h - 2), w = z < h ? z : 2 * h - 2 - z; for (int j = 0; j < h; j++) if (!j || j == h - 1 || j == w || i == n - 1) pon(1, X + i, o + j, cerca && delante(X + i, o + j) ? G : N, ENCIMA); }
        for (int j = 0; j < 9; j++) for (int g = 0; g < 2; g++) if (j * 3 / 4 + g < n) pon(1, X + j * 3 / 4 + g, o + 14 - j, N, ENCIMA); };
    auto repostaje = [&] {      // the lower arm: at lift-off it moves away and shows up, folded, on the other side of the tower
        const double f = 1 - entre(1.2, 3.4, t), g = entre(3.4, 6, t); const int n = (int)std::lround(11 * f), m = (int)std::lround(12 * g); quita(1, "dallas_b", X, Y);
        for (int i = 0; i < n; i++) { const int z = i % 6, w = z < 4 ? z : 6 - z; for (int j = 0; j < 5; j++) if (!j || j == 4 || j == w || i == n - 1) pon(1, X + i, 192 + j, N, ENCIMA); }
        for (int j = 0; j < 9; j++) if (j / 2 < n) pon(1, X + j / 2, 183 + j, N, ENCIMA);
        for (int i = 0; i < m; i++) { const int k = m - 12 + i, z = i % 8, w = z < 5 ? z : 8 - z, a = k > 5 ? 2 : 0; if (k < 0) continue; for (int j = -a; j < 6; j++) if (j == -a || j == 5 || j == w || k == 11 || k == 6) pon(1, 417 - i, 192 + j, N, ENCIMA); }
        for (int j = 0; j < 8 && j < m; j++) pon(1, 417 - j, 204 - j, N, ENCIMA); };
    for (int j = 168; j < 187; j++) pon(1, X, j, N, ENCIMA);        // the carriage that holds them to the tower
    if (!ya) { quita(1, "dallas", X, Y); estampa(1, "dallas_r", X, Y, ENCIMA); estampa(1, "starship", X, Y, ENCIMA); garra(true); const double w = std::fmod(T, 2.6); for (int i = 0; i < 4; i++) { double a = std::fmod(w + i * .65, 2.6); bola(1, C + 8 + a * 7, 200 + i % 2 * 24 - a * 2, 1.5 + a * 1.8, 0xf8e8c8, 0xd8b888, .7 - a * .27, ENCIMA); } return; }
    const double u = std::max(0., t - 2.6), h = 3.6 * u * u + .5 * u * u * u; quita(1, "dallas", X, Y); estampa(1, "dallas_r", X, Y, ENCIMA);
    for (int i = 0; i < 90 && t < 34; i++) { double n = 1.4 + i * .055, a = t - n; if (a < 0) continue; double q = suerte(i, 1), l = i & 1 ? 1 : -1, d = (1 - std::exp(-a / 1.7)) * (18 + 62 * q), r = 3 + 7 * suerte(i, 2) + a * .9; bola(1, C + l * d + a * 1.1, S - 1 - r * .55 - a * (.6 + q), std::min(r, 17.), A, B, .85 - std::max(0., a - 9 * (.5 + q)) * .09, ENCIMA); }       // the cloud on the ground
    for (int i = 0; i < 74 && t < 40; i++) { double hi = i * 4., v = std::sqrt(hi / 4.6) + 2.9; if (hi > h - 20 || t < v) continue; double a = t - v; bola(1, C + a * 1.6 + 2.5 * std::sin(i * 1.7), 236 - hi, 2.6 + a * .75 + 2 * suerte(i, 6), A, B, .8 - a * .05, DETRAS); }        // the trail
    if (t > 1.6 && h < 260) { double f = entre(1.6, 2.8, t); llama(1, C, 239 - h, 8 + 26 * f * entre(0, 14, h + 4), 4.2 * f, false); if (t < 3.6) bola(1, C, S - 1, 10 + 10 * f, 0xffffff, 0xffd060, .8, ENCIMA); }
    if (h < 260) estampa(1, "starship", X + (t > 1.6 && t < 4 ? (azar((uint32_t)(T * 30)) & 1) : 0), Y - h, ENCIMA, 0, 1, false, 1);
    // the return: it comes down tilted, straightens up and gets between the arms
    for (int i = 0; i < 70 && r < 4; i++) { double a = t - (L - 3 + i * .05); if (a < 0) continue; double q = suerte(i, 3), l = i & 1 ? 1 : -.7, z = 2 + 4 * suerte(i, 4) + a * 1.1; bola(1, C + l * (1 - std::exp(-a / 1.5)) * (14 + 46 * q) + a * 1.6, S - 1 - z * .55 - a * (.5 + q), std::min(z, 13.), A, B, .85 - std::max(0., a - 3 * q) * .11, ENCIMA); }       // the cloud it raises from above
    garra(false);
    if (r < 9 && yb > -60) { const Imagen& g = dib("superheavy"); const int px = (int)std::lround(xb), py = (int)std::lround(yb);
        if (r > -.5) { const double f = r > 0 ? 1 : 1 + 2 * r; const double trece = entre(2.7, 3.5, r); llama(1, px + 15, py + g.h - 1, f * (28 + 14 * trece + 7 * suerte((uint32_t)(T * 30), 1)), (2.7 + 2.6 * trece) * f, 2); }
        for (int j = 0; j < g.h; j++) for (int i = 0; i < g.w; i++) if (g.px[j * g.w + i] >> 24 > 127) pon(1, px + i + (int)std::lround(tuerce * (g.h - 1 - j) / g.h), py + j, N, ENCIMA); }
    garra(true); repostaje();
    for (int i = 0; i < 4 && r < -.5; i++) { double a = std::fmod(t + i * .8, 3.2); bola(1, xb + 20 + a * 6, yb + 40 - a * 3, 1.5 + a * 1.5, 0xf8e8c8, 0xd8b888, .7 - a * .21, ENCIMA); }       // the vapour, already hanging
}
void Fondo::muro() {      // the border wall: rusty steel bars with a plate on top. It follows the hills and is only seen in the bends (on the straight you look at point 352)
    const int A = 700, B = 1640, S = 20; static double loma[B - A + 2 * S + 1]; for (int i = 0; i <= B - A + 2 * S; i++) { int y = 226; while (y < 248 && !indice(0, A - S + i, y)) y++; loma[i] = 248 - y; }
    double suma = 0; for (int i = 0; i < 2 * S; i++) suma += loma[i];
    for (int x = A; x < B; x++) { const int i = x - A; suma += loma[i + 2 * S] - (i ? loma[i - 1] : 0); const double u = std::abs(x - 1190) / 490., cerca = 1 - entre(0, 1, u), alto = 6 + 17 * cerca, pie = 249 - suma / (2 * S + 1) * (.95 - .55 * cerca); const int y1 = (int)std::lround(pie), y0 = (int)std::lround(pie - alto), chapa = alto > 15 ? 4 : alto > 9 ? 3 : 1;
        const int paso = alto > 11 ? 3 : 2, z = x % paso; const bool poste = alto > 11 && x % 36 < 2;
        for (int y = y0; y <= y1; y++) { const int j = y - y0; uint32_t c; if (j < chapa) c = !j ? 0xc88858 : j == chapa - 1 ? 0x5c3020 : 0x9c5c38; else if (poste) c = x % 36 ? 0x4c2818 : 0xa86840; else if (!z) c = 0x9c5c38; else if (z == 1 && paso == 3) c = 0x5c3020; else continue; pon(0, x, y, c, ENCIMA); }
        for (int y = y1 + 1; y < 252; y++) if (y < y1 + 3) pon(0, x, y, 0x50401c, ENCIMA); }
}
void Fondo::sanAntonio() {     // the rocket lands and then the hat falls on it
    const int X = 424, Y = 178, C = 440, S = 245; const bool ya = suceso(C, 1.2, 60); quita(1, "bezos_q", X, Y); estampa(1, "bezos_r", X, Y, ENCIMA); const double t = ya ? T - desde_ : -1, L = 8.5, r = L - t;
    const uint32_t A = 0xf8f0e0, B = 0xc8a890; if (!ya) return; const double h = r > 0 ? 2.6 * r * r + r * 2 : 0;
    if (r > 0) { double x = r * r * .25 * 1.2; if (h < 270) { llama(1, C - x, 245 - h, 14 + 16 * entre(0, 60, h), 4, true); estampa(1, "bezos", X - x, 192 - h, ENCIMA); } } else estampa(1, "bezos", X, 192, ENCIMA);
    for (int i = 0; i < 60; i++) { double a = t - (L - 2.6 + i * .05); if (a < 0 || a > 9) continue; double q = suerte(i, 1), l = i & 1 ? 1 : -1, ra = 2 + 5 * suerte(i, 2) + a * .9; bola(1, C + l * (6 + (1 - std::exp(-a)) * 50 * q), S - ra * .5 - a * .7 * q, std::min(ra, 11.), A, B, .85 - a * .1, ENCIMA); }
    const double s = t - L - 1.2; if (s > 0) { double c = std::min(1., s / 5), f = 1 - c; estampa(1, "sombrero", X + 16 * f * std::sin(s * 2.6), 178 - 120 * f - (c >= 1 && s < 5.4 ? 2 * std::sin((s - 5) * 7.85) : 0), ENCIMA); }
}
void Fondo::area51() {
    // the hangar and the legs of the sign end where the rocks covered them; when the horizon goes down they were left in the air: they go on down to the ground
    for (int i = 344; i < 344 + 160; i++) for (int y = 240; y < 256; y++) { const int q = indice(1, i, 232 + (y & 7)), b = indice(1, i, 239); if (q && b && q >> 3 == b >> 3 && (q >> 3) == (indice(1, 400, 239) >> 3)) pon(1, i, y, rgb(q), ENCIMA, 1 / std::max(tono_, .05)); }
    quita(1, "ovni", 370, 148); quita(1, "haz", 388, 172); const double P = 42, ya = v_->m->vuelo ? llevo() - SALE51 - 5 : H + 4.4, t = std::fmod(std::max(0., ya - 3.4), P); if (ya < 0) return;      // there is nobody at the base until it has overtaken you
    double x = 370 + 3 * std::sin(T * .6), y = 148 + 2.5 * std::sin(T * 1.4), haz = 1;      // the mascot comes down the beam, walks on the roof, waves, comes back and goes up; the saucer goes for a spin
    if (ya < 3.4) { const double z = 3.4 - ya; haz = 0; x += 24 * z * z * .8; y -= 5 * z * z; }
    if (t > 28 && t < 38) { double q = t - 28; haz = 0; if (q < 3.2) { x += -20 * std::sin(q * 2) - 60 * std::pow(std::max(0., q - 1.2), 2.6); y -= 14 * entre(0, 1.5, q) + 40 * entre(1.5, 3.2, q); } else if (q < 6.6) y = -90; else { double z = 10 - q; x += 24 * z * z * .8; y -= 5 * z * z; } }
    if (haz) { const Imagen& g = dib("haz"); for (int j = 0; j < g.h + 4; j++) for (int i = 0; i < g.w; i++) { uint32_t c = g.px[std::min(j, g.h - 1) * g.w + i]; int yy = (int)std::lround(y) + 23 + j; if (c >> 24 > 127 && yy < 208) pon(1, 388 + i + (int)std::lround((x - 370) * (1 - j / 38.)), yy, c, DETRAS, 1 + .3 * std::sin((j + T * 34) * .55)); } }
    auto cla = [&](double cx, double base, int f, bool g) { estampa(1, "clawd", cx - 10, base - 11, ENCIMA, f, 6, g); }; const int anda = (int)(T * 8) & 1 ? 1 : 2, mira = std::fmod(T, 2.7) < .14 ? 5 : 0; const double SU = 208, C = 404, D = 368;
    if (ya < 3.4) {} else if (t < 4) cla(C + 2 * std::sin(T * 5), SU - 34 * (1 - entre(0, 4, t)), 0, false); else if (t < 4.8) cla(C, SU, mira, false); else if (t < 7.5) cla(C + (D - C) * (t - 4.8) / 2.7, SU, anda, true);
    else if (t < 17) { cla(D, SU, t > 8 && t < 15.5 ? 3 + ((int)(T * 5) & 1) : mira, true); if (t > 8.4 && t < 15.5) estampa(1, "hola", D - 6, 183, ENCIMA); }
    else if (t < 19.7) cla(D + (C - D) * (t - 17) / 2.7, SU, anda, false); else if (t < 21) cla(C, SU, 3 + ((int)(T * 5) & 1), false); else if (t < 26) cla(C + 2 * std::sin(T * 5), SU - 36 * entre(21, 26, t), (int)(T * 6) & 1 ? 1 : 2, (int)(T * 2) & 1);
    estampa(1, "ovni", x, y, ENCIMA); for (int i = 0; i < 7; i++) if (((int)(T * 7) + i) % 3 == 0) for (int a = 0; a < 3; a++) for (int b = 0; b < 2; b++) pon(1, (int)std::lround(x) + 6 + i * 8 + a, (int)std::lround(y) + 13 + b, i & 1 ? 0xa0ffb0 : 0xffffff, ENCIMA);
}
void Fondo::tornado() {
    const double cx = 560 + 90 * std::sin(T * .07) , top = 118, bot = 243; const uint32_t C[4] = {0x787c90, 0x989cb0, 0xb8bccc, 0x606478};
    for (int y = (int)top; y < bot; y++) { double q = (y - top) / (bot - top), w = 30 * std::pow(1 - q, 1.7) + 3.5, x = cx + 10 * std::sin(q * 3 + T * .8) * (1 - q * .4) + 3 * std::sin(q * 9 - T * 2.3); for (int i = (int)std::ceil(x - w); i <= x + w; i++) { double u = (i - x) / w, g = std::asin(std::max(-1., std::min(1., u))); if (std::fabs(u) > .8 && TRAMA[y & 3][(i + (int)(T * 20)) & 3] < 7) continue; if (q < .12 && TRAMA[y & 3][i & 3] > q * 130) continue;
            double s = std::sin(g * 2 + y * .33 - T * 11) + .6 * std::sin(g * 3 + y * .13 - T * 7); pon(1, i, y, C[u > .55 ? 3 : s > .7 ? 2 : s > -.4 ? 1 : 0], DETRAS); } }
    for (int i = 0; i < 26; i++) { double a = T * (2.5 + suerte(i, 1)) + i, r = 8 + 14 * suerte(i, 2); bola(1, cx + r * std::cos(a), bot - 3 - 5 * suerte(i, 3) + 2 * std::sin(a), 2 + 3 * suerte(i, 4), 0xc8c0a0, 0x908860, .8, std::sin(a) > 0 ? ENCIMA : DETRAS); }
    for (int i = 0; i < 16; i++) { double a = T * (3.5 + 2 * suerte(i, 5)) + i * 2, z = suerte(i, 6), r = 12 + 26 * z; pon(1, (int)(cx + r * std::cos(a)), (int)(bot - 10 - 70 * z + 4 * std::sin(a)), 0x504838, DETRAS); }
    double a = T * 1.5; if (std::sin(a) > -.3) estampa(1, "vaca", cx + 38 * std::cos(a) - 7, 186 + 7 * std::sin(a) + 10 * std::sin(T * .4), ENCIMA, 0, 1, std::sin(a) > 0);
}
void Fondo::washington() {
    for (int y = 200; y < 205; y++) for (int x = 430; x < 438; x++) if (indice(1, x, y)) marca(1, x, y, BORRA);       // the flag
    for (int i = 0; i < 8; i++) { int o = (int)std::lround(.9 * std::sin(T * 6 - i * .9) * std::min(1., i / 3.)); for (int j = 0; j < 5; j++) pon(1, 430 + i, 199 + j + o, i < 4 && j < 3 ? 0x2030a0 : j & 1 ? 0xf8f8f8 : 0xd02020, ENCIMA); }
    const int g = 392 + (int)std::lround(15 * std::sin(T * .35)), c = 5 + (int)std::lround(4 + 4 * std::sin(T * .5)); for (int y = 202; y < 214; y++) for (int x = 410; x < 414; x++) if (indice(1, x, y)) marca(1, x, y, BORRA);
    for (int y = 0; y < c; y++) pon(1, g, 203 + y, 0xc8c8a8, ENCIMA); for (int j = 0; j < 4; j++) for (int i = 0; i < 6; i++) pon(1, g - 3 + i, 203 + c + j, j ? 0xf0c028 : 0xc08810, ENCIMA);       // the load of the crane: gold bars
    if (std::fmod(T, 4.3) < 2.2) { const long f = (long)(T * 24); pon(1, 387, 219, 0xffffff, ENCIMA); for (int i = 0; i < 7; i++) { double a = 6.28 * suerte(f, i), r = 5 * suerte(f, i + 9); pon(1, 387 + (int)(r * std::cos(a)), 219 + (int)(r * std::sin(a) + r * .3), i & 1 ? 0xffe080 : 0xffa830, ENCIMA); } }     // welders
}
void Fondo::memphis() {
    for (int q = 0; q < 3; q++) for (int i = 0; i < 16; i++) { double a = std::fmod(T * .55 + i / 2. + q * .37, 8); bola(1, 427 + q * 16 + a * 3.4 + a * a * .5 + std::sin(a * 1.4 + q), 209 - a * 8.5, 1.6 + a * 1.05, 0xa08868, 0x5c4a38, .95 - a * .12, i & 1 ? ENCIMA : DETRAS); }
    baliza(1, 475, 200, 0); baliza(1, 497, 200, 1.6);
}
// ---- St. Louis: the F-47 (it is built there). It overtakes you just above the road, gets lost in the horizon and comes back to write 47 with smoke
double Fondo::delante(const Vista& v, uint16_t* buf, int W) {
    const VideoMem& m = *v.m; if (!sirve_ || !m.vuelo) return 0; if (etapa_ == 15) return platillo(v, buf, W); if (etapa_ == 2) return marineOne(v, buf, W); if (etapa_ != 6) return 0;
    const double t = llevo() - 40 / 60. - .9; if (t < 0 || t > 3) return 0;       // the noise starts on frame 40 and it is on top of you 0.9 s later
    const Imagen& g = dib("f47t"); if (!g.w) return 0; if (vuela_ != m.reloj - m.vuelo) { vuela_ = m.reloj - m.vuelo; meta_ = x0_[1]; }
    const double Z = 4.6 + 15 * t + 46 * t * t * t, sube = t < 1.1 ? 0 : 30 * (t - 1.1) * (t - 1.1), k = 200 / Z, hor = SUELO6 - v.ys[1], lejos = entre(.3, 1.8, t), cx = 160 + M_ + (pantalla(1, meta_) - 160) * lejos - 3.4 * (1 - .7 * lejos) * k, an = 15 * k; if (an < 2.5) return 0;
    if (!buf) return k; if (!sube) sombra(cx, hor + 1.9 * k, an * .42, std::max(1., .57 * k), buf, W); pega(g, (int)(T * 30) & 1, 2, cx, hor - (3.4 + sube) * k, an, buf, W); return k;
}
void Fondo::sombra(double cx, double cy, double a, double b, uint16_t* buf, int W) {      // on the ground: only where there is no object
    for (int y = std::max(0, (int)(cy - b)); y < std::min(224., cy + b); y++) for (int x = std::max(0, (int)(cx - a)); x < std::min((double)W, cx + a); x++) { const double p = (x - cx) / a, q = (y - cy) / b; if (p * p + q * q < 1 && buf[y * W + x] == 0xffff) buf[y * W + x] = 0x600a; }
}
void Fondo::pega(const Imagen& g, int foto, int fotos, double cx, double cy, double an, uint16_t* buf, int W) {      // a drawing at any size, like the objects of the board
    if (!g.w || an < 2) return; const int h = g.h / fotos; const double al = an * h / g.w; const int x0 = std::max(0, (int)std::ceil(cx - an / 2)), x1 = std::min(W, (int)std::ceil(cx + an / 2)), y0 = std::max(0, (int)std::ceil(cy - al / 2)), y1 = std::min(224, (int)std::ceil(cy + al / 2));
    for (int y = y0; y < y1; y++) { const int j = std::max(0, std::min(h - 1, (int)((y - cy + al / 2) / al * h))); for (int x = x0; x < x1; x++) { const uint32_t c = g.px[(foto * h + j) * g.w + std::max(0, std::min(g.w - 1, (int)((x - cx + an / 2) / an * g.w)))]; if (c >> 24 < 128) continue; const int q = tinta(c & 0xffffff, 1); if (q >= 0) buf[y * W + x] = 0xb800 | q; } }
}
// ---- Grand Canyon: the saucer from Area 51 overtakes you on the left, the mascot turns round to wave and they fly to the horizon; later it is seen arriving at the base (area51)
double Fondo::platillo(const Vista& v, uint16_t* buf, int W) {
    const double t = llevo() - SALE51; if (t < 0 || t > 4.2) return 0; const Imagen& g = dib("platillo"); if (!g.w) return 0;
    // the distance: it comes from behind, stays by your side for a second and a half and shoots off
    const double hor = SUELO6 - v.ys[1], ido = std::max(0., t - 2.35), Z = (2.2 + 12.3 * (1 - std::pow(1 - entre(0, .85, t), 3)) + .9 * t) * std::exp(2.9 * std::pow(ido, 1.7)), k = 200 / Z, an = 10.4 * k; if (!buf) return k;
    const double lado = -6.4 * (1 - entre(0, 1.2, ido)) + .35 * std::sin(t * 2.6), alto = 3.3 + .28 * std::sin(t * 4.1) + 5 * ido * ido, cx = 160 + M_ + lado * k, cy = hor - alto * k; const int luces = (int)(T * 12) % 3, mano = (int)(T * 6) & 1;
    if (an > 5) { if (ido < .5) sombra(cx, hor + 1.9 * k, an * .36, std::max(1., an * .058), buf, W); pega(g, luces + (((luces ^ mano) & 1) ? 3 : 0), 6, cx, cy, an, buf, W); if (t > .95 && ido < .15) { const double s = an / 168; pega(dib("hola"), 0, 1, cx + 60 * s, cy - 39 * s, 60 * s, buf, W); } }
    else if (const double q = (t - 3.35) / .5; q > 0 && q < 1) { const int r = (int)std::lround(7 * std::sin(q * 3.1416)), X = (int)std::lround(cx), Y = (int)std::lround(cy); for (int d = -r; d <= r; d++) for (int e = 0; e < 2; e++) { const int x = X + (e ? 0 : d), y = Y + (e ? d : 0); if (x < 0 || x >= W || y < 0 || y >= 224) continue; const int c = tinta(std::abs(d) * 2 > r ? 0x48e254 : 0xffffff, 1); if (c >= 0) buf[y * W + x] = 0xb800 | c; } }      // the twinkle as it goes out of sight
    return k;
}
// ---- Washington: Marine One overtakes you on the right when the rain stops, with Melania leaning out to see who is in the car, and leaves for the White House
double Fondo::marineOne(const Vista& v, uint16_t* buf, int W) {
    const VideoMem& m = *v.m; const double t = llevo() - 5 / 60. - .5; if (t < 0 || t > 5.6) return 0; const Imagen& g = dib("marine"); if (!g.w) return 0; if (vuela_ != m.reloj - m.vuelo) { vuela_ = m.reloj - m.vuelo; meta_ = 0; }
    const double hor = SUELO6 - v.ys[1], ido = std::max(0., t - 3.1), Z = (2.4 + 11.6 * (1 - std::pow(1 - entre(0, 1.1, t), 3)) + .35 * t) * std::exp(1.25 * std::pow(ido, 1.5)), k = 200 / Z, an = 12.6 * k; if (an < 3) return 0;
    const double casa = pantalla(1, 425) - 160; if (ido <= 0) meta_ = std::fabs(casa) < 150 + M_ ? 1 : 0; if (!buf) return k; const double lejos = entre(0, 1.9, ido), meta = meta_ ? std::max(-170. - M_, std::min(170. + M_, casa)) : 0;      // if the White House is in view, it goes towards it
    const double cx = 160 + M_ + (6.6 + .3 * std::sin(t * 1.9)) * k * (1 - lejos) + meta * lejos, cy = hor - (4.3 + .22 * std::sin(t * 2.7) + 1.4 * ido) * k;
    if (ido < .6) sombra(cx, hor + 1.9 * k, an * .3, std::max(1., an * .048), buf, W); pega(g, (int)(T * 30) & 3, 4, cx, cy, an, buf, W); return k;
}
void Fondo::escribe47(double t) {
    struct P { double x, y; bool humo; double an; }; static std::vector<P> R; const double V = 128;
    if (R.empty()) {      // the path, one pixel per step: the strokes of the 4 and the 7 are the part with smoke
        std::vector<std::array<double, 3>> q = {{-420, 46, 0}, {-140, 34, 0}, {-50, 6, 0}, {-8, -20, 0}, {22, -26, 0}, {36, -16, 0}, {34, -6, 0}, {31, -1, 1}, {4, 38, 1}, {0, 44, 1}, {7, 45, 1}, {48, 45, 1}, {54, 45, 0}, {72, 40, 0}, {74, 10, 0}, {58, -18, 0}, {42, -16, 0}, {37, -6, 0}, {37, 1, 1}, {37, 10, 1}, {37, 60, 1}, {37, 68, 1}, {38, 76, 0}, {50, 88, 0}, {66, 70, 0}, {60, 30, 0}, {58, 6, 0}, {66, 0, 0}, {71, 0, 1}, {78, 0, 1}, {106, 0, 1}, {112, 1, 1}, {111, 7, 1}, {92, 58, 1}, {88, 68, 1}, {88, 78, 0}, {104, 90, 0}, {150, 78, 0}, {300, 30, 0}, {620, -30, 0}};
        for (int k = 0; k < 3; k++) { std::vector<std::array<double, 3>> n = {q[0]}; for (size_t i = 0; i + 1 < q.size(); i++) for (double w : {.25, .75}) { std::array<double, 3> a; for (int j = 0; j < 3; j++) a[j] = q[i][j] * (1 - w) + q[i + 1][j] * w; n.push_back(a); } n.push_back(q.back()); q = n; }
        double falta = 0; for (size_t i = 0; i + 1 < q.size(); i++) { const double dx = q[i + 1][0] - q[i][0], dy = q[i + 1][1] - q[i][1], L = std::hypot(dx, dy); for (; falta < L; falta++) { const double w = falta / L; R.push_back({(q[i][0] + dx * w - 56) * 1.02, (q[i][1] + dy * w) * 1.02, q[i][2] * (1 - w) + q[i + 1][2] * w > .5, std::atan2(dy, dx)}); } falta -= L; } }
    if (t < 0) return; Salida& s = cruce_[5]; if (s.n != 1) { s.n = 1; s.x = x0_[0]; s.h = H; } const double va = t * V; size_t prim = 0; while (prim < R.size() && !R[prim].humo) prim++; if (va < prim) anda(s, 80, 0);
    const double y0 = 136 + (v_->ys[0] - v_->ys[1]); static const uint32_t C[3][2] = {{0xe02830, 0xa81828}, {0xffffff, 0xc8c8e0}, {0x3058e0, 0x2038a0}};
    for (size_t i = prim; i < R.size() && i < va - 13; i += 2) if (R[i].humo) { const double e = (va - 13 - i) / V, gas = entre(7, 11.5, e); if (gas >= 1) continue; const double r = 1.3 + 1.5 * std::min(1., e * 2.2) + .12 * e, nx = -std::sin(R[i].an), ny = std::cos(R[i].an);
        for (int f = 0; f < 3; f++) { const double sep = (f - 1) * (3.2 + .25 * std::min(e, 6.)), bx = s.x + R[i].x + nx * sep + 1.1 * e + .22 * e * std::sin(i * .11 + f), by = y0 + R[i].y + ny * sep + .22 * e * std::cos(i * .083 + f * 2);
            for (int y = (int)std::ceil(by - r); y <= by + r; y++) for (int x = (int)std::ceil(bx - r); x <= bx + r; x++) { if ((x - bx) * (x - bx) + (y - by) * (y - by) > r * r || (TRAMA[y & 3][x & 3] + .5) / 16 < gas) continue; pon(0, x, y, C[f][y > by + r * .35], ENCIMA); } } }
    if (va < R.size()) { const P& p = R[(size_t)va]; const double an = p.an < 0 ? p.an + 2 * 3.14159265 : p.an; const int A = dib("f47").w; const double X = s.x + p.x, Y = y0 + p.y; for (int k = 0; k < 7; k++) { const double d = 13 + k, l = 1 - k / 8.; pon(0, (int)std::lround(X - std::cos(p.an) * d), (int)std::lround(Y - std::sin(p.an) * d), k < 3 ? 0xffffff : (int)(T * 40 + k) & 1 ? 0xffa040 : 0x80b8ff, ENCIMA, l); }
        estampa(0, "f47", X - A / 2, Y - A / 2, ENCIMA, (int)std::lround(an / (2 * 3.14159265) * 32) & 31, 32); }
}
// ---- Pittsburgh: the steel mill, with its TARIFF STEEL sign. Every now and then a puff of smoke is a dollar
void Fondo::pittsburgh() {
    static const char* D[9] = {"...#...", ".#####.", "##.#.##", "##.#...", ".#####.", "...#.##", "##.#.##", ".#####.", "...#..."}; const int h = dib("acero").h, Y = 248 - h; static const double CX[3] = {8, 17.5, 26}, CY[3] = {8, 11, 14};
    for (int X : {204, 204 + 1024}) {
        for (int q = 0; q < 3; q++) for (int i = 0; i < 14; i++) { const double a = std::fmod(T * .6 + i / 2. + q * .37, 7); bola(0, X + CX[q] - a * 3 - a * a * .35 + std::sin(a * 1.3 + q), Y + CY[q] - a * 7.5, 1.7 + a * .95, 0x9c98a4, 0x5c5868, .95 - a * .135, i & 1 ? ENCIMA : DETRAS); }
        const double f = std::fmod(T, 1000); for (int i = 0; i < 9; i++) { const double w = 3.2 * (1 - i / 9.) * (.7 + .3 * std::sin(f * 13 + i)), o = std::sin(f * 9 + i * .7) * i * .25; for (int x = (int)std::ceil(-w); x <= w; x++) pon(0, X + 50 + (int)std::lround(x + o), Y - i, std::abs(x) < w * .45 && i < 5 ? 0xfff0a0 : i < 6 ? 0xffa030 : 0xe04820, DETRAS); }      // the flame of the blast furnace
        estampa(0, "acero", X, Y, ENCIMA); const double r = std::fmod(T, 5.2); estampa(0, "rotulo3", X + 76, Y + 4, ENCIMA, r < .5 ? 0 : r < 1.3 ? 1 : r > 4.2 && (int)(r * 8) & 1 ? 0 : 2, 3);
        for (int y = 49; y < h - 1; y++) for (int x = 97; x < 102; x++) if (suerte((int)(T * 12) * 64 + y, x) < .4) pon(0, X + x, Y + y, suerte((int)(T * 12), x * 77 + y) < .5 ? 0xffe070 : 0xff8020, ENCIMA);      // the molten steel, through the door
        for (int q = 0; q < 2; q++) { const double a = std::fmod(T + q * 2.6, 5.2), e = 1 + a * .32, bx = X + CX[q] - a * 4.5 + 3 * std::sin(a * 2 + q), by = Y + CY[q] - 7 - a * 11; if (a > 4.8) continue;
            for (int y = -1; y <= 9 * e; y++) for (int x = -1; x <= 7 * e; x++) { auto si = [&](int i, int j) { const int u = (int)std::floor(i / e), w = (int)std::floor(j / e); return i >= 0 && j >= 0 && u < 7 && w < 9 && D[w][u] == '#'; }; if (a > 3.4 && (TRAMA[y & 3][x & 3] + .5) / 16 < (a - 3.4) / 1.4) continue;
                const int px = (int)std::lround(bx - 3.5 * e) + x, py = (int)std::lround(by - 4.5 * e) + y; if (si(x, y)) pon(0, px, py, y < 4.5 * e ? 0x48d060 : 0x18a040, ENCIMA); else if (si(x - 1, y) || si(x + 1, y) || si(x, y - 1) || si(x, y + 1)) pon(0, px, py, 0x0c4820, ENCIMA); } } }
}
// ---- Oklahoma: DRILL, BABY, DRILL! Golden pump jacks and a well that blows every 14 seconds
void Fondo::oklahoma() {
    const double r = std::fmod(T, 4.6), t = std::fmod(H + 11, 14), sale = t > 7 ? 0 : entre(0, .5, t) * (1 - entre(6, 7, t)); const int palabra = r < 1 ? 1 : r < 2 ? 2 : r < 3.9 ? 3 : 0, luz = (int)(T * 5) & 1;
    for (int X : {0, 1024}) {
        if (sale > 0) for (int x = -15; x <= 15; x++) { const double w = std::min(1., t * .3) * 15; if (std::abs(x) < w) { pon(0, X + 254 + x, 247, 0x181420, ENCIMA); if (std::abs(x) < w * .8) pon(0, X + 254 + x, 248, 0x181420, ENCIMA); } }
        const int f = (int)(T * 11); estampa(0, "bomba", X + 188, 211, ENCIMA, f % 24, 24); estampa(0, "bomba", X + 388, 211, ENCIMA, (f + 9) % 24, 24, true); estampa(0, "bomba", X + 442, 211, ENCIMA, (f + 17) % 24, 24, true);
        const int o = sale > .3 ? (int)(T * 30) & 1 : 0; estampa(0, "torre13", X + 238 + o, 177, ENCIMA); estampa(0, "cartel13", X + 276, 215, ENCIMA, palabra * 2 + luz, 8);
        if (sale <= 0) continue; const double x0 = X + 254.5, y0 = 184, alto = 30 * sale;
        for (int y = 0; y < alto; y++) { const double w = 2.1 + y * .11, q = .8 * std::sin(y * .5 - T * 25); for (int x = (int)std::ceil(-w); x <= w; x++) pon(0, (int)std::lround(x0 + x + q), (int)(y0 - y), x > w * .3 ? 0x60587c : 0x181420, ENCIMA); }
        for (int i = 0; i < 230; i++) { const double vida = 1.6, a = std::fmod(T + vida * suerte(i, 1), vida), vx = 34 * (suerte(i, 2) + suerte(i, 3) - 1), vy = 18 + 30 * suerte(i, 4); if (a > t || suerte(i, 5) > sale) continue; const double x = x0 + vx * a * 1.2, y = y0 - alto - vy * a + 52 * a * a; if (y > 247) continue; const int g = i % 4; for (int k = 0; k <= g; k++) pon(0, (int)x + (k & 1), (int)y + (k >> 1), k ? 0x181420 : i % 5 ? 0x2c2440 : 0x786c98, ENCIMA); } }
}
bool Fondo::puesta(const VideoMem& m) const {
    const int e = m.etapa; if (e < 1 || e > 16 || firma_.empty()) return false; const uint8_t* f = &firma_[(e - 1) * FIRMA + 4]; const int b = e & 1 ? 8 : 11; int mal = 0; for (int p = 0; p < 3; p++) for (int i = 0; i < 1024; i++) mal += (uint8_t)(m.tile[(b + p) * 0x800 + 1024 + i] * 0x9e3779b1u >> 24) != f[p * 1024 + i]; return mal <= 60;
}
void Fondo::prepara(const Vista& v, const uint8_t* tiles, int M, uint16_t* col) {
    if (firma_.empty()) return; const VideoMem& m = *v.m; v_ = &v; tiles_ = tiles; col_ = col; M_ = M;
    for (int k = 0; k < 2; k++) { for (int i : sucio_[k]) capa_[k][i] = 0; sucio_[k].clear(); } for (uint16_t q : gastados_) cual_[q] = -1; gastados_.clear();
    T = (std::fabs(v.ahora - m.reloj) < 4 ? v.ahora : m.reloj) / 60.; sirve_ = false; const int e = m.etapa; if (e < 1 || e > 16) { etapa_ = 0; return; }
    base_[0] = e & 1 ? 0 : 4; base_[1] = e & 1 ? 8 : 11; const uint8_t* f = &firma_[(e - 1) * FIRMA];
    if (!puesta(m)) { etapa_ = 0; return; }                      // these are not the backgrounds of this stage: they are loading, or it is another screen
    for (int k = 0; k < 2; k++) { const uint16_t pg = m.text[0x740 + k]; int sx = (160 + 0xc0 - v.xs[k]) & 0x3ff, p = (pg >> (sx >> 9 & 1) * 4 & 15) - base_[k]; if (p < 0 || p >= (k ? 3 : 4)) { if (k) { etapa_ = 0; return; } continue; } x0_[k] = trozo(k, p) * 512 + (sx & 511); }
    long a = 0, b = f[0] | f[1] << 8 | f[2] << 16; for (int i = 0; i < 1024; i++) { auto s = [](uint16_t q) { return (q & 15) + (q >> 4 & 15) + (q >> 8 & 15); }; a += s(m.pal[i]); } tono_ = b ? std::min(1., a * 1.04 / b) : 1;      // the game fades the colours at the beginning and at the end
    if (etapa_ != e || T < ini_) { etapa_ = e; ini_ = T; desde_ = -1; visto_ = T; for (auto& s : cruce_) s.n = -1; apunta(); } H = T - ini_; sirve_ = true;
    switch (e) {
    case 1: remolque(0, 46, 9, 26, 122, "pancarta1"); flota(1, 80, 2, -9, 128, "dirigible", 0); helicoptero(2, 52, 30, -30, 176, false); estela(3, 60, 24, 24, 112); bandada(4, 34, 5, 17, 168, 0x586880); break;
    case 2: if (!foto) washington(); helicoptero(0, 38, 27, 30, 168, false); bandada(1, 30, 14, -16, 150, 0x406070); estela(2, 55, 20, -22, 118); break;
    case 3: if (!foto) pittsburgh(); estela(0, 40, 3, 24, 116); bandada(1, 28, 10, -18, 160, 0x5870a0); flota(2, 70, 18, 8, 150, "globo2", .4); break;
    case 4: bandada(0, 24, 3, 17, 150, 0x400818); bandada(1, 31, 12, 14, 172, 0x500c18); flota(2, 60, 15, -8, 150, "globo1", .3); break;
    case 5: if (!foto) ventanas(); fugaz(0, 9, 3); fugaz(1, 13, 7); reactor(2, 34, 4, 30, 140, true); reactor(3, 47, 22, -24, 122, true); if (!foto) baliza(1, 385, 192, 0); if (!foto) baliza(1, 128, 186, 1.5); if (!foto) baliza(1, 640, 186, 1.5); helicoptero(4, 55, 32, 26, 172, true); break;
    case 6: if (m.vuelo) escribe47(m.vuelo / 60. + T - m.reloj / 60. - 5); flota(0, 60, 1, 8, 170, "globo0", .5); flota(1, 60, 6, 9, 150, "globo1", .3); flota(2, 60, 13, 7, 176, "globo2", .6); flota(3, 60, 30, -8, 160, "globo1", .4); estela(4, 50, 20, -24, 112); break;
    case 7: if (!foto) memphis(); reactor(0, 30, 5, 34, 150, false); reactor(1, 30, 17, 34, 136, false); bandada(2, 33, 11, -15, 165, 0x584038); break;
    case 8: estrellas(260, 60, 236); choque(0, 19, 2.5); fugaz(1, 7, 2); fugaz(2, 11, 6); reactor(3, 45, 20, -26, 150, true); break;
    case 9: if (!foto) ventanas(); if (!foto) rotulo(1, 399, 205, 445, 216, 0xf850a8, std::fmod(T, 6) > .5 && (std::fmod(T, 6) < .7 || std::fmod(T, 6) > .85)); remolque(0, 44, 6, 26, 150, "pancarta9"); bandada(1, 26, 3, -16, 170, 0x502860); break;
    case 10: if (!foto) rotulo(1, 416, 210, 496, 216, 0xf0f0f8, std::fmod(T, 5) > .3); { double q = std::fmod(T, 2.4); if (!foto) rotulo(1, 436, 176, 470, 208, 0x40e8f8, q < 1.7 || q > 1.9); } reactor(0, 42, 6, 28, 130, false); bandada(1, 30, 12, 15, 160, 0x503868); break;
    case 11: if (!foto) sanAntonio(); bandada(0, 30, 16, 16, 156, 0x605048); estela(1, 55, 24, -24, 112); break;
    case 12: if (!foto) muro(); if (!foto) dallas(); bandada(0, 30, 6, -16, 150, 0x201808); break;
    case 13: if (!foto) oklahoma(); if (!foto) tornado(); bandada(0, 26, 4, 20, 156, 0x405038); break;
    case 14: for (int i = 0; i < 3; i++) estampa(1, "ventilador", 330, 162 + 24 * i, ENCIMA, (int)(T * (i == 1 ? 26 : 30) + i * 5) & 31, 32);
        for (int i = 0; i < 150; i++) { double s = 9 + 12 * suerte(i, 1), y = std::fmod(T * s + 170 * suerte(i, 2), 170); pon(1, (int)(1536 * suerte(i, 3) + 5 * std::sin(T * .9 + i) - T * 6), 76 + (int)y, 0xf8f8ff, ENCIMA, .8 + .2 * suerte(i, 4)); } estela(3, 60, 12, 22, 116); break;
    case 15: if (!foto) area51(); bandada(0, 30, 9, 15, 164, 0x604010); break;
    case 16: if (!foto) ventanas(); fugaz(0, 8, 3); fugaz(1, 12, 6); reactor(2, 36, 5, -30, 136, true); helicoptero(3, 44, 14, 28, 168, true); for (int i = 0; i < 3; i++) foco(250 + i * 110, 236, 3.1416 + .5 * std::sin(T * (.5 + .13 * i) + i * 2), .035); break;
    }
}
