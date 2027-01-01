// SPDX-License-Identifier: GPL-3.0-or-later
// The Out Run board running Turbo OutRun: two 68000 at 10 MHz, video and controls; the sound is in sonido.cpp.
#pragma once
#include "video.h"
#include "sonido.h"
#include <string>
#include "rom.h"
class Datos;
struct Mandos { uint8_t volante = 0x80, gas = 0, freno = 0; bool moneda = false, start = false, turbo = false, marcha = false, ancho = false; };   // wheel, gas, brake, coin, start, turbo, gear; ancho: next aspect ratio (4:3, 16:9, 21:9)
class Placa {
public:
    void carga(const Rom& r, const Datos* d = nullptr);                          // d: what OUTRUMP adds (without it, the original game)
    void reset();
    void cuadro(const Mandos& m);           // runs 1/60 s
    void pinta(uint32_t* out) { vid.render(vm, out); if (!(portC & 0x20)) for (int i = 0; i < vid.W * 224; i++) out[i] = 0xff000000; }
    std::string avisos;                    // problems with our own drawings
    Video vid; VideoMem vm{};
    std::vector<uint8_t> main, sub, op[4]; uint8_t ram[0x8000]{}, ram2[0x8000]{};
    uint16_t sprcpu[0x800]{}, roadcpu[0x800]{}, objcpu[0x100]{};
    int estado = 0,  // decryption state: 0 reset, 1 normal (11), 2 interrupt, 3 setup (33)
         cpu = 0; uint8_t portC = 0, pa = 0, mapper[32]{}; Sonido son; Mandos in;
    bool subReset = true; long cuadros = 0; unsigned raros = 0;
    std::vector<char> ctx[2];
    unsigned lee(unsigned a, int n); void escribe(unsigned a, unsigned v, int n);   // n = 1 or 2 bytes
    unsigned bus2(unsigned a, int n); void bus2w(unsigned a, unsigned v, int n);
    int lado(int i, unsigned v); uint16_t objeto(int i); unsigned crece(unsigned r, unsigned v); struct Reposo { uint16_t z0 = 0, z = 0; long cuadro = 0; } reposo[0x3800 / 0x60 + 1];
    uint8_t io(unsigned a); void iow(unsigned a, uint8_t v);
    void corre(int c, int ciclos, int irq);
    bool andar = true; std::vector<std::pair<unsigned, int>> andan; void peatones();   // those who stopped outside the 4:3 area keep walking until they leave
    void ancho(int margen);                 // wide screen: extra pixels on each side (0 = original); the game itself places more objects
    static constexpr int CAMINO = 0x808 + 2 * 6 * 512;      // what camino() returns: the road, the position of the background and the road tables of the second processor (two moments: centre of 0, centre of 1 and four of heights)
    void tablas(uint16_t* out) const; uint8_t tabAnt[0x2c00]{};
    const uint16_t* camino();               // the road that belongs to the current drawings: the game shows it two steps later; the last 8 words are the background position
    bool futura(uint16_t* out, int pasos = 2, uint16_t* dib = nullptr); bool ensayo = false, sordo = false; int chica = 0, adios = 0, letrero = 0, despide = 0, tormenta = 0, falta = 0, lejos = 0; unsigned cambios = 0; unsigned esperas = 0; bool atomico = true; bool trazaLejos = true; bool proporcion = true; std::vector<uint16_t> via, dibAnt, previa; bool hayPrevia = false; int directas = 0; bool toca = false, aparte = false;   // aparte: the caller runs prepara() in its spare time
    void prepara();                         // computes the road of the next drawings in advance
    uint16_t fonAnt[16]{}; int quietos = 0;
    int margen = 0;
    int posicion = 0;                       // stage to start at (0 = normal)
    int deuda[2]{}; unsigned resto = 0;
    // The blue car driven from outside (a saved run or another player, in rival.cpp): instead of what the machine decides, its record (0x3ee0) gets the place it is told
    struct Ajeno { bool manda = false, fantasma = false; int etapa = 0, vel = 0, delante = 0; double avance = 0, x = 0, dx = 0, dif = 0, ajuste = 0; bool hay = false; } ajeno;      // etapa: ram2[0x38]; delante: who crosses the checkpoint first (1 the other, -1 me, 0 let the game see); dif: how far ahead it is
    bool espera = false; unsigned zAjena(); unsigned xAjena() const;      // espera: the start does not run until the other one is there
};
