// SPDX-License-Identifier: GPL-3.0-or-later
#include "suave.h"
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
static double mez(double a, double b, double t) { return a + (b - a) * t; }
void Suave::carga(const std::vector<uint8_t>& r) {
    rom = r; franjas = nullptr;                             // 32 tables of 512 words; row 0..1 holds 00xx and the last one 0Exx/0Fxx
    static const int BASE = 0x109ee; auto w = [&](int o) { return rom[o] << 8 | rom[o + 1]; };
    if ((int)rom.size() < BASE + 32 * 0x400) return;
    for (int k = 0; k < 32; k++) { int o = BASE + k * 0x400; if ((w(o) >> 8) > 1 || (w(o + 1022) >> 8) < 0xc || (w(o + 1022) >> 8) > 0xf) return; }
    franjas = &rom[BASE];
}
static double medio(const Trozo& t) { return t.xd * std::abs(t.pitch) * 4 * 32768. / t.hz; }   // from the edge to the centre of the drawing
// The game moves the mechanics in jumps: a new pose and a sudden step every 10 frames. Here they advance steadily, measured by their centre
void Suave::camina(std::vector<Trozo>& t, long c) {
    pasea = false; static double ritmo = 8; struct F { Trozo* q; uint64_t k; int orden; double cen; int base; int de = -1; }; std::vector<F> v; std::map<uint64_t, int> n;
    for (auto& q : t) if (q.alto >= 24 && q.alto < 100 && std::abs(q.pitch) > 1 && std::abs(q.pitch) < 16 && !q.franja) { uint64_t k = (uint64_t)q.tinta << 32 | (uint64_t)(uint16_t)(q.hz >> 6) << 16 | (uint16_t)(q.vz >> 6); v.push_back({&q, k, n[k]++, q.x + medio(q), q.top + q.alto}); }
    gente.erase(std::remove_if(gente.begin(), gente.end(), [&](const Paseo& a) { return c - a.visto > 4; }), gente.end());
    // who is who: first those that have not moved; then, by where they should be and their order in the row
    std::vector<bool> ya(gente.size(), false); struct P { double d; int i, j; }; std::vector<P> l;
    for (int i = 0; i < (int)v.size(); i++) for (int j = 0; j < (int)gente.size(); j++) { const F& f = v[i]; const Paseo& a = gente[j]; if (f.k != a.k || (f.q->flip == (f.q->xd > 0)) != a.flip || std::abs(f.base - a.base) > 4) continue; double m = f.cen - a.cen; bool igual = f.q->dir == a.dir && f.q->banco == a.banco;
        if (igual && std::fabs(m) < 1) l.push_back({std::fabs(m) - 100 + std::abs(f.orden - a.orden), i, j}); else if (std::fabs(m) <= 26) l.push_back({std::fabs(m - a.paso) + 8 * std::abs(f.orden - a.orden), i, j}); }
    std::sort(l.begin(), l.end(), [](const P& p, const P& q) { return p.d < q.d; }); for (auto& p : l) if (v[p.i].de < 0 && !ya[p.j]) { v[p.i].de = p.j; ya[p.j] = true; }
    for (auto& f : v) { Trozo& q = *f.q; if (f.de < 0) { gente.push_back({f.k, f.orden, q.dir, q.banco, q.flip == (q.xd > 0), f.cen, 0, f.base, c, c, 10, 0, c}); continue; }
        Paseo& a = gente[f.de]; auto resto = [&] { return a.resto * std::max(0., 1 - (c - a.t0) / a.periodo); };
        if (a.dir != q.dir || a.banco != q.banco) { double d = c - a.cambio; if (c - quieta >= 8 && d >= 5 && std::fabs(f.cen - a.cen) >= 4) { a.resto = a.cen + resto() - f.cen; a.t0 = c; a.periodo = d <= 14 ? d : ritmo; if (d <= 14) ritmo = d; a.paso = f.cen - a.cen; } a.cambio = c; a.dir = q.dir; a.banco = q.banco; }
        a.cen = f.cen; a.base = f.base; a.orden = f.orden; a.visto = c; double o = resto(); if (std::fabs(o) > .01) { q.x += (int)std::lround(o); pasea = true; } }
    // What they carry (a wheel, an engine) changes place together with their pose: keep it attached to them
    cargas.erase(std::remove_if(cargas.begin(), cargas.end(), [&](const Carga& a) { return c - a.visto > 4; }), cargas.end());
    bool quita = false; for (auto& q : t) if (q.alto >= 12 && q.alto < 34 && std::abs(q.pitch) > 1 && std::abs(q.pitch) < 16 && !q.franja) { Carga* a = nullptr; for (auto& g : cargas) if (g.visto < c && g.tinta == q.tinta && g.hz == q.hz && std::abs(g.top - q.top) < 12 && std::abs(g.x - q.x) <= 24 && (!a || std::abs(g.x - q.x) < std::abs(a->x - q.x))) a = &g;
        const double b0 = q.x, b1 = q.x + 2 * medio(q); const bool fuera = std::max(b0, b1) <= 0 || std::min(b0, b1) >= 320;
        if (!a) { bool lejos = false; for (auto& g : cargas) lejos |= g.visto < c && g.tinta == q.tinta && g.hz == q.hz && std::abs(g.x - q.x) > 100; cargas.push_back({q.tinta, q.hz, q.x, q.top, c, 1, 0, c, fuera && lejos}); if (fuera && lejos) { q.alto = 0; quita = true; } continue; }   // already fitted: the game parks it at once outside the 4:3 area
        if (a->oculta) { a->oculta = fuera; a->visto = c; a->x = q.x; a->top = q.top; if (fuera) { q.alto = 0; quita = true; } continue; }
        if (a->x != q.x) { const Paseo* p = nullptr; double cen = q.x + medio(q); a->resto = 0; for (auto& g : gente) if (g.t0 == c && g.visto == c && std::fabs(g.cen - cen) < 24 && q.top > g.base - 60 && q.top + q.alto <= g.base + 4 && (!p || std::fabs(g.cen - cen) < std::fabs(p->cen - cen))) p = &g; if (p) { a->t0 = c; a->periodo = p->periodo; a->resto = p->resto; } }
        a->x = q.x; a->top = q.top; a->visto = c; double o = a->resto * std::max(0., 1 - (c - a->t0) / a->periodo); if (std::fabs(o) > .01) { q.x += (int)std::lround(o); pasea = true; } }
    if (quita) t.erase(std::remove_if(t.begin(), t.end(), [](const Trozo& q) { return q.alto == 0; }), t.end());
}
void Suave::agrupa(Paso& p) {
    p.g.clear(); auto persona = [](const Trozo& t) { return t.alto >= 24 && t.alto < 100 && std::abs(t.pitch) > 1 && std::abs(t.pitch) < 16; };
    for (int i = 0; i < (int)p.t.size(); i++) { const Trozo& t = p.t[i];
        uint32_t cl = t.banco << 16 | t.dir; int nat = (int)std::lround(t.alto * t.vz / 512.); bool cort = t.top <= 0 && t.yd > 0;
        if (!cort) { int& n = natural[cl]; if (nat > n) n = nat; }
        if (!p.g.empty()) { Grupo& g = p.g.back(); const Trozo& a = p.t[g.ini]; if (a.x == t.x && a.cp == t.cp && a.hz == t.hz && a.xd == t.xd && a.yd == t.yd && a.flip == t.flip && t.top < p.t[i - 1].top) { g.n++; continue; } }
        Grupo g{i, 1, t.x, t.yd > 0 ? t.top + t.alto : t.top, 0, t.alto}; g.fija = t.franja; double h = t.alto;
        if (cort) { auto it = natural.upper_bound(cl);           // clipped at the top: it starts a few rows further down inside the same drawing
            for (int w = std::max(1, std::abs(t.pitch)), q = 0; q < 60 && it != natural.begin(); q++) { --it; int d = cl - it->first; if (d > w * 256) break; if (d % w == 0 && d / w < it->second / 64) h = std::max(h, it->second * 512. / t.vz); } }
        g.med = medio(t); g.s = h < 1 ? 1 : h; g.cort = cort; g.con = (int)p.g.size();
        if (!p.g.empty()) { const Grupo& q = p.g.back(); const Trozo& a = p.t[q.ini]; if (a.cp == t.cp && a.hz == t.hz && a.yd == t.yd && t.hz != 32768 && (std::abs(a.top - t.top) < 2 || std::abs(q.pie - g.pie) < 2) && !(parado && persona(a) && persona(t))) g.con = q.con; }   // halves of the same object
        p.g.push_back(g); }
}
// Pairs up the objects of two steps, keeping the order of the list (far to near)
// Wheels and brake lights are animated by changing two or three of the 16 colours: it is still the same car
static bool parecido(const Trozo& a, const Trozo& b) { if (a.tinta == b.tinta) return true; if ((a.cp ^ b.cp) & 0x7000) return false; int d = 0; for (int i = 0; i < 16; i++) d += a.col[i] != b.col[i]; return d <= 4; }
static int alto(const Linea* l) { int y = 223; while (y >= 0 && !(l[y].d0 & 0x800)) y--; return y + 1; }
void Suave::pega(Vista& v) const {
    bool hayF = false; for (auto& t : v.spr) hayF |= t.franja > 0; if (!hayF) return;
    static std::vector<Trozo> o; o.clear(); int hv = alto(v.road);
    for (auto& t : v.spr) { if (!t.franja) { o.push_back(t); continue; }
        const Linea* l = t.franja == 1 ? A.l : B.l; int hc = alto(l); if (hc >= 220 || hv >= 220 || std::abs(hc - hv) > 40) { o.push_back(t); continue; }
        double pie = t.yd > 0 ? t.top + t.alto - 1 : t.top, u = std::max(0., (pie - hc) / (223. - hc)), y = pie + (hv - hc) + u * (hc - hv); int yo = std::clamp((int)std::lround(pie), hc, 223), yn = std::clamp((int)std::lround(y), hv, 223);
        int d = ((v.road[yn].h0 - l[yo].h0 + 0x400) & 0x7ff) - 0x400; Trozo q = t; if (std::abs(d) < 60) q.x -= d; int e = (int)std::floor(y - pie); q.top += e; o.push_back(q); if (y - pie - e > .05) { q.top++; o.push_back(q); } }   // between two lines: fill both, so no gaps are left
    v.spr = o;
}
void Suave::casa(Paso& a, Paso& b) {
    int n = a.g.size(), k = b.g.size();
    // Still objects at the roadside all grow at the same rate: one that goes at a different pace from its equal neighbours was mistaken for the next one
    struct Ritmo { bool hay = false; double s = 0, x = 0, p = 0; }; std::vector<Ritmo> R(n);
    for (int i = 0; i < n; i++) { const Grupo& g = a.g[i]; const Trozo& s = a.t[g.ini]; std::vector<std::pair<double, int>> l;
        for (int q = 0; q < n; q++) { const Grupo& o = a.g[q]; const Trozo& t = a.t[o.ini]; if (o.vel && t.tinta == s.tinta && !o.cort && std::fabs(std::log(o.s / g.s)) < .45) l.push_back({o.s / o.ps, q}); }
        if (l.size() < 5) continue; std::sort(l.begin(), l.end()); double m = l[l.size() / 2].first; int bien = 0; for (auto& e : l) bien += std::fabs(e.first / m - 1) < .08; if (bien * 3 < (int)l.size() * 2 || m < 1.04) continue;
        if (g.vel && std::fabs(g.s / g.ps / m - 1) < .1 + 1.2 / g.s) { double es = g.s * m, f = std::fabs(g.s - g.ps) > .02 * g.s ? std::clamp((es - g.s) / (g.s - g.ps), 0., 3.) : 1; R[i] = {true, es, g.x + (g.x - g.px) * f, g.pie + (g.pie - g.pp) * f}; continue; } int mj = -1; double cerca = 1e9;
        for (auto& e : l) { const Grupo& o = a.g[e.second]; if (e.second == i || std::fabs(e.first / m - 1) >= .08 || (o.x < 160) != (g.x < 160)) continue; double d = std::fabs(std::log(o.s / g.s)) + std::fabs(double(o.x - g.x)) / 400; if (d < cerca) { cerca = d; mj = e.second; } }
        if (mj < 0) continue; const Grupo& o = a.g[mj]; double es = g.s * m, f = (es - g.s) / (o.s - o.ps); R[i] = {true, es, g.x + (o.x - o.px) * f, g.pie + (o.pie - o.pp) * f}; }
    auto vale = [&](int i, int j) -> float {
        const Grupo &g = a.g[i], &h = b.g[j]; if (g.fija || h.fija || g.sale) return -1; const Trozo &s = a.t[g.ini], &t = b.t[h.ini]; float v = -1;
        if (s.hz == 32768 && t.hz == 32768 && std::abs(s.pitch) == 1 && s.alto > 40 && std::abs(h.x - g.x) > 8) return -1;   // selection frames: they jump from place to place, they do not slide
        bool color = parecido(s, t); if ((color || s.cp == t.cp) && s.xd == t.xd && s.yd == t.yd && s.flip == t.flip) {
            double ex = g.x, ep = g.pie, es = g.s;                        // where it is expected, when its movement is already known
            if (R[i].hay) { es = R[i].s; ex = R[i].x; ep = R[i].p; }
            else if (g.vel) { double q = 2 / g.s - 1 / g.ps; if (q > .15 / g.s) { es = 1 / q; double f = std::fabs(g.s - g.ps) > .02 * g.s ? (es - g.s) / (g.s - g.ps) : 1; f = std::clamp(f, 0., 3.); ex = g.x + (g.x - g.px) * f; ep = g.pie + (g.pie - g.pp) * f; } }
            double r = h.s / g.s, lr = std::fabs(std::log(h.s / es)), tam = std::max(8., std::max(es, h.s)), d = std::hypot(h.x - ex, (h.pie - ep) * 1.5) / tam;
            double tol = 1.5 / std::max(4., std::min(es, h.s));           // the very small ones jump from pixel to pixel
            double c = 110 * std::max(0., lr - tol) + 60 * std::max(0., d - .1) + (r < .9 - tol ? 25 : 0) + (color ? 0 : 10);
            if (r > .45 && r < 2.6 && c < 95) v = 100 - (float)c; }
        return v; };
    // First whole objects (a tree is two drawings) and, inside each one, its pieces: that way the halves never go with different trees
    struct Con { int de, n; }; auto cons = [](const Paso& p) { std::vector<Con> c; for (int i = 0; i < (int)p.g.size(); i++) if (!i || p.g[i].con != p.g[i - 1].con) c.push_back({i, 1}); else c.back().n++; return c; };
    std::vector<Con> ca = cons(a), cb = cons(b); int nn = ca.size(), kk = cb.size(); std::vector<float> M((nn + 1) * (kk + 1), 0.f); std::vector<uint8_t> D((nn + 1) * (kk + 1), 0); auto I = [&](int i, int j) { return i * (kk + 1) + j; };
    auto dentro = [&](const Con& x, const Con& y, std::vector<std::pair<int, int>>* pares) -> float {      // pieces in order
        static std::vector<float> m; int w = y.n + 1; m.assign((x.n + 1) * w, 0.f); std::vector<float> val(x.n * y.n);
        for (int i = x.n - 1; i >= 0; i--) for (int j = y.n - 1; j >= 0; j--) { float v = vale(x.de + i, y.de + j); val[i * y.n + j] = v; m[i * w + j] = std::max({m[(i + 1) * w + j], m[i * w + j + 1], v > 0 ? v + 15 + m[(i + 1) * w + j + 1] : -1.f}); }
        if (pares) for (int i = 0, j = 0; i < x.n && j < y.n; ) { float v = val[i * y.n + j]; if (v > 0 && m[i * w + j] == v + 15 + m[(i + 1) * w + j + 1]) { pares->push_back({x.de + i, y.de + j}); i++; j++; } else if (m[i * w + j] == m[(i + 1) * w + j]) i++; else j++; }
        return m[0] > 0 ? m[0] - 15 : -1; };
    for (int i = nn - 1; i >= 0; i--) for (int j = kk - 1; j >= 0; j--) {
        float v = dentro(ca[i], cb[j], nullptr);
        float x = M[I(i + 1, j)], y = M[I(i, j + 1)], z = v > 0 ? v + M[I(i + 1, j + 1)] : -1;
        if (z >= x && z >= y) { M[I(i, j)] = z; D[I(i, j)] = 3; } else if (x >= y) { M[I(i, j)] = x; D[I(i, j)] = 1; } else { M[I(i, j)] = y; D[I(i, j)] = 2; } }
    auto une = [&](int i, int j) { Grupo &g = a.g[i], &h = b.g[j]; g.par = j; h.vel = true; h.px = g.x; h.pp = g.pie; h.ps = g.s; casados++; }; casados = 0; objetos = 0; for (auto& g : a.g) objetos += !g.fija && !g.sale;
    for (int i = 0, j = 0; i < nn && j < kk; ) { int d = D[I(i, j)]; if (d == 3) { std::vector<std::pair<int, int>> l; dentro(ca[i], cb[j], &l); for (auto& q : l) une(q.first, q.second); i++; j++; } else if (d == 1) i++; else j++; }
    // Those left alone because the order has changed (a car overtaking, a sign): by likeness
    { std::vector<bool> ya(k, false); for (auto& g : a.g) if (g.par >= 0) ya[g.par] = true; struct P { float v; int i, j; }; std::vector<P> l; for (int i = 0; i < n; i++) if (a.g[i].par < 0) for (int j = 0; j < k; j++) if (!ya[j]) { float v = vale(i, j); if (v > 45) l.push_back({v, i, j}); }
      std::sort(l.begin(), l.end(), [](const P& p, const P& q) { return p.v > q.v; }); for (auto& p : l) if (a.g[p.i].par < 0 && !ya[p.j]) { une(p.i, p.j); ya[p.j] = true; } }
    // Two trees at the same distance were one block: if they now take different paths, each one goes its own way
    for (int i = 0; i < n; ) { int c0 = a.g[i].con, f = i; while (f < n && a.g[f].con == c0) f++; int ini = i, dest = -1; for (int q = i; q < f; q++) { int d = a.g[q].par >= 0 ? b.g[a.g[q].par].con : -1; if (d >= 0) { if (dest >= 0 && d != dest) ini = q; dest = d; } a.g[q].con = ini; } i = f; }
    // Of those that disappear, which ones have we passed? Only those that move away from the horizon as much as they grow; a flame grows without moving
    int hz = 0; { const Linea* l = RB.l; int y = 223; while (y >= 0 && !(l[y].d0 & 0x800)) y--; hz = y + 1; }
    std::vector<bool> usado(k, false); for (auto& g : a.g) if (g.par >= 0) usado[g.par] = true;
    for (auto& g : a.g) { g.pasa = g.cambio = false; if (g.par >= 0 || !g.vel || g.sale || g.s <= g.ps * 1.02) continue;
        double cr = std::log(g.s / g.ps), d0 = std::hypot(g.px - 160, g.pp - hz), d1 = std::hypot(g.x - 160, g.pie - hz); g.pasa = d0 > 1 && d1 > 1 && std::log(d1 / d0) > .5 * cr;
        for (int j = 0; j < k; j++) if (!usado[j]) { const Grupo& h = b.g[j]; double r = h.s / g.s; if (r > .6 && r < 1.7 && std::hypot(h.x - g.x, h.pie - g.pie) < (parecido(a.t[g.ini], b.t[h.ini]) && a.t[g.ini].xd == b.t[h.ini].xd ? .6 : .25) * std::max(g.s, h.s)) { g.pasa = false; g.cambio = true; break; } }
}
    // Things at the same distance (a bridge and what is on it, the pieces of a tunnel) leave together, as a single block
    auto H = [&](const Grupo& g) { return (int)a.t[g.ini].hz; }; std::map<int, std::vector<Grupo*>> van; for (auto& g : a.g) if (g.par < 0 && !g.fija && !g.sale && H(g) != 32768) van[H(g)].push_back(&g);
    for (auto& [z, v] : van) { const Grupo* L = nullptr; bool cambia = false, vel = false; double f = 0, vx = 0, vy = 0; for (auto* g : v) { cambia |= g->cambio; vel |= g->vel; if (g->pasa && (!L || g->s - (g->cort ? 1000 : 0) > L->s - (L->cort ? 1000 : 0))) L = g; }
        if (!cambia && L) { f = L->ps / L->s; vx = (L->px - f * L->x) / (1 - f); vy = (L->pp - f * L->pie) / (1 - f); }
        else if (!cambia && !vel && std::all_of(v.begin(), v.end(), [&](Grupo* q) { return q->pie < hz; })) {                         // just seen: it moves like the next one of the same kind
            const Grupo* g = v[0]; for (auto* q : v) if (q->s > g->s) g = q; const Grupo *n = nullptr, *m2 = nullptr; for (auto& q : a.g) if (q.par >= 0 && a.t[q.ini].cp == a.t[g->ini].cp && H(q) != 32768 && !q.cort && !b.g[q.par].cort && b.g[q.par].s > q.s * 1.02 && q.s >= 12 && (!n || std::fabs(q.s - g->s) < std::fabs(n->s - g->s))) { n = &q; m2 = &b.g[q.par]; }
            if (n && g->s >= 30) { double f2 = n->s / m2->s; vx = (n->x - f2 * m2->x) / (1 - f2); vy = (n->pie - f2 * m2->pie) / (1 - f2); f = 1 / (1 + (1 / n->s - 1 / m2->s) * g->s); if (std::fabs(vx - 160) > 200 || std::fabs(vy - hz) > 60 || f < .6) f = 0; } }
        bool alto = false; for (auto* g : v) alto |= g->pie < hz; for (auto* g : v) { g->pasa = f > 0; g->tope = alto ? .25 : .62; if (f > 0) { g->ps = g->s * f; g->px = vx + (g->x - vx) * f; g->pp = vy + (g->pie - vy) * f; } } }
}
int Suave::fase(const Linea* l) const {                      // which of the 32 tables is in use
    if (!franjas) return -1; int mejor = -1, me = 9999;
    for (int k = 0; k < 32; k++) { int e = 0, n = 0; for (int y = 0; y < 224; y++) if (!(l[y].d0 & 0x800)) { int o = k * 0x400 + (l[y].d0 & 0x1ff) * 2; n++; e += (franjas[o] << 8 | franjas[o + 1]) != l[y].c0; } if (n < 4) return -1; if (e < me) { me = e; mejor = k; } }
    return me == 0 ? mejor : -1;
}
// The game rotates between several equal palettes: two drawings have the same colour when their 16 colours match
static uint32_t tinte(const VideoMem& m, uint16_t cp) { uint32_t h = 2166136261u ^ (cp & 0x7000); for (int i = 0; i < 16; i++) h = (h ^ m.pal[0x800 | (cp & 0x7f0) | i]) * 16777619u; return h; }
void Suave::nuevo(const VideoMem& real, long c, const uint16_t* via) {
    static VideoMem n; n = real; borde = real.margen; if (via) { memcpy(n.road, via, sizeof n.road); memcpy(n.text + 0x748, via + 0x800, 16); }
    static std::vector<Trozo> t; static Linea l[224]; lista(n.spr, t, n.obj); lineas(n.road, l); for (auto& q : t) { q.tinta = tinte(n, q.cp); memcpy(q.col, n.pal + (0x800 | (q.cp & 0x7f0)), sizeof q.col); }
    bool dib = false;
    if (!hay) { m = std::make_unique<VideoMem>(n); B.t = t; agrupa(B); A = B; memcpy(RB.l, l, sizeof l); RA = RB; for (int k = 0; k < 2; k++) { xa[k] = xb[k] = n.text[0x74c + k]; ya[k] = yb[k] = n.text[0x748 + k]; } hay = true; return; }
    if (memcmp(m->road, n.road, sizeof n.road)) quieta = c;
    if (memcmp(m->spr, n.spr, sizeof n.spr) || (pasea && c - cs >= 2)) { dib = true; parado = c - quieta >= 8; camina(t, c); A = std::move(B); B = Paso(); B.t = t; agrupa(B); for (auto& g : A.g) g.par = -1; casa(A, B); corteS = objetos > 8 && casados * 3 < objetos; if (!corteS) sigue();
        // If the road came one frame early, the drawings are late: they are already one frame ahead, so go on from there
        long ini = cr > cs && cr - cs >= ds && c > cr && !corteS ? c - 1 : c; int d = std::clamp<long>(ini - cs, 1, 4); ds = std::max(1, std::min(d, us)); us = d; cs = ini; }
    if (memcmp(m->road, n.road, sizeof n.road)) { RA = RB; memcpy(RB.l, l, sizeof l); int d = std::clamp<long>(c - cr, 1, 4); dr = std::max(1, std::min(d, ur)); ur = d; cr = c; }
    if (dib) memcpy(B.l, RB.l, sizeof B.l);                  // the road that belongs to these drawings
    bool mueve = false; for (int k = 0; k < 2; k++) mueve |= n.text[0x74c + k] != xb[k] || n.text[0x748 + k] != yb[k];
    if (mueve || c - cx >= 4) { for (int k = 0; k < 2; k++) { xa[k] = xb[k]; ya[k] = yb[k]; xb[k] = n.text[0x74c + k]; yb[k] = n.text[0x748 + k]; } if (mueve) cx = c; }
    *m = n;
}
void Suave::carretera(double t, Linea* o) const {
    const Linea *a = RA.l, *b = RB.l; const Linea* cerca = t < .5 ? a : b;
    auto hor = [](const Linea* l, int s) { int y = 223; while (y >= 0 && !((s ? l[y].d1 : l[y].d0) & 0x800)) y--; return y + 1; };
    int fa = fase(a), fb = fase(b), f = -1; if (fa >= 0 && fb >= 0) { int d = (fb - fa) & 31; if (d > 26) d -= 32; f = (int)std::floor(fa + d * t + .5) & 31; }
    for (int s = 0; s < 2; s++) { int ha = hor(a, s), hb = hor(b, s); bool ok = ha < 220 && hb < 220 && std::abs(ha - hb) < 60; int h = (int)std::lround(mez(ha, hb, t));
        for (int y = 0; y < 224; y++) { const Linea *la = a + y, *lb = b + y; auto D = [&](const Linea* l) { return s ? l->d1 : l->d0; }; auto X = [&](const Linea* l) { return s ? l->h1 : l->h0; }; auto C = [&](const Linea* l) { return s ? l->c1 : l->c0; };
            uint16_t d = D(cerca + y), x = X(cerca + y), c = C(cerca + y);
            if (ok) { if (y < h) { const Linea* q = cerca + std::max(0, (cerca == a ? ha : hb) - (h - y)); d = D(q); if (!(d & 0x800)) d = D(cerca + y); x = X(q); c = C(q); }
                else { double u = double(y - h) / (223 - h); double qa = ha + u * (223 - ha), qb = hb + u * (223 - hb); int ia = (int)qa, ib = (int)qb, ja = std::min(ia + 1, 223), jb = std::min(ib + 1, 223);
                    if (!((D(a + ia) | D(b + ib) | D(a + ja) | D(b + jb)) & 0x800)) {
                        auto dx = [](int p, int q) { return ((q - p + 0x400) & 0x7ff) - 0x400; };
                        double i1 = mez(D(a + ia) & 0x1ff, D(a + ja) & 0x1ff, qa - ia), i2 = mez(D(b + ib) & 0x1ff, D(b + jb) & 0x1ff, qb - ib); int i = std::clamp((int)std::lround(mez(i1, i2, t)), 0, 511);
                        double x1 = X(a + ia) + dx(X(a + ia), X(a + ja)) * (qa - ia), x2 = X(b + ib) + dx(X(b + ib), X(b + jb)) * (qb - ib); double e = std::remainder(x2 - x1, 2048.);
                        d = (cerca == a ? D(a + ia) : D(b + ib)); d = (d & ~0x1ff) | i; if (std::fabs(e) < 500) x = (uint16_t)((long)std::lround(x1 + e * t) & 0xfff); else x = X(cerca == a ? a + ia : b + ib);
                        if (f >= 0) c = franjas[f * 0x400 + i * 2] << 8 | franjas[f * 0x400 + i * 2 + 1]; else c = C(cerca == a ? a + ia : b + ib); }
                    else { (void)la; (void)lb; } } }
            (s ? o[y].d1 : o[y].d0) = d; (s ? o[y].h1 : o[y].h0) = x; (s ? o[y].c1 : o[y].c0) = c; } }
}
// Takes a piece to its place: (rx, ref) becomes (x, p) and everything is scaled k times
static void coloca(Trozo& t, double k, int rx, int ref, double x, double p) { bool quieto = std::fabs(k - 1) < 1e-6;
    double a = t.yd > 0 ? t.top : t.top + 1, b = t.yd > 0 ? t.top + t.alto : t.top + 1 - t.alto; 
                int na = (int)std::lround(p + (a - ref) * k), nb = (int)std::lround(p + (b - ref) * k); t.x = (int)std::lround(x + (t.x - rx) * k);
                if (quieto) t.top += (int)std::lround(p - ref); else { t.alto = std::max(1, std::abs(nb - na)); t.top = t.yd > 0 ? na : na - 1; t.vz = std::max(64 * 64 / 4, (int)std::lround(t.vz / k)); t.hz = std::max(64 * 64 / 4, (int)std::lround(t.hz / k)); } }
