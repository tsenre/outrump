// SPDX-License-Identifier: GPL-3.0-or-later
// Smooth motion: builds in-between views from two positions computed by the game (which runs at 30 per second).
#pragma once
#include "video.h"
#include <cstdio>
#include <map>
#include <memory>
class Suave {
public:
    void carga(const std::vector<uint8_t>& romSub);        // finds the 32 stripe tables
    void nuevo(const VideoMem& m, long cuadro, const uint16_t* via = nullptr);   // after each frame; via: the road that goes with those drawings
    void vista(double ahora, Vista& v);                    // ahora = time in frames, with decimals
    void avanza(double e, Vista& v); void mezcla(double tSpr, double tRoad, double tScr, Vista& v);
    void cuenta(FILE* f) const;                            // debugging
    int objetos = 0, casados = 0;
private:
    void sigue();                                          // what the game removes as it passes the car goes on until it leaves the screen
    void pega(Vista& v) const;                             // moves them with the road, without stretching
    struct Grupo { int ini, n, x, pie; double s; int alto; double med = 0; int par = -1, con = 0; bool cort = false, fija = false; int sale = 0; double r = 1, vs = 0, falta = 0; bool vel = false, pasa = false, cambio = false; double tope = .62, px = 0, pp = 0, ps = 1; };   // par: its pair in the next step; sale: steps since it began to leave; r: growth per step; vs: speed; falta: what was left to the edge
    struct Paso { std::vector<Trozo> t; std::vector<Grupo> g; Linea l[224]; uint16_t xs[2], ys[2]; };
    void agrupa(Paso& p); void casa(Paso& a, Paso& b); int fase(const Linea* l) const; void carretera(double t, Linea* o) const;
    const uint8_t* franjas = nullptr; std::vector<uint8_t> rom; std::map<uint32_t, int> natural;
    Paso A, B, RA, RB; uint16_t xa[2]{}, ya[2]{}, xb[2]{}, yb[2]{}; std::unique_ptr<VideoMem> m; bool hay = false;
    struct Paseo { uint64_t k; int orden; uint16_t dir; uint8_t banco; bool flip; double cen, paso; int base; long cambio, t0; double periodo, resto; long visto; }; std::vector<Paseo> gente; struct Carga { uint32_t tinta; int hz, x, top; long t0; double periodo, resto; long visto; bool oculta; }; std::vector<Carga> cargas; long quieta = 0; bool pasea = false, parado = false;
    void camina(std::vector<Trozo>& t, long c);             // walking people: shares out each jump between two poses
    long cs = 0, cr = 0, cx = 0; int ds = 2, dr = 2, dx = 2, us = 2, ur = 2; bool corteS = false; int borde = 0;
};
