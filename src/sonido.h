// SPDX-License-Identifier: GPL-3.0-or-later
// Sound of the Out Run board: Z80 at 4 MHz, YM2151 (FM) and Sega PCM (16 voices). Output at 62,500 Hz.
#pragma once
#include <cstdint>
#include <cstdio>
#include <vector>
#include <deque>
#include <map>
#include <string>
class Datos;
std::vector<float> leeWav(const std::vector<uint8_t>& b, const std::string& nombre, std::string& aviso);      // a 16-bit WAV file, to mono and 62,500 Hz
class YM2151 {
public:
    static constexpr double FREC = 62500;
    YM2151(); void reset(); void dir(uint8_t r) { reg = r; } void escribe(uint8_t v); uint8_t estado() const { return st; }
    void muestra(int& l, int& r);
private:
    struct Op { uint32_t fase = 0, paso = 0; int att = 0x3ff, et = 3; bool key = false; int dt1 = 0, mul = 0, tl = 0, ks = 0, ar = 0, am = 0, d1r = 0, dt2 = 0, d2r = 0, d1l = 0, rr = 0; } op[32];
    struct Ch { int rl = 0, fb = 0, con = 0, kc = 0, kf = 0, pms = 0, ams = 0, f0 = 0, f1 = 0; } ch[8];
    uint8_t reg = 0, st = 0, modo = 0, lfrq = 0, onda = 0, ruido = 0; int amd = 0, pmd = 0, ta = 0, tb = 0, ca = 0, cb = 0; uint32_t eg = 0, sub = 0, lfo = 0, lfsr = 1; int cr = 0;
    int lam = 0, lpm = 0;
    void tecla(int n, bool on); uint32_t pasoDe(const Ch& c, const Op& o, int dpm) const; void envolvente(Op& o, int kcode); int vol(const Op& o, uint32_t fase, int am) const;
};
class SegaPCM {
public:
    std::vector<uint8_t> rom; uint8_t ram[0x100]; uint8_t bajo[16]; unsigned calla = 0, fuera = 0, tapa = 0;      // tapa: those not heard while the music of the ending plays; fuera: channels that never sound; calla: channels that go on, but are not heard
    void reset(); void muestra(int& l, int& r);              // at 31,250 Hz
};
class Z80 {
public:
    struct Bus { virtual uint8_t lee(uint16_t) = 0; virtual void escribe(uint16_t, uint8_t) = 0; virtual uint8_t entra(uint8_t) = 0; virtual void sale(uint8_t, uint8_t) = 0; } *b = nullptr;
    void reset(); int paso();                                 // runs one instruction and returns its cycles
    bool nmi = false; uint16_t pc = 0;
private:
    bool nmiAntes = false, halt = false, iff1 = false, iff2 = false; uint8_t a = 0, f = 0, i = 0, r = 0, im = 0; uint8_t rg[8]{}; uint16_t sp = 0, ix = 0, iy = 0; uint8_t a2 = 0, f2 = 0, alt[8]{};
    int cic = 0; uint16_t* xy = nullptr;
    uint8_t n8(); uint16_t n16(); uint16_t par(int); void par(int, uint16_t); uint16_t hl(); uint16_t dirm(); uint8_t lr(int, uint16_t); void er(int, uint8_t, uint16_t);
    void push(uint16_t); uint16_t pop(); void alu(int, uint8_t); uint8_t inc8(uint8_t); uint8_t dec8(uint8_t); bool cond(int); uint8_t rot(int, uint8_t); void cb(); void ed(); void instr(uint8_t);
};
class Sonido : Z80::Bus {
public:
    void carga(std::vector<uint8_t> z, std::vector<uint8_t> pcm); void reset();
    void orden(uint8_t v) { latch = v; cpu.nmi = true; }
    void parado(bool p) { if (p && !quieto) { cpu.reset(); ym.reset(); } quieto = p; }
    void corre(int ciclos);                                   // Z80 cycles; leaves the samples in "sal"
    std::vector<int16_t> sal;                                 // stereo, 62,500 Hz
    // Our own voices: 07.wav (a 16-bit WAV file, as long as needed) plays whole in place of voice 7 of the game; 04-e12.wav, only on stage 12
    int voces(const Datos& d, std::string& aviso); bool propias = true; int etapa = 0; void soloMusica(bool s) { pcm.fuera = s ? 0xff80 : 0; propias = !s; } void dice(int k);      // dice: a voice that the game does not have (25 = chica.wav, when she leaves with the rival; 26 = vuelo.wav, whatever overtakes the car; 27 = gameover.wav, with the BYE BYE sign)
    // The music of the ending: ending.wav (or ending-126.wav: 126 beats per minute) if the player adds it; otherwise disco.wav, at 120
    bool musica(const Datos& d, std::string& aviso); void fiesta(bool si, bool triste = false) { if (si) { vaf_ = tf_ = 0; bajaf_ = 1; triste_ = triste; } enfiesta_ = si; } double ritmo = 120;
    std::vector<uint32_t> traza; bool trazar = false; double gfm = .30, gpcm = .70;   // mix levels
private:
    Z80 cpu; YM2151 ym; SegaPCM pcm; std::vector<uint8_t> rom; uint8_t ram[0x800]{}; uint8_t latch = 0; bool quieto = false; int deuda = 0, cm = 0, fasep = 0, pl = 0, pr = 0, al = 0, ar = 0;
    std::vector<float> final_; double vaf_ = 0, tf_ = 0, bajaf_ = 0; bool enfiesta_ = false, triste_ = false;       // triste: the rival wins and the record player slows down
    std::map<int, std::vector<float>> larga_; const std::vector<float>* suena_ = nullptr; size_t van_ = 0; double fuerza_ = 0; int cual_ = -1; void voz(int canal);
    uint8_t lee(uint16_t) override; void escribe(uint16_t, uint8_t) override; uint8_t entra(uint8_t) override; void sale(uint8_t, uint8_t) override;
};