// When the game removes an object it is already behind the camera: let it leave by its side, speeding up and growing as it was, in four steps at most
void Suave::sigue() {
    struct N { int pos; Grupo g; std::vector<Trozo> t; int de; }; std::vector<N> l; int pos = 0; static const double PARTE[4] = {.1, .2, .3, .4};
    struct Salida { const Grupo* L = nullptr; double x0 = 1e9, x1 = -1e9, k = 1, x = 0, p = 0, r = 1, vs = 0, falta = 0; bool va = false; }; std::map<int, Salida> S;   // all the pieces of an object move together
    int hz = alto(RB.l);
    for (auto& g : A.g) if (g.par < 0 && !g.fija) { Salida& o = S[g.con]; if (!o.L || g.s - (g.cort ? 1000 : 0) > o.L->s - (o.L->cort ? 1000 : 0)) o.L = &g; o.x0 = std::min({o.x0, (double)g.x, g.x + 2 * g.med}); o.x1 = std::max({o.x1, (double)g.x, g.x + 2 * g.med}); }
    for (auto& [c, o] : S) { const Grupo& g = *o.L; double lado = o.x0 + o.x1 > 320 ? 1 : -1;
        // only what passes right beside the car, on one side
        if (g.sale ? g.sale >= 4 : !g.pasa || g.ps >= g.s || g.pie < 200 || g.s < 40 || (o.x0 < 170 && o.x1 > 150) || std::fabs(g.x - 160) < std::fabs(g.px - 160) + 2) continue;
        o.r = g.sale ? g.r : std::clamp(g.s / g.ps, 1.03, 1.25); o.vs = (g.sale ? g.vs : std::fabs(g.x - g.px)) * o.r; o.falta = g.sale ? g.falta : lado > 0 ? 320 + borde - o.x0 : o.x1 + borde; if (o.falta <= 0) continue;
        double dentro = lado > 0 ? o.x0 : o.x1, mueve = std::max(o.vs, o.falta * PARTE[g.sale]);
        o.k = o.r; o.x = dentro + lado * mueve + (g.x - dentro) * o.k; o.p = hz < 200 ? hz + (g.pie - hz) * o.k : g.pie; o.va = true; }
    for (int i = 0; i < (int)A.g.size(); i++) { Grupo& g = A.g[i]; if (g.par >= 0) { pos = std::max(pos, g.par + 1); continue; } if (g.fija) continue; const Salida& o = S[g.con]; if (!o.va) continue;
        N n{pos, g, {}, i}; bool ve = false;
        for (int z = 0; z < g.n; z++) { Trozo t = A.t[g.ini + z]; double a = t.x, b = t.x + 2 * medio(t); if (a > b) std::swap(a, b); ve |= b > -borde && a < 320 + borde && (t.yd > 0 ? t.top < 224 && t.top + t.alto > 0 : t.top >= 0 && t.top - t.alto < 224); coloca(t, o.k, o.L->x, o.L->pie, o.x, o.p); n.t.push_back(t); }   // the last step already ends outside
        if (!ve) continue; Grupo& h = n.g; h.sale = o.L->sale + 1; h.r = o.r; h.vs = o.vs; h.falta = o.falta; h.px = g.x; h.pp = g.pie; h.ps = g.s; h.s = g.s * o.k; h.x = (int)std::lround(o.x + (g.x - o.L->x) * o.k); h.pie = (int)std::lround(o.p + (g.pie - o.L->pie) * o.k); h.alto = n.t[0].alto; h.med = medio(n.t[0]); h.vel = true; h.pasa = h.cambio = false; h.par = -1; l.push_back(n); }
    if (l.empty()) return;
    Paso C; memcpy(C.l, B.l, sizeof C.l); std::vector<int> nuevo(B.g.size() + 1, 0); size_t k = 0; std::map<int, int> con;
    for (int j = 0; j <= (int)B.g.size(); j++) {
        for (; k < l.size() && l[k].pos <= j; k++) { Grupo h = l[k].g; int c = A.g[l[k].de].con; if (!con.count(c)) con[c] = (int)C.g.size(); h.con = con[c]; h.ini = (int)C.t.size(); for (auto& t : l[k].t) C.t.push_back(t); l[k].pos = -1 - (int)C.g.size(); C.g.push_back(h); }
        if (j == (int)B.g.size()) break; nuevo[j] = (int)C.g.size(); Grupo h = B.g[j]; int ini = h.ini; h.ini = (int)C.t.size(); for (int z = 0; z < h.n; z++) C.t.push_back(B.t[ini + z]); C.g.push_back(h); if (h.con <= j) C.g.back().con = nuevo[h.con]; }
    for (auto& g : A.g) if (g.par >= 0) g.par = nuevo[g.par]; for (auto& n : l) { A.g[n.de].par = -1 - n.pos; A.g[n.de].pasa = false; }
    B.t = std::move(C.t); B.g = std::move(C.g);
}
void Suave::mezcla(double ts, double tr, double tx, Vista& v) {
    v.m = m.get(); v.spr.clear();
    if (ts >= 1 || corteS) v.spr = B.t;
    else {                                                   // walk A and B together to keep who covers whom
        // small things without a pair move up and down with the horizon, so they do not show below what is in front of them
        int hA = alto(A.l), hB = alto(B.l); double hv = mez(hA, hB, ts); bool sube = hA < 200 && hB < 200 && std::abs(hA - hB) < 40;
        auto lejos = [&](const Grupo& g, const Trozo& t, int h) { return sube && g.s < 30 && t.hz != 32768 && g.pie >= h - 3 ? (int)std::floor((hv - h) * (223. - std::max(g.pie, h)) / (223 - h) + .5) : 0; };
        size_t j = 0; auto soloB = [&](size_t fin) { for (; j < fin; j++) { bool usado = false; for (auto& g : A.g) if (g.par == (int)j) usado = true; if (!usado && ts >= .5) for (int q = 0; q < B.g[j].n; q++) { v.spr.push_back(B.t[B.g[j].ini + q]); v.spr.back().top += lejos(B.g[j], v.spr.back(), hB); } } };
        std::vector<int> tamB(B.g.size(), 0), tamA(A.g.size(), 0); std::vector<bool> conB(B.g.size(), false); for (auto& h : B.g) tamB[h.con]++; for (auto& g : A.g) tamA[g.con]++;
        for (auto& g : A.g) if (g.par >= 0 && tamA[g.con] > 1 && tamA[g.con] >= tamB[B.g[g.par].con]) conB[B.g[g.par].con] = true;
        auto soloB2 = [&](size_t fin) { size_t j0 = j; for (size_t q = j0; q < fin; q++) if (conB[B.g[q].con]) { soloB(q); j = std::max(j, q + 1); } soloB(fin); };
        int cAnt = -1; double k = 1, s = 1, x = 0, p = 0; const Grupo* L = nullptr; bool ver = false;
        for (const Grupo& g : A.g) {
            if (g.par >= 0) { soloB2(g.par); j = std::max(j, (size_t)g.par + 1); }
            if (g.con != cAnt) { cAnt = g.con; L = nullptr; double mj = -1;     // the half that is recognised best leads
                for (size_t q = &g - A.g.data(); q < A.g.size() && A.g[q].con == g.con; q++) { const Grupo& c = A.g[q]; double n = c.par >= 0 ? 1000 + c.alto - (c.cort ? 400 : 0) - (B.g[c.par].cort ? 400 : 0) : c.vel ? c.alto : 0; if (n > mj) { mj = n; L = &c; } }
                ver = true; const Grupo& l = *L;
                if (l.par >= 0) { const Grupo& h = B.g[l.par]; s = 1 / mez(1 / l.s, 1 / h.s, ts); double w = std::fabs(h.s - l.s) > .02 * l.s ? (s - l.s) / (h.s - l.s) : ts; x = mez(l.x, h.x, w); p = mez(l.pie, h.pie, w);
                    if (sube && l.pie >= hA - 3 && h.pie >= hB - 3 && A.t[l.ini].hz != 32768) p = hv + mez(l.pie - hA, h.pie - hB, w);   // on crests the horizon moves up or down as a whole; what grows is the distance to it
                    const Trozo &ta = A.t[l.ini], &tb = B.t[h.ini]; if (l.n == 1 && h.n == 1 && ta.hz == tb.hz && ta.vz == tb.vz && ta.dir != tb.dir) { s = l.s; x = mez(l.x + l.med, h.x + h.med, ts) - l.med; p = mez(l.pie, h.pie, ts); } }   // another pose: by the centre and without distortion
                else if (l.pasa) { double q = 1 / l.s + (1 / l.s - 1 / l.ps) * ts; if (q < l.tope / l.s) ver = false; else { s = 1 / q; double w = (s - l.s) / (l.s - l.ps); x = l.x + (l.x - l.px) * w; p = l.pie + (l.pie - l.pp) * w; } }  // already gone: it follows its path
                else { ver = ts < .5; s = l.s; x = l.x; p = l.pie + lejos(l, A.t[l.ini], hA); }
                k = s / l.s; }
            if (!ver) continue; int rx = L->x, ref = L->pie;
            for (int q = 0; q < g.n; q++) { Trozo t = A.t[g.ini + q]; if (t.franja) t.franja = 1; if (g.par >= 0) t.cp = B.t[B.g[g.par].ini].cp; else if (tinte(*m, t.cp) != t.tinta) for (auto& o : B.t) if (o.tinta == t.tinta) { t.cp = o.cp; break; } coloca(t, k, rx, ref, x, p);
                v.spr.push_back(t); } }
        soloB2(B.g.size()); }
    if (tr >= 1) memcpy(v.road, RB.l, sizeof v.road); else carretera(tr, v.road);
    for (int k = 0; k < 2; k++) { auto f = [&](int a, int b, int mod) { if ((a | b) & 0x8000) return b; int d = ((b - a + mod / 2) & (mod - 1)) - mod / 2; return std::abs(d) > 40 || tx >= 1 ? b : (a + (int)std::lround(d * tx)) & (mod - 1); }; v.xs[k] = f(xa[k], xb[k], 0x400); v.ys[k] = f(ya[k], yb[k], 0x200); }
}
void Suave::cuenta(FILE* f) const { for (int k = 0; k < 2; k++) for (auto& g : (k ? B : A).g) { const Trozo& t = (k ? B : A).t[g.ini]; if (g.s < (getenv("TODO") ? 0 : 30)) continue; fprintf(f, "%c%d par%d con%d x%d pie%d s%.0f cp%d dir%x hz%d vz%d top%d yd%d n%d cort%d pasa%d vel%d ps%.0f px%.0f pp%.0f cambio%d p%d\n", k ? 'B' : 'A', int(&g - &(k ? B : A).g[0]), g.par, g.con, g.x, g.pie, g.s, t.cp, t.dir, t.hz, t.vz, t.top, t.yd, g.n, g.cort, g.pasa, g.vel, g.ps, g.px, g.pp, g.cambio, t.pitch); } }
void Suave::vista(double ah, Vista& v) { v.ahora = ah; auto t = [&](long c, int d) { return std::clamp((ah - c) / d, 0., 1.); }; mezcla(t(cs, ds), t(cr, dr), t(cx, 2), v);
    if (cr > cs && cr - cs >= ds && !corteS) avanza(std::clamp(ah - cr, 0., 1.) / ds, v); pega(v); }
