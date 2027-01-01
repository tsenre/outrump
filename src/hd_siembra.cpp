// SPDX-License-Identifier: GPL-3.0-or-later
// What grows on the verges (hd/prueba_foto/siembra.txt): grass, bushes, flowers and stones that the game does not have. They are decoration: you cannot crash into them.
// Each plant has its fixed place on the road: the distance grows evenly with the stripes of the asphalt, ln z = la + (k + suma / 16) * lr, and the draw comes from k
#include "hd.h"
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <algorithm>
#include <cmath>
#include <cstring>
static const double FOCO = 277;
static double azar(unsigned a, unsigned b, unsigned c, unsigned d) { unsigned h = a * 374761393u + b * 668265263u + c * 2246822519u + d * 3266489917u; h = (h ^ h >> 13) * 1274126177u; h ^= h >> 16; h *= 2654435769u; return (h ^ h >> 15) / 4294967296.; }
void Hd::siembras(const std::string& f) {
    FILE* h = fopen(f.c_str(), "rb"); if (!h) return; char l[300], e[60], d[80]; Semilla s; while (fgets(l, 300, h)) { if (char* c = strchr(l, '#')) *c = 0; if ((s.modo = 0, s.fin = 1, sscanf(l, "%59s %79s %lf %lf %lf %lf %lf %lf %d %lf", e, d, &s.paso, &s.ancho, &s.x0, &s.x1, &s.cuantas, &s.corros, &s.modo, &s.fin)) < 8) continue; auto i = galeria.find("f:" + std::string(d)); if (i == galeria.end()) continue; s.t = &puestos[i->second.get()]; { auto j = galeria.find(i->first + "m"); s.m = j == galeria.end() ? nullptr : &puestos[j->second.get()]; } s.f.clear(); for (int k = 1; k < 64; k++) { auto j = galeria.find(i->first + "-" + std::to_string(k)); if (j == galeria.end()) break; s.f.push_back(&puestos[j->second.get()]); }      // m: with letters, for the other side; -1, -2...: animated
        for (char* c = strtok(e, ","); c; c = strtok(0, ",")) { const int k = atoi(c); if (k > 0 && k < 17) semillas_[k].push_back(s); } }
    fclose(h);
}
// Those in sight now, from far to near
void Hd::siembra(const Via& v, int etapa, int M, double ahora) {
    matas_.clear(); if (!v.vale || etapa < 1 || etapa > 16 || semillas_[etapa].empty()) return; const double k0 = (std::log(7.) - la) / lr - v.suma / 16, k1 = (std::log(900.) - la) / lr - v.suma / 16;
    // Where the game already has something, nothing: neither on top of the water nor inside a house
    struct Caja { double a, b, z0, z1; }; static std::vector<Caja> C; C.clear(); for (auto& q : B.p) if (q.z > 5 && !q.coche && !q.frente) { double c[4] = {q.x0, q.y0, q.x1, q.y1}; if (q.exacta) rect(q, q.z, q.X, q.H, q.rx, q.ry, B.v, c); if (c[3] < en(B.v.Y, q.z) - 6) continue; double z1 = q.z; if (c[3] > en(B.v.Y, q.z) + 2.5) while (z1 < 900 && en(B.v.Y, z1) < c[3]) z1 *= 1.04; const double w = (c[2] - c[0]) * (q.ensancha - 1) / 2; C.push_back({(c[0] - w - 160) * 512 / q.z, (c[2] + w - 160) * 512 / q.z, q.z * .96, z1 * 1.04}); }
    // There is no ground left between the sections of a slope: pieces of bushes peeped out through the joints
    { double r[2][4]; bool hay[2] = {}; for (auto& q : B.p) if (q.tex && q.tex->talud && q.z > 5) { double c[4] = {q.x0, q.y0, q.x1, q.y1}; if (q.exacta) rect(q, q.z, q.X, q.H, q.rx, q.ry, B.v, c); if (c[2] - c[0] < 1) continue; const double xc = 160 + (en(B.v.cx[B.v.hay[0] ? 0 : 1], q.z) - 160), a = (c[0] - 160) * 512 / q.z, b = (c[2] - 160) * 512 / q.z; const int s = (c[0] + c[2]) / 2 > xc; double* k = r[s]; if (!hay[s]) { hay[s] = true; k[0] = a; k[1] = b; k[2] = q.z; k[3] = q.z; } k[0] = std::min(k[0], a); k[1] = std::max(k[1], b); k[2] = std::min(k[2], q.z); k[3] = std::max(k[3], q.z); }
        for (int s = 0; s < 2; s++) if (hay[s]) C.push_back({s ? r[s][0] : -1e6, s ? 1e6 : r[s][1], r[s][2] * .85, r[s][3] * 1.3}); }
    // The green sign before the SUPERCHARGER (CHECKPOINT NEXT): from there to the goal the part `fin` of each thing is left
    { Letrero& L = letrero_; if (L.etapa != etapa || ahora < L.t || ahora - L.t > 90) L = {etapa, false, 0, v.suma, ahora}; if (v.suma < L.suma - 4096) L.k += 512; L.suma = v.suma; L.t = ahora; if (!L.visto) for (auto& q : B.p) if (q.dib >= 0x3de99 && q.dib <= 0x3e3a3 && q.z > 5) { L.visto = true; L.k = (std::log(q.z) - la) / lr - v.suma / 16; break; } }
    double a0 = 1e9, a1 = -1e9, pie = 440; for (auto& q : B.p) if (q.coche && q.tex && q.tex->co && !(q.tex->co->grupo & 1)) { a0 = std::min(a0, q.x0); a1 = std::max(a1, q.x1); } for (int d = 300; d < 511; d++) if (v.Y[d] <= 205) pie = d;      // the car: what it drives over is flattened
    if (brotes_.size() > 12000) for (auto i = brotes_.begin(); i != brotes_.end(); ) i = std::fabs(ahora - i->second.t) > 90 ? brotes_.erase(i) : std::next(i);
    int j = 0; for (auto& s : semillas_[etapa]) { j++; const int vuelta = (int)std::lround(512 / s.paso);
        for (int n = (int)std::floor(k0 / s.paso); n <= (int)std::ceil(k1 / s.paso); n++) for (int lado = -1; lado < 2; lado += 2) { const unsigned m = ((n % vuelta) + vuelta) % vuelta, g = j * 4 + (lado > 0) + etapa * 97;
            const double k = (n + .8 * azar(m, g, 1, 7)) * s.paso, z = std::exp(la + lr * (k + v.suma / 16)); if (z < 7 || z > 900) continue; const double kc = m * s.paso / 5, u = kc - std::floor(kc), uu = u * u * (3 - 2 * u); const unsigned c0 = (unsigned)kc, c1 = (c0 + 1) % 103; const double rodal = azar(c0, g, 2, 7) * (1 - uu) + azar(c1, g, 2, 7) * uu;
            const bool sobra = s.fin < 1 && letrero_.visto && k < letrero_.k && azar(m, g, 9, 7) >= s.fin;
            if (azar(m, g, 3, 7) > s.cuantas * (1 - s.corros + 2 * s.corros * rodal)) continue; const double r = azar(m, g, 4, 7), X = s.x0 + (s.x1 - s.x0) * r * (s.modo ? 1 : r), w = s.ancho * (.75 + .5 * azar(m, g, 5, 7));
            double c = 1e9; for (int i = 0; i < 2; i++) if (v.hay[i] && (v.ctl == 1 || v.ctl == 2 || i == (v.ctl == 3))) { const double q = en(v.cx[i], z); if (c > 1e8 || (lado > 0 ? q > c : q < c)) c = q; } if (c > 1e8) continue;
            const double x = c + lado * X * z / 512, an = w * z / 512, al = an * s.t->ph / s.t->pw, wx = (x - 160) * 512 / z; bool ocupado = sobra; if (!s.modo) for (auto& q : C) if (z > q.z0 && z < q.z1 && wx + w * .4 > q.a && wx - w * .4 < q.b) { ocupado = true; break; }
            // (people and street objects are not in the way: they stand in front of the shops or behind, according to their distance)
            // If it is in the way, it shrinks and does not come out again: that way it does not flicker
            Brote& br = brotes_[g << 16 | m]; const bool nueva = std::fabs(ahora - br.t) > 90; if (nueva) br = {ahora, ocupado ? 0. : 1., false}; br.no |= ocupado; if (br.no) br.v = std::max(0., br.v - std::clamp(ahora - br.t, 0., 6.) / 14); br.t = ahora; if (br.v <= 0 || x + an / 2 < -M || x - an / 2 > 320 + M || al < .4) continue;
            double alto = al * br.v * (s.modo ? std::min(1., (z - 6.5) / 4) : 1); if (z > pie * .72 && x + an / 2 > a0 - 6 && x - an / 2 < a1 + 6) { const double u = std::clamp((z / pie - .72) / .2, 0., 1.); alto *= 1 - .86 * u; }
            if (traza) fprintf(traza, "MATA %ld %d %u %u z %.2f x %.1f an %.1f al %.1f\n", cuadro, etapa, g, m, z, x, an, alto);
            const Tex* t = s.t; bool gira = s.modo == 1 ? lado < 0 : s.modo == 4 ? lado > 0 : s.modo == 2 ? false : azar(m, g, 6, 7) > .5; if (gira && s.modo == 1 && s.m) t = s.m, gira = false; if (!s.f.empty()) { const int k = (int)(ahora / 2 + azar(m, g, 8, 7) * 97) % ((int)s.f.size() + 1); if (k) t = s.f[k - 1]; } matas_.push_back({t, z, x, an, alto, gira, s.modo == 1 || s.modo == 2 || s.modo == 4}); } }
    std::sort(matas_.begin(), matas_.end(), [](const Mata& a, const Mata& b) { return a.z < b.z; });
}
