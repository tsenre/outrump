// SPDX-License-Identifier: GPL-3.0-or-later
// Replays a recording without a window and prints a checksum of state, picture and sound: replay set.zip game.bin [every] [stage] [outrump.dat]
// "every": how often the picture is checked (frames); two in-between pictures are checked too
#ifndef REFERENCE
#include "../src/datos.h"
#endif
#include "../src/placa.h"
#include "../src/suave.h"
#include <cstdio>
#include <cstdlib>
static unsigned mix(unsigned h, const void* p, size_t n) { const uint8_t* b = (const uint8_t*)p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u; return h; }
int main(int c, char** v) {
    if (c < 3) { puts("replay set.zip game.bin [every] [stage] [outrump.dat]"); return 2; }
    static Placa p; std::string e;
#ifdef REFERENCE
    if (!p.carga(v[1], e)) { puts(e.c_str()); return 1; }
#else
    Rom r; if (!readRom(v[1], r, e)) { puts(e.c_str()); return 1; }
    if (c > 5) { static Datos d; Rom n; if (!d.abre(v[5], "", e) || !d.parche(r, n, e)) { puts(e.c_str()); return 1; } p.carga(n, &d); } else p.carga(r);
    if (!p.avisos.empty()) puts(p.avisos.c_str());
#endif
    FILE* h = fopen(v[2], "rb"); if (!h) { puts("Cannot open the recording"); return 1; }
    const int every = c > 3 ? atoi(v[3]) : 60, stage = c > 4 ? atoi(v[4]) : 0; if (stage) p.posicion = stage + (stage - 1) / 4 * 4; static Suave s; s.carga(p.sub); static Vista w; static uint32_t im[576 * 224]; unsigned st = 2166136261u, pi = st, mi = st, so = st; uint8_t b[4]; int n = 0;
    while (fread(b, 1, 4, h) == 4) { Mandos m; m.volante = b[0]; m.gas = b[1]; m.freno = b[2]; m.moneda = b[3] & 1; m.start = b[3] & 2; m.turbo = b[3] & 4; m.marcha = b[3] & 8; m.ancho = b[3] & 128; p.cuadro(m);
        so = mix(so, p.son.sal.data(), p.son.sal.size() * 2); s.nuevo(p.vm, p.cuadros, p.camino());
        if (++n % every == 0) { p.pinta(im); pi = mix(pi, im, p.vid.W * 224 * 4); for (int k = 0; k < 2; k++) { s.vista(p.cuadros + k * .5, w); p.vid.render(w, im); mi = mix(mi, im, p.vid.W * 224 * 4); } }
        if (n % 3000 == 0) { st = mix(mix(st, p.ram, sizeof p.ram), p.ram2, sizeof p.ram2); printf("%6d state %08x picture %08x smooth %08x sound %08x width %d\n", n, st, pi, mi, so, p.vid.W); } }
    printf("%d frames\n", n);
}