// The road has already advanced and the drawings have not arrived yet: they keep their path for a moment
void Suave::avanza(double e, Vista& v) {
    int hz = 223; while (hz >= 0 && !(RB.l[hz].d0 & 0x800)) hz--; hz++;
    v.spr.clear(); for (size_t i = 0; i < B.g.size(); ) { size_t f = i; const Grupo* L = nullptr; while (f < B.g.size() && B.g[f].con == B.g[i].con) { const Grupo& g = B.g[f++]; if (!g.vel || g.cort || (L && g.s <= L->s)) continue;
            double cr = std::log(g.s / g.ps), y0 = g.pp - hz, y1 = g.pie - hz;      // only what moves down (or up) as much as it grows: a flame grows without moving
            if (y0 * y1 > 0 ? std::fabs(std::log(y1 / y0) - cr) < .5 * std::fabs(cr) + .05 + 2 / std::fabs(y0) : std::fabs(y1 - y0) < 6 && std::fabs(cr) < .3) L = &g; }
        double k = 1, x = 0, p = 0; if (L) { k = std::pow(L->s / L->ps, e); if (k < .75 || k > 1.4) { L = nullptr; k = 1; } else { double w = std::fabs(L->s - L->ps) > .02 * L->s ? (k - 1) * L->s / (L->s - L->ps) : e; x = L->x + (L->x - L->px) * w; p = L->pie + (L->pie - L->pp) * w; } }
        for (; i < f; i++) for (int q = 0; q < B.g[i].n; q++) { Trozo t = B.t[B.g[i].ini + q]; if (L) coloca(t, k, L->x, L->pie, x, p); v.spr.push_back(t); } } }
