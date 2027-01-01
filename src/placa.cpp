// SPDX-License-Identifier: GPL-3.0-or-later
#include "placa.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdio>
extern "C" {
#include "m68k.h"
}
static Placa* P;
static inline unsigned g16(const uint8_t* p) { return p[0] << 8 | p[1]; }
static unsigned rb(const uint8_t* p, int n) { return n == 1 ? p[0] : g16(p); }
static void wb(uint8_t* p, unsigned v, int n) { if (n == 1) p[0] = (uint8_t)v; else { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; } }
static unsigned rw(const uint16_t* w, unsigned a, int n) { uint16_t v = w[a >> 1]; return n == 2 ? v : a & 1 ? v & 255 : v >> 8; }
static void ww(uint16_t* w, unsigned a, unsigned v, int n) { uint16_t& r = w[a >> 1]; if (n == 2) r = (uint16_t)v; else if (a & 1) r = (r & 0xff00) | (v & 255); else r = (r & 255) | (v & 255) << 8; }

// Bus of the second processor (the main one sees all of it at 0x200000)
unsigned Placa::bus2(unsigned a, int n) {
    a &= 0xfffff;
    if (a < 0x60000) return rb(&sub[a], n);
    if (a < 0x80000) return rb(&ram2[a & 0x7fff], n);
    if (a < 0x90000) return rw(roadcpu, a & 0xfff, n);
    if (a < 0xa0000) { for (int i = 0; i < 0x800; i++) std::swap(roadcpu[i], vm.road[i]); cambios++; return 0xffff; }
    return 0xffff;
}
void Placa::bus2w(unsigned a, unsigned v, int n) {
    a &= 0xfffff;
    if (posicion > 1 && a == 0x60038 && n == 2 && v == 0 && !cpu) v = posicion - 1;
    if (posicion > 1 && !cpu && n == 2 && v == 0 && (a == 0x60002 || a == 0x60004) && (int)g16(&ram[0xd60]) == (posicion - 1) / 8 * 4 + (posicion - 1) % 8) v = (posicion - 1) % 8;
    if (a < 0x60000) return;
    if (a < 0x80000) wb(&ram2[a & 0x7fff], v, n);
    else if (a < 0x90000) ww(roadcpu, a & 0xfff, v, n);
    else if (a < 0xa0000) vm.roadctl = v & 7;
}
uint8_t Placa::io(unsigned a) {
    switch (a & 0x70) {
    case 0x00: return (a >> 1 & 3) == 2 ? portC : (a >> 1 & 3) == 0 ? pa : 0xff;
    case 0x10: switch (a >> 1 & 3) {
        case 0: return 0xff ^ (in.start ? 8 : 0) ^ (in.moneda ? 0x40 : 0) ^ (in.turbo ? 0x20 : 0) ^ (in.marcha ? 0x10 : 0);
        case 3: return 0xd9; default: return 0xff; }                       // switches: deluxe cabinet without motor
    case 0x30: switch (portC >> 2 & 7) { case 0: return in.volante; case 1: return in.gas; case 2: return in.freno; case 3: return 0x20; default: return 0; }
    }
    return 0xff;
}
void Placa::iow(unsigned a, uint8_t v) {
    if ((a & 0x70) == 0) { int r = a >> 1 & 3; if (r == 0) pa = v; if (r == 2) portC = v;
        if (r == 3 && !(v & 0x80)) { int b = v >> 1 & 7; portC = (portC & ~(1 << b)) | (v & 1) << b; }
        if (!ensayo) son.parado(!(portC & 1)); }
    else if ((a & 0x70) == 0x70) for (int i = 0; i < 0x800; i++) { std::swap(sprcpu[i], vm.spr[i]); if (i < 0x100) std::swap(objcpu[i], vm.obj[i]); }
}
unsigned Placa::lee(unsigned a, int n) {
    a &= 0xffffff;
    if (cpu) return bus2(a, n);
    if (a < 0x60000) return rb(&main[a], n);
    if (a < 0x70000) { if (ajeno.manda && (a == 0x60cbc || a == 0x63f04 || a == 0x60b70)) { const unsigned d = m68k_get_reg(nullptr, M68K_REG_PPC); if (ajeno.fantasma && a == 0x60cbc && d == 0xd1f0) return 0xffff >> (n == 1 ? 8 : 0); if (ajeno.fantasma && a == 0x63f04 && d == 0xd4fa) return 0; if (ajeno.delante && d == 0x108bc) return ajeno.delante > 0 ? 1 : 0x1000; }      // the ghost crashes into nobody
        return rb(&ram[a & 0x7fff], n); }
    switch (a >> 16) {
    case 0x10: return rw(vm.tile, a & 0xffff, n);
    case 0x11: return rw(vm.text, a & 0xfff, n);
    case 0x12: return rw(vm.pal, a & 0x1fff, n);
    case 0x13: return rw(sprcpu, a & 0xfff, n);
    case 0x14: if ((a & 0x70) == 0x70) { iow(a, 0); return 0xffff; } return n == 2 ? 0xff00 | io(a) : a & 1 ? io(a) : 0xff;
    }
    if (a >= 0x200000 && a < 0x300000) return bus2(a, n);
    if (a >= 0xfe0000) return 0xff00 | mapper[a >> 1 & 31];
    raros++; return 0xffff;
}
// Things at the start line (the traffic light on its post, the people) keep their distance in one byte, which wraps at 256: when the race began the light grew 2.3 times while the
// building next to it grew 1.4. In 4:3 it is hardly noticed because it is at the edge. On a wide screen it grows in proportion to the distance, from its size with the car at rest
unsigned Placa::crece(unsigned r, unsigned v) {
    unsigned z = g16(&ram[(r + 0x24) & 0x7ffe]), i = ((r & 0x7fff) - 0x1000) / 0x60; if (i >= 0x3800 / 0x60 || z < 256 || z > 511) return v;
    Reposo& q = reposo[i]; const bool nuevo = !q.z0 || z < q.z || z > q.z + 16u || cuadros > q.cuadro + 8; const unsigned z0 = nuevo ? z : q.z0;
    if (!ensayo) q = {(uint16_t)z0, (uint16_t)z, cuadros};
    return z > z0 && z0 >= 256 ? (z0 - 256) * z / z0 : v;
}
// The distance of the blue car from how far ahead it is on the road. The same sum that the game makes with the speeds (0xc402): each unit of the course is 10.56 % of size
unsigned Placa::zAjena() {
    auto fase = [](int e) { return e / 8 * 4 + e % 8; }; const double yo = g16(ram2 + 6) + g16(ram2 + 8) / 65536.; double d = (fase(ajeno.etapa) - fase(g16(ram2 + 0x38))) * 1424 + ajeno.avance - yo, aj = ajeno.ajuste * .97;
    if (ajeno.hay && std::fabs(d + aj - ajeno.dif) > 6 && std::fabs(ajeno.dif) < 120 && std::fabs(d - ajeno.dif) < 60) aj = ajeno.dif - d;      // on changing stage the count starts from zero, not always at the same place: it must not jump
    d += aj; if (!ensayo) ajeno.dif = d, ajeno.ajuste = aj, ajeno.hay = true;
    return (unsigned)(std::clamp(384 * std::exp(-.10562 * d), 1., 4000.) * 65536);
}
unsigned Placa::xAjena() const { const int w = (int16_t)g16(ram2 + 0x314); const double x = ajeno.x; return (uint16_t)(int16_t)std::lround((x < 0 ? -x - w : -x + w) + ajeno.dx); }
void Placa::escribe(unsigned a, unsigned v, int n) {
    a &= 0xffffff;
    if (cpu) { bus2w(a, v, n); return; }
    if (a < 0x60000) return;
    if (espera && a == 0x60864 && m68k_get_reg(nullptr, M68K_REG_PPC) == 0x1516a) return;
    if (ajeno.manda && a == 0x63ee0 && n == 1) { const unsigned d = m68k_get_reg(nullptr, M68K_REG_PPC); if (d == 0xc458 || d == 0xc462) return; }      // far behind, the machine moves it to the other road
    if (ajeno.manda && a >= 0x63f02 && a < 0x63f32 && g16(ram + 0x80c) == 14) { const unsigned d = m68k_get_reg(nullptr, M68K_REG_PPC);
        if (a == 0x63f31) v &= 0x7f;                              // its owner decides its crashes
        else if (n == 2 && (a == 0x63f02 || a == 0x63f0c)) v = xAjena();
        else if (n == 2 && a == 0x63f26) v = 0;                   // and it does not run off in the curves when it is far away
        else if (n == 2 && a == 0x63f04 && (d == 0xc406 || d == 0xdc58)) { const unsigned z = zAjena(), x = xAjena(); wb(ram + 0x3f04, z >> 16, 2); wb(ram + 0x3f06, z & 0xffff, 2); wb(ram + 0x3f02, x, 2); wb(ram + 0x3f0c, x, 2); wb(ram + 0x3f08, ajeno.vel, 2); if (ajeno.x < 0) ram[0x3ee0] |= 0x40; else ram[0x3ee0] &= ~0x40; return; }
        else if (n == 2 && a == 0x63f06 && (d == 0xc406 || d == 0xdc58)) return; }
    if (posicion > 1 && (a == 0x608b2 || a == 0x608b3) && a + n == 0x608b4 && v == 0) v = (posicion - 1) / 8;                  // and the leg of four stages
    if (posicion > 1 && a == 0x60d60 && n == 2 && v == 0) v = (posicion - 1) / 8 * 4 + (posicion - 1) % 8;                     // the count of stages in a row follows the stage
    if (posicion > 1 && (a == 0x60860 || a == 0x60861) && a + n == 0x60862 && !g16(&ram[0x860]) && v > 0x10 && v < 0x60) v = 0x60;                     // and a full clock (up to 10 is the countdown of the selection screens)
    if (a < 0x70000) { if (n == 1 && margen && proporcion && m68k_get_reg(nullptr, M68K_REG_PPC) == 0x5d46) v = crece(a - 8, v); wb(&ram[a & 0x7fff], v, n); return; }
    switch (a >> 16) {
    case 0x10: ww(vm.tile, a & 0xffff, v, n); return;
    case 0x11: ww(vm.text, a & 0xfff, v, n); return;
    case 0x12: ww(vm.pal, a & 0x1fff, v, n); return;
    case 0x13: ww(sprcpu, a & 0xfff, v, n); if ((a & 15) == 4) { sprcpu[(a & 0xff0) / 2 + 6] = margen ? lado((a & 0xff0) >> 4, v) : 0; objcpu[(a & 0xff0) >> 4] = objeto((a & 0xff0) >> 4); } return;
    case 0x14: iow(a, (uint8_t)v); return;
    }
    if (a >= 0x200000 && a < 0x300000) { bus2w(a, v, n); return; }
    if (a >= 0xfe0000) { int r = a >> 1 & 31; mapper[r] = (uint8_t)v; if (r == 3 && !ensayo) son.orden((uint8_t)v); return; }
    raros++;
}
// The second processor draws the road up to 200 pixels from the centre and parks the other lines right there, on the right. On a wide screen that spot is visible (a loose piece of
// road on the horizon, with its objects): draw it further and park it further away. Only in the instructions: the data stays as it is
static unsigned lejos(unsigned a, unsigned v) {
    switch (a) {
    case 0x154e: case 0x1550: case 0x17ba: case 0x1836: case 0x18c0: return v == 0x3210 ? 0x7000 : v;      // parked, in 1/64 of a pixel
    case 0x15b4: return v == 0x3200 ? 0x3200 + P->margen * 64 : v;
    case 0x15bc: return v == 0xce00 ? 0xce00 - P->margen * 64 : v; }
    return v;
}
static unsigned cod(unsigned a) {                                           // instructions and PC-relative data
    a &= 0xffffff;
    if (!P->cpu && a < 0x40000) return g16(&P->op[P->estado][a]);
    if (P->cpu && P->margen && P->trazaLejos && (a & 0xffe00) >= 0x1400 && a < 0x1900) return lejos(a, P->lee(a, 2));
    return P->lee(a, 2);
}
extern "C" {
unsigned m68k_read_memory_8(unsigned a) { return P->lee(a, 1) & 0xff; }
unsigned m68k_read_memory_16(unsigned a) { return P->lee(a, 2) & 0xffff; }
unsigned m68k_read_memory_32(unsigned a) { unsigned h = P->lee(a, 2) & 0xffff; return h << 16 | (P->lee(a + 2, 2) & 0xffff); }
unsigned m68k_read_immediate_16(unsigned a) { return cod(a); }
unsigned m68k_read_immediate_32(unsigned a) { return cod(a) << 16 | cod(a + 2); }
unsigned m68k_read_pcrelative_8(unsigned a) { unsigned w = cod(a & ~1u); return a & 1 ? w & 255 : w >> 8; }
unsigned m68k_read_pcrelative_16(unsigned a) { return cod(a); }
unsigned m68k_read_pcrelative_32(unsigned a) { return cod(a) << 16 | cod(a + 2); }
void m68k_write_memory_8(unsigned a, unsigned v) { P->escribe(a, v & 255, 1); }
void m68k_write_memory_16(unsigned a, unsigned v) { P->escribe(a, v & 0xffff, 2); }
void m68k_write_memory_32(unsigned a, unsigned v) { P->escribe(a, v >> 16, 2); P->escribe(a + 2, v & 0xffff, 2); }
int placa_int_ack(int) { if (!P->cpu) P->estado = 2; return (int)M68K_INT_ACK_AUTOVECTOR; }
void placa_rte(void) { if (!P->cpu) P->estado = 1; }
void placa_cmpild(unsigned v, int r) { if (!P->cpu && r == 0 && (v & 0xff00ffff) == 0xffff) P->estado = (v >> 16 & 255) == 0x33 ? 3 : 1; }
void placa_reset_sub(void) { if (!P->cpu) P->subReset = true; }
}
void Placa::carga(const Rom& r, const Datos* d) {
    main = r.main; sub = r.sub; for (int i = 0; i < 4; i++) op[i] = r.op[i];
    son.carga(r.z80, r.pcm); vid.load(r.gfx.data(), r.sprites.data(), r.road.data()); avisos.clear();
    if (d) { vid.dibujos(*d, main.data(), avisos); vid.fondos(*d, avisos); son.voces(*d, avisos); vid.grupo(*d, avisos); son.musica(*d, avisos); }
    reset();
}
// The game drops the objects that do not fit in 320 pixels: widen those limits (in the decrypted instructions)
void Placa::ancho(int M) {
    static const struct { int dir; uint16_t orden, valor; int signo; } L[] = {
        {0x05acc, 0x0641, 0x00a0, 1}, {0x05c5a, 0x0641, 0x00a0, 1}, {0x06658, 0x0641, 0x00a0, 1}, {0x06b7e, 0x0641, 0x00a0, 1}, {0x06ccc, 0x0641, 0x00a0, 1},   // when preparing scenery and cars: |x| < 160 + width / 2
        {0x067d0, 0x0c40, 0x00a0, 1}, {0x067d8, 0x0c40, 0xff60, -1}, {0x068fa, 0x0c40, 0x00c0, 1}, {0x06902, 0x0c40, 0xff40, -1},
        {0x1199a, 0x0c41, 0x00c0, -1}, {0x119a2, 0x0c40, 0x0200, 1} };                                                                                      // when handing them to the chip: from 0xc0 to 0x200
    for (auto& l : L) for (auto& o : op) if (g16(&o[l.dir]) == l.orden && g16(&o[l.dir + 2]) == (uint16_t)(l.valor + l.signo * margen)) { uint16_t v = l.valor + l.signo * M; o[l.dir + 2] = v >> 8; o[l.dir + 3] = (uint8_t)v; }
    margen = vm.margen = M; vid.margen(M);
}
// The chip keeps x in 9 bits, so it wraps on the right: look up where the object really is (1 = add 512, 2 = do not add, it is on the left; 0 = unknown, use the rule of the chip)
int Placa::lado(int i, unsigned v) {
    int x = v & 0x1ff; if (x >= 0x140) return 0; unsigned f = 0x4800 + i * 16 + 12, o = (g16(&ram[f]) << 16 | g16(&ram[f + 2])) & 0x7fff; if (o > 0x7fe0) return 0;
    int c = (int16_t)g16(&ram[o + 12]) + 0x160, w = g16(&ram[o + 16]), modo = ram[o + 9] & 3, iz = modo == 1 ? c : modo == 2 ? c - w : c - w / 2;       // left edge
    int a = std::abs(x - iz), b = std::abs(x + 512 - iz); int a2 = std::abs(x - iz - w), b2 = std::abs(x + 512 - iz - w); int d = std::min(a, a2), e = std::min(b, b2); return e < d ? 1 : d < 48 ? 2 : 0;
}
// The mechanics at the start walk through 31 positions and stop, already outside the 4:3 area; on a wide screen they keep walking at the same pace
uint16_t Placa::objeto(int i) {
    unsigned f = 0x4800 + i * 16 + 12, o = g16(&ram[f]) << 16 | g16(&ram[f + 2]); if ((o & 0x1f8000) != 0x60000 || (o &= 0x7fff) > 0x7fa0) return 0;
    unsigned k = g16(&ram[o + 0x2a]), e = 0x28038 + k; if ((k & 15) || k >= 0x4000 || g16(&ram[o + 0x18]) != g16(&main[e]) || g16(&ram[o + 0x1a]) != g16(&main[e + 2])) return 0;
    return (k / 16 + 1) | (o / 0x60 & 7) << 11 | (g16(&ram[o + 10]) != g16(&main[e + 8]) ? 0x4000 : 0) | (ram[o + 0x22] & 0x80 ? 0x8000 : 0);
}
// The mechanics at the start walk 31 places and then stand still, already outside the 4:3 area; in wide screen they keep walking at the same pace
void Placa::peatones() {
    auto pon = [&](unsigned a, uint16_t v) { ram[a] = v >> 8; ram[a + 1] = (uint8_t)v; }; std::vector<std::pair<unsigned, int>> n;
    for (unsigned o = 0x3760 % 0x60; o + 0x60 <= 0x4800; o += 0x60) { unsigned r = g16(&ram[o + 2]) << 16 | g16(&ram[o + 4]); if ((r != 0x58da && r != 0x59a0) || g16(&ram[o + 0x2e]) != 0x7c) continue;
        int k = 0; for (auto& a : andan) if (a.first == o) k = a.second; if (++k > 700) k = 700; n.push_back({o, k}); int p = 31 + k / 8; unsigned T = (g16(&ram[o + 0x30]) << 16 | g16(&ram[o + 0x32])) & 0x3ffff; if (T > 0x3fe00) continue;
        const uint8_t *t = &main[T], *u = t + (27 + (p - 27) % 4) * 8; pon(o + 0x18, g16(u)); pon(o + 0x1a, g16(u + 2)); int x = (int16_t)g16(t + 30 * 8 + 4), d = x - (int16_t)g16(t + 29 * 8 + 4); pon(o + 0x22, (uint16_t)(x + d * (p - 30) + (int16_t)g16(&ram[o + 0x34]))); }
    andan = n;
}
void Placa::reset() {
    P = this; m68k_init(); son.reset(); vm.baile = vm.foto = 0; falta = 0; m68k_set_cpu_type(M68K_CPU_TYPE_68000); estado = 0;
    for (int c = 0; c < 2; c++) { cpu = c; ctx[c].assign(m68k_context_size(), 0); m68k_pulse_reset();
        if (!c) { m68k_set_reg(M68K_REG_SP, g16(&op[0][0]) << 16 | g16(&op[0][2])); m68k_set_reg(M68K_REG_PC, g16(&op[0][4]) << 16 | g16(&op[0][6])); }
        m68k_get_context(ctx[c].data()); }
    subReset = false;
}
void Placa::corre(int c, int ciclos, int irq) {
    P = this; cpu = c; m68k_set_context(ctx[c].data());
    if (c && subReset) { subReset = false; m68k_pulse_reset(); }
    deuda[c] += ciclos;
    // The game writes the colours it takes and releases in two lists, and the interrupt empties them. If it arrives right in the middle of a write, the old list is processed again and
    // a colour still in use is released (grey flags at the start): the interrupt waits for those few instructions
    if (!c && irq && atomico) { auto apunta = [] { unsigned a = m68k_get_reg(0, M68K_REG_PC) & 0xffffff; return (a >= 0x1e0c6 && a <= 0x1e0d4) || (a >= 0x1e0e2 && a <= 0x1e0f0); };
        m68k_set_irq(0); for (int k = 0; k < 12 && apunta(); k++) { deuda[c] -= m68k_execute(1); if (!ensayo) esperas++; } }
    m68k_set_irq(irq); if (deuda[c] > 0) deuda[c] -= m68k_execute(deuda[c]);
    m68k_get_context(ctx[c].data());
}
// The game shows the road that belongs to these drawings two steps later. Run both processors ahead (without sound) until it appears,
// copy it and put everything back where it was: the game never notices
static bool escena(const uint16_t* a, const uint16_t* b) {                    // does the background jump from one time to the next?
    for (int k = 8; k < 10; k++) if (std::abs(((a[k] - b[k] + 256) & 511) - 256) > 40) return true;
    return false;
}
void Placa::tablas(uint16_t* o) const { for (int v = 0; v < 2; v++) { const uint8_t* b = v ? ram2 + 0xc00 : tabAnt; for (int k = 0; k < 6; k++) { const uint8_t* q = b + (k < 2 ? k * 0x400 : 0xc00 + (k - 2) * 0x800); for (int i = 0; i < 512; i++) *o++ = (uint16_t)(q[i * 2] << 8 | q[i * 2 + 1]); } } }
bool Placa::futura(uint16_t* out, int pasos, uint16_t* dib) {       // with dib, it starts one frame earlier: it waits for the next drawings and returns them
    static struct { std::vector<char> c[2]; uint8_t r[0x8000], r2[0x8000], mp[32]; uint16_t sc[0x800], rc[0x800], ob[0x100]; VideoMem v; int d[2], es, cp; uint8_t pc, pa; bool sr; unsigned ca, ra, re; } g;
    for (int k = 0; k < 2; k++) { g.c[k] = ctx[k]; g.d[k] = deuda[k]; } memcpy(g.r, ram, sizeof ram); memcpy(g.r2, ram2, sizeof ram2); memcpy(g.mp, mapper, sizeof mapper); memcpy(g.sc, sprcpu, sizeof sprcpu); memcpy(g.ob, objcpu, sizeof objcpu); memcpy(g.rc, roadcpu, sizeof roadcpu);
    g.v = vm; g.es = estado; g.cp = cpu; g.pc = portC; g.pa = pa; g.sr = subReset; g.ca = cambios; g.ra = raros; g.re = resto;
    const int ciclos = margen ? 191 : 159; static VideoMem w; w = vm; bool ya = !dib; int van = 0; bool fondo = false, otra = false; memcpy(out, vm.road, 0x1000); memcpy(out + 0x800, vm.text + 0x748, 16); memcpy(tabAnt, ram2 + 0xc00, sizeof tabAnt); tablas(out + 0x808); ensayo = true;
    for (int k = 0; k < 262 * (dib ? 7 : 5) && !otra && (van < pasos || !fondo); k++) { int y = (224 + k) % 262, irq = (y == 65 || y == 129 || y == 193) ? 2 : y == 223 ? 4 : 0; for (int t = 0; t < 4; t++) { corre(0, ciclos, irq); corre(1, ciclos, irq == 4 ? 4 : 0); if (cambios != g.ca) { g.ca = cambios; if (ya && van < pasos && vm.roadctl == g.v.roadctl && memcmp(vm.road, out, 0x1000)) { memcpy(out, vm.road, 0x1000); tablas(out + 0x808); van++; } memcpy(tabAnt, ram2 + 0xc00, sizeof tabAnt); } }
        otra = (portC ^ g.pc) & 0x20;                         // the screen changes: do not look further
        if (k % 262 != 261 || fondo || !memcmp(vm.spr, w.spr, sizeof vm.spr)) continue;
        if (!ya) { ya = true; w = vm; memcpy(dib, vm.spr, sizeof vm.spr); memcpy(out, vm.road, 0x1000); tablas(out + 0x808); memcpy(out + 0x800, vm.text + 0x748, 16); }
        else { fondo = true; memcpy(out + 0x800, vm.text + 0x748, 16); } }   // the background is one step behind that road
    ensayo = false;
    if (otra || !ya || memcmp(vm.text + 0x740, w.text + 0x740, 16) || escena(vm.text + 0x740, w.text + 0x740) || escena(w.text + 0x740, out + 0x800 - 8)) {   // another scene: nothing to bring forward
        memcpy(out, w.road, 0x1000); memcpy(out + 0x800, w.text + 0x748, 16); }
    for (int k = 0; k < 2; k++) { ctx[k] = g.c[k]; deuda[k] = g.d[k]; } memcpy(ram, g.r, sizeof ram); memcpy(ram2, g.r2, sizeof ram2); memcpy(mapper, g.mp, sizeof mapper); memcpy(sprcpu, g.sc, sizeof sprcpu); memcpy(objcpu, g.ob, sizeof objcpu); memcpy(roadcpu, g.rc, sizeof roadcpu);
    vm = g.v; estado = g.es; cpu = g.cp; portC = g.pc; pa = g.pa; subReset = g.sr; raros = g.ra; resto = g.re; return ya;
}
void Placa::prepara() { if (!toca) return; toca = false; previa.resize(CAMINO + 0x800); hayPrevia = futura(previa.data(), 2, &previa[CAMINO]); }
const uint16_t* Placa::camino() {
    toca = false;
    if (via.empty()) { via.assign(vm.road, vm.road + 0x800); via.insert(via.end(), vm.text + 0x748, vm.text + 0x750); via.resize(CAMINO); dibAnt.assign(vm.spr, vm.spr + 0x800); }
    bool otra = escena(vm.text + 0x740, fonAnt); memcpy(fonAnt, vm.text + 0x740, sizeof fonAnt);
    if (memcmp(dibAnt.data(), vm.spr, sizeof vm.spr)) { memcpy(dibAnt.data(), vm.spr, sizeof vm.spr); quietos = 0;
        if (hayPrevia && !memcmp(previa.data() + CAMINO, vm.spr, sizeof vm.spr)) std::copy(previa.begin(), previa.begin() + CAMINO, via.begin()); else { futura(via.data()); directas++; } hayPrevia = false; }
    else if (++quietos > 3 || otra) { memcpy(via.data(), vm.road, sizeof vm.road); memcpy(&via[0x800], vm.text + 0x748, 16); memcpy(tabAnt, ram2 + 0xc00, sizeof tabAnt); tablas(&via[0x808]); }
    else if (quietos == 1) { toca = true; if (!aparte) prepara(); }
    return via.data();
}
void Placa::cuadro(const Mandos& m) {                                       // starts at line 224
    in = m; son.sal.clear(); if (m.ancho) ancho(margen == 0 ? 53 : margen == 53 ? 126 : 0);
    if (margen && andar) peatones(); const int ciclos = margen ? 191 : 159;                                  // with more objects in view, 20 % more speed so it does not slow down
    for (int k = 0; k < 262; k++) { int y = (224 + k) % 262;
        int irq = (y == 65 || y == 129 || y == 193) ? 2 : y == 223 ? 4 : 0;
        for (int t = 0; t < 4; t++) { corre(0, ciclos, irq); corre(1, ciclos, irq == 4 ? 4 : 0); ++resto; if (!sordo) son.corre(63 + (resto % 20 < 11)); }
    }
    // The backgrounds use two sets of pages (odd and even stages) and a new game only loads the first one: starting at an even stage left the horizon empty
    if (posicion > 1 && !(posicion & 1) && (vm.text[0x740] & 0xff) == 0x54) { bool vacio = true; for (int i = 0; i < 0x2000 && vacio; i++) vacio = !(vm.tile[0x2000 + i] & 0x1fff); for (int i = 0; i < 0x1800 && vacio; i++) vacio = !(vm.tile[0x5800 + i] & 0x1fff);
        if (vacio) { memcpy(vm.tile + 0x2000, vm.tile, 0x4000); memcpy(vm.tile + 0x5800, vm.tile + 0x4000, 0x3000); } }
    cuadros++; vm.reloj = cuadros; const int f = ram2[0x38] << 8 | ram2[0x39]; vm.etapa = f < 32 && f % 8 < 4 ? f / 8 * 4 + f % 8 + 1 : 0; son.etapa = vm.etapa;
    // The party at the end: from the moment the band shows up at the Los Angeles finish line until the CONGRATULATIONS picture goes away (there is half a second without the band between them)
    if (vm.etapa == 16 || vm.baile) { static std::vector<Trozo> q; bool hay = false; lista(vm.spr, q, vm.obj); for (auto& t : q) hay |= musico(t) > 0; if (hay) { if (!vm.baile) { vm.pierde = ram[0xb77] == 2 || ram[0xb77] == 4 || ram[0xb72] == 0xff; son.fiesta(true, vm.pierde); vm.compas = 60.06 * 60 / son.ritmo; vm.baile = 1; } falta = 0; }
        if (vm.baile) { vm.baile++; vm.foto = fotofinal(vm) ? vm.foto + 1 : 0; if (!hay && ++falta > 90) { vm.baile = vm.foto = 0; son.fiesta(false); } } }
    // 0xb77 says what the girl will do at the start line: 1 = comes back to you, 2 = leaves with the rival (the game says nothing), 3 = loves you. It is cleared when the scene begins, and she stands up one second later
    if (chica == 2 && !ram[0xb77] && vm.etapa % 4 == 1) adios = 60;
    chica = ram[0xb77]; if (adios && !--adios) son.dice(25);
    // The BYE BYE sign at the end of the game (the game says nothing): two pictures of bank 3 and their small copies. It starts tiny and takes 80 frames to grow: with the wait, "bye bye" is heard when it is already big
    { bool hay = false; for (int i = 0; i + 8 <= 0x800 && !(vm.spr[i] & 0x8000) && !hay; i += 8) hay = !(vm.spr[i] & 0x5000) && (vm.spr[i] >> 9 & 3) == 3 && vm.spr[i + 1] >= 0xc7e5 && vm.spr[i + 1] < 0xccf2;
        if (hay && !letrero) despide = 74; if (despide && !--despide) son.dice(27); letrero = hay ? 120 : std::max(0, letrero - 1); }
    // Entering St. Louis, an F-47 overtakes the car (Fondo::delante) and then shows up in the background
    // Entering the Grand Canyon, the saucer from Area 51 does it (Fondo::platillo), once the name of the stage is gone
    // In Washington, Marine One (Fondo::marineOne), as soon as the last cloud of the storm is gone
    if (vm.etapa != 2) tormenta = 0; else if (!vm.vuelo && vid.enEtapa(vm, 2)) { bool hay = false; for (int i = 0; i + 8 <= 0x800 && !(vm.spr[i] & 0x8000) && !hay; i += 8) hay = !(vm.spr[i] & 0x5000) && (vm.spr[i] >> 9 & 3) == 1 && vm.spr[i + 1] >= 0x9c79 && vm.spr[i + 1] < 0xae32; if (hay) tormenta = 1; else if (tormenta && ++tormenta > 15) vm.vuelo = 1; }
    if (vm.etapa == 2) { if (vm.vuelo && ++vm.vuelo == 5) son.dice(26); }
    else if ((vm.etapa != 6 && vm.etapa != 15) || (!vid.enEtapa(vm, vm.etapa) && ++lejos > 90)) vm.vuelo = 0; else if (vm.vuelo || vid.enEtapa(vm, vm.etapa)) { if (vid.enEtapa(vm, vm.etapa)) lejos = 0; if (++vm.vuelo == (vm.etapa == 6 ? 40 : 165)) son.dice(26); }
}
