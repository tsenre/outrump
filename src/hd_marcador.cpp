// SPDX-License-Identifier: GPL-3.0-or-later
// The dials and counters of the photographic look: the values come from the text layer of the game and are painted here with new pieces, in the same place and the same colours
#include "hd.h"
#include <windows.h>
#include <GL/gl.h>
#include <cmath>
#include <algorithm>
uint32_t hdRgb(uint16_t v);
// Reads the layer and keeps what it knows how to paint (erasing it from buft); the rest comes out as always
void Hd::anota(const Placa& pc, int cat) {
    letras_.clear(); const Tex *g8 = pieza("hud_g8"), *g16 = pieza("hud_g16"); if (!foto_ || !g8 || !g16) return; const Video& V = pc.vid; const VideoMem& m = pc.vm;
    auto en = [&](int x, int y) { return x < 0 || x > 39 || y < 0 || y > 27 ? 0 : (int)m.text[y * 64 + 24 + x]; }; auto borra = [&](int x, int y) { for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) buft[(y * 8 + j) * V.W + x * 8 + i + V.M] = 0; };
    auto indice = [&](int w, int i, int j) { return V.tiles_[(w & 0x1ff) * 64 + j * 8 + i]; }; auto color = [&](int w, int k, double* c) { const uint32_t q = hdRgb(m.pal[(w >> 9 & 7) * 8 + k]); for (int s = 0; s < 3; s++) c[s] = (q >> (8 * s) & 255) / 255.; };
    auto tono = [&](int w, Letra& l) { double top = -1; for (int k = 1, usa = 0; k < 8; k++) { usa = 0; for (int i = 0; i < 64 && !usa; i++) usa = indice(w, i & 7, i >> 3) == k; double c[3]; color(w, k, c); const double b = c[0] * .3 + c[1] * .59 + c[2] * .11; if (usa && b > top) { top = b; l.r = c[0] * .88 + .12 * b + .06; l.g = c[1] * .88 + .12 * b + .06; l.b = c[2] * .88 + .12 * b + .06; } } };
    auto glifo = [&](const Tex* t, int n, int col, int fil, int x, int y, int alto, int w) { Letra l; l.t = t; l.x = x * 8 - 1; l.y = y * 8 - 1; l.w = 10; l.h = alto + 2; l.u0 = (n % col) / (double)col; l.u1 = l.u0 + 1. / col; l.v0 = (n / col) / (double)fil; l.v1 = l.v0 + 1. / fil; tono(w, l); letras_.push_back(l); };
    auto placa = [&](const char* n, double x, double y, double w, double h) { if (const Tex* t = pieza(n)) { Letra l; l.t = t; l.x = x; l.y = y; l.w = w; l.h = h; letras_.push_back(l); } };
    auto liso = [&](double x, double y, double w, double h, double r, double g, double b) { Letra l; l.t = pieza("v_luz"); if (!l.t) return; l.x = x; l.y = y; l.w = w; l.h = h; l.u0 = l.v0 = .49; l.u1 = l.v1 = .51; l.r = r; l.g = g; l.b = b; letras_.push_back(l); };
    // The table of records: the little cars that bring each row become our own, with its smoke. The place comes from the first painted pixel of the drawing of the game
    const bool tab = tabla(m, false); if (tab) for (int y = 8; y <= 20; y += 2) { int x0 = 99, fil = m.text[y * 64 + 24 + 39] >> 15; for (int x = -8; x < 40; x++) { const int w = m.text[y * 64 + 24 + x], t = w & 0x1ff; if ((w >> 9 & 7) == 3 && t >= 0x160 && t <= 0x190) { if (x0 == 99) x0 = x, fil = w >> 15; if (x >= 0) borra(x, y); } }
        if (x0 == 99 || fil != cat) continue; int px = 0; { const int w = m.text[y * 64 + 24 + x0]; for (px = 0; px < 7; px++) { bool h = false; for (int j = 0; j < 8; j++) h |= indice(w, px, j) != 0; if (h) break; } } const double X = x0 * 8 + px; if (menu_ != 3 && (X < 20 || X > 256)) continue; static const char* H[] = {"v_humo0", "v_humo1", "v_humo2", "v_humo3"};
        for (int i = 5; i >= 0; i--) { const double q = (i + (cuadro % 5) / 5.) / 6, r = 5 + 9 * q; placa(H[(i + cuadro / 5) & 3], X + 20 + 26 * q - r / 2, y * 8 + 5 - r * .7 - 2 * q, r, r); letras_.back().r = letras_.back().g = letras_.back().b = .85; } placa("menu_mini4", X - 2, y * 8 - 8.2, 25, 23.3); }
    for (int y = 0; y < 28; y++) for (int x = 0; x < 40; x++) { const int w = en(x, y), t = w & 0x1ff, pal = w >> 9 & 7; if (w >> 15 != cat || !t || t == 0x120) continue; if (tab && pal == 3 && y >= 8 && y <= 20 && t >= 0x160 && t <= 0x190) continue;
        if (tab && t >= 0x41 && t <= 0x5a) { borra(x, y); glifo(g8, t - 32, 16, 4, x, y, 8, w); Letra& l = letras_.back(); l.r = .62; l.g = .74; l.b = 1; continue; }
        if (pal == 5 && ((t >= 0x18b && t <= 0x18f) || t == 0x19a || t == 0x19b || t == 0x1af)) { borra(x, y); if (t != 0x1af) continue;      // BAT%: the battery, filled according to the seconds left
            int n = 0; for (int i = 5; i < 7; i++) { const int d = (en(x + i, y) & 0x1ff) - 0x80; if (d >= 0 && d < 20) n = n * 10 + d / 2; } const double q = std::clamp(n / 60., 0., 1.); placa("hud_bat", x * 8 - 2, y * 8 + 2, 36, 16);
            const bool poca = n <= 10, luce = !poca || cuadro % 24 < 14; const double c[3] = {q > .5 ? .10 : q > .25 ? .95 : .95, q > .5 ? .72 : q > .25 ? .50 : .08, q > .5 ? .24 : .05}; if (q > 0 && luce) liso(x * 8 + 1.6, y * 8 + 5.6, 28.8 * std::max(q, .06), 8.8, c[0], c[1], c[2]); placa("hud_bat2", x * 8 - 2, y * 8 + 2, 36, 16); continue; }
        if (pal == 5 && t >= 0x109 && t <= 0x112) { borra(x, y); if (t == 0x109) placa("hud_score", x * 8 - 2, y * 8 + 2, 44, 16); continue; }
        if (pal == 5 && ((t >= 0x19c && t <= 0x19f) || (t >= 0x1ab && t <= 0x1ae))) { borra(x, y); if (t == 0x19c) placa("hud_lap", x * 8 - 2, y * 8 + 2, 36, 16); continue; }
        if (pal == 4 && t == 0x118) {                       // the bar of the thrusters
            // Like the original: yellow up to where it is full and, as it heats up, the red fills OVERHEAT, which lights up. What is empty, dark
            int lleno = 0, rojo = 0; bool luce = false; const int k = indice(0x126, 4, 4); for (int i = 1; i <= 5; i++) for (int j = 0; j < 8; j++) lleno += indice(en(x + i, y), j, 4) == k;
            for (int i = 6; i <= 9; i++) for (int j = 0; j < 64; j++) { double c[3]; const int v = en(x + i, y), q = indice(v, j & 7, j >> 3); if (!q) continue; color(v, q, c); if (c[0] > .7 && c[1] < .3) rojo = std::max(rojo, (i - 6) * 8 + (j & 7) + 1); luce |= c[0] > .9 && c[1] > .9 && c[2] > .9; }
            for (int j = 0; j < 2; j++) for (int i = 0; i < 11; i++) if ((en(x + i, y + j) >> 9 & 7) == 4) borra(x + i, y + j);
            const double X = x * 8 + 5, Y = y * 8 - 2, a = std::clamp(lleno / 40., 0., 1.) * 40.3; placa("hud_barra", X, Y, 78, 13); liso(X + 3, Y + 3, 40.3, 7, .045, .05, .075);
            if (a > .3) { liso(X + 3, Y + 3, a, 7, 1, .92, .02); liso(X + 3, Y + 3, a, 1.8, 1, 1, .50); liso(X + 3, Y + 8.7, a, 1.3, .86, .68, 0); }
            placa(luce ? "hud_calor2" : "hud_calor0", X + 43.3, Y + 2, 32, 9); if (rojo) if (const Tex* t = pieza("hud_calor1")) { const double q = std::min(1., rojo / 32.); Letra l; l.t = t; l.x = X + 43.3; l.y = Y + 2; l.w = 32 * q; l.h = 9; l.u1 = q; letras_.push_back(l); }
            continue; }
        if (pal == 4 && y >= 26) continue;
        if (pal == 7 && t >= 0x16a && t <= 0x16e) { borra(x, y); if (t == 0x16a) placa("hud_estrella", x * 8 - 11.5, y * 8 - 1.6, 11, 11); glifo(g8, "STAGE"[t - 0x16a] - 32, 16, 4, x, y, 8, w); continue; }
        if (t > 0x120 && t < 0x160) { borra(x, y); glifo(g8, t - 0x120, 16, 4, x, y, 8, w); continue; }
        if (t == 0x2e || (t >= 0x30 && t < 0x3a)) { borra(x, y); glifo(g8, t - 32, 16, 4, x, y, 8, w); continue; }
        if (tab && y > 21 && y < 26 && (pal == 3 || pal == 4) && (t == 0xd7 || t == 0x97 || t == 0x98 || t == 0xd4 || t == 0xd5)) {      // the dot, the erase arrow and END, which close the alphabet
            borra(x, y); auto pon = [&](const Tex* f, int n, int col, int fil, double X, double Y, double an, double al) { Letra l; l.t = f; l.x = X; l.y = Y; l.w = an; l.h = al; l.u0 = (n % col) / (double)col; l.u1 = l.u0 + 1. / col; l.v0 = (n / col) / (double)fil; l.v1 = l.v0 + 1. / fil; l.r = pal == 4 ? 1 : .52; l.g = pal == 4 ? .95 : .66; l.b = pal == 4 ? .55 : 1; letras_.push_back(l); };
            if (t == 0xd7) pon(g16, 38, 10, 4, x * 8 - 1, y * 8 - 9, 10, 18); else if (t == 0x97) pon(g8, '<' - 32, 16, 4, x * 8 - 1, y * 8 + 2, 11, 12); else if (t == 0xd4) for (int i = 0; i < 3; i++) pon(g8, "END"[i] - 32, 16, 4, x * 8 + 1, y * 8 - .5 + i * 5.4, 7, 7); continue; }
        const size_t van_ = letras_.size(); const int n = t >= 0xa0 && t < 0xd4 ? (t - 0xa0) / 2 : t >= 0x80 && t < 0x94 ? 26 + (t - 0x80) / 2 : -1; if (n >= 0 && !(t & 1) && (en(x, y + 1) & 0x1ff) == t + 1) { borra(x, y); borra(x, y + 1); glifo(g16, n, 10, 4, x, y, 16, w); }
        else if (t == 0x99 && (en(x, y + 1) & 0x1ff) == 0x9a) { borra(x, y); borra(x, y + 1); glifo(g16, 36, 10, 4, x, y, 16, w); }
        if (tab && pal == 3 && y > 21 && letras_.size() > van_) { Letra& l = letras_.back(); l.r = .52; l.g = .66; l.b = 1; } }
}
void Hd::marcador(double y0, double y1, double sube) {
    static auto ul = (GLint(APIENTRY*)(GLuint, const char*))wglGetProcAddress("glGetUniformLocation"); static auto u1 = (void(APIENTRY*)(GLint, GLfloat))wglGetProcAddress("glUniform1f"); static auto u3 = (void(APIENTRY*)(GLint, GLfloat, GLfloat, GLfloat))wglGetProcAddress("glUniform3f"); static auto u4 = (void(APIENTRY*)(GLint, GLfloat, GLfloat, GLfloat, GLfloat))wglGetProcAddress("glUniform4f");
    if (letras_.empty()) return; u1(ul(pSpr, "corte"), .99f); u4(ul(pSpr, "bruma"), 0, 0, 0, 0); u4(ul(pSpr, "cuerpo"), 0, 0, 0, 0); const int luz = ul(pSpr, "luz"); unsigned puesta = 0;
    for (auto& l : letras_) { const double c = l.y + l.h / 2; if (c < y0 || c >= y1) continue; if (l.t->gl != puesta) glBindTexture(GL_TEXTURE_2D, puesta = l.t->gl); u3(luz, (float)l.r, (float)l.g, (float)l.b); glBegin(GL_TRIANGLE_STRIP); for (int k = 0; k < 4; k++) { glTexCoord2d(k & 1 ? l.u1 : l.u0, k & 2 ? l.v1 : l.v0); glVertex3d(l.x + (k & 1 ? l.w : 0), l.y + sube + (k & 2 ? l.h : 0), 0); } glEnd(); }
    u3(luz, 1, 1, 1);
}
// Is the table of records on? In the demo it goes over the race; when the game is over, with its background picture (conFondo)
bool Hd::tabla(const VideoMem& m, bool conFondo) {
    if ((m.text[6 * 64 + 24 + 7] & 0x1ff) != 0x153 || (m.text[6 * 64 + 24 + 15] & 0x1ff) != 0x14e || (m.text[6 * 64 + 24 + 28] & 0x1ff) != 0x152) return conFondo && m.text[0x741] == 0x8888 && (m.tile[8 * 0x800 + 7 * 64 + 28] & 0x1fff) == 0x1331;
    return !conFondo || (m.text[0x741] == 0x8888 && (m.tile[8 * 0x800 + 7 * 64 + 28] & 0x1fff) == 0x1331);
}
