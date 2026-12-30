// SPDX-License-Identifier: GPL-3.0-or-later
// Runs the menu without a window: menu set.zip outrump.dat keys out.raw aspect. keys: one letter every half second (U D L R up, down, left, right; A accept, B back, H help, . nothing)
// Saves a 572x224 BGRA picture every half second
#include "../src/menu.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
int main(int c, char** v) {
    if (c < 6) return 2;
    static Menu m; std::string e; Rom r; if (!readRom(v[1], r, e)) { puts(e.c_str()); return 1; } Datos d; Rom n; if (!d.abre(v[2], "", e) || !d.parche(r, n, e)) { puts(e.c_str()); return 1; } auto t0 = std::chrono::steady_clock::now(); if (!m.carga(r, n, d)) { puts("no title screen"); return 1; } if (!m.avisos.empty()) puts(m.avisos.c_str()); printf("ready in %.2f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    Opciones o; o.formato = atoi(v[5]); m.abre(o); FILE* h = fopen(v[4], "wb"); static uint32_t im[576 * 224], z[572 * 224]; const int N = (int)strlen(v[3]) * 30;
    for (int f = 0; f < N && !m.orden(); f++) { if (f % 30 == 0) if (const char* q = strchr("UDLRABH", v[3][f / 30])) m.pulsa((Menu::Tecla)(q - "UDLRABH"), o);
        m.cuadro(o); m.pinta(o, 1 / 60., 0, im); m.prepara();
        if (f % 30 == 29) { memset(z, 0, sizeof z); for (int y = 0; y < 224; y++) memcpy(z + y * 572 + (572 - m.W) / 2, im + y * m.W, m.W * 4); fwrite(z, 4, 572 * 224, h); } }
    fclose(h); printf("order %d\n", m.orden());
}
