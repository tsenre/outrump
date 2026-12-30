// SPDX-License-Identifier: GPL-3.0-or-later
#include "sonido.h"
#include "datos.h"
#include <cmath>
#include <cstring>
#include <cstdio>
#include <algorithm>
// ---------------------------------------------------------------- YM2151
static int SEN[256], EXPO[256]; static uint32_t PASO[768];
static const uint8_t DT[32][4] = {{0,0,1,2},{0,0,1,2},{0,0,1,2},{0,0,1,2},{0,1,2,2},{0,1,2,3},{0,1,2,3},{0,1,2,3},{0,1,2,4},{0,1,3,4},{0,1,3,4},{0,1,3,5},{0,2,4,5},{0,2,4,6},{0,2,4,6},{0,2,5,7},
 {0,2,5,8},{0,3,6,8},{0,3,6,9},{0,3,7,10},{0,4,8,11},{0,4,8,12},{0,4,9,13},{0,5,10,14},{0,5,11,16},{0,6,12,17},{0,6,13,19},{0,7,14,20},{0,8,16,22},{0,8,16,22},{0,8,16,22},{0,8,16,22}};
static const uint32_t INC[64] = {0,0,0x10101010,0x10101010,0x10101010,0x10101010,0x11101110,0x11101110,
#define B 0x10101010,0x10111010,0x11101110,0x11111110
 B,B,B,B,B,B,B,B,B,B,
#undef B
 0x11111111,0x21112111,0x21212121,0x22212221,0x22222222,0x42224222,0x42424242,0x44424442,0x44444444,0x84448444,0x84848484,0x88848884,0x88888888,0x88888888,0x88888888,0x88888888};
YM2151::YM2151() {
    for (int i = 0; i < 256; i++) { SEN[i] = (int)std::lround(-std::log2(std::sin((i + .5) * 3.14159265358979 / 512)) * 256); EXPO[i] = (int)std::lround(std::pow(2., -(i + 1) / 256.) * 2048) << 2; }
    for (int i = 0; i < 768; i++) PASO[i] = (uint32_t)(440. * std::pow(2., (i - 512) / 768.) * 1048576. / (3579545. / 64) * 16);  // with 4 extra bits
    reset();
}
void YM2151::reset() { for (auto& o : op) o = Op(); for (auto& c : ch) c = Ch(); reg = st = modo = lfrq = onda = ruido = 0; amd = pmd = ta = tb = ca = cb = 0; eg = sub = lfo = 0; lfsr = 1; }
void YM2151::tecla(int n, bool on) { Op& o = op[n]; if (on && !o.key) { o.key = true; o.fase = 0; o.et = 0;
        int kc = ch[n & 7].kc >> 2, r = o.ar ? std::min(63, o.ar * 2 + (kc >> (3 - o.ks))) : 0; if (r >= 62) o.att = 0; }
    else if (!on && o.key) { o.key = false; if (o.et < 3) o.et = 3; } }
void YM2151::escribe(uint8_t v) {
    uint8_t r = reg; Op& o = op[r & 31]; Ch& c = ch[r & 7];
    switch (r >> 5) {
    case 0: switch (r) {
        case 0x08: { static const int m[4] = {0, 16, 8, 24}; for (int k = 0; k < 4; k++) tecla((v & 7) + m[k], v >> (3 + k) & 1); } break;
        case 0x0f: ruido = v; break; case 0x10: ta = (ta & 3) | v << 2; break; case 0x11: ta = (ta & ~3) | (v & 3); break; case 0x12: tb = v; break;
        case 0x14: if (v & 0x10) st &= ~1; if (v & 0x20) st &= ~2; if ((v & 1) && !(modo & 1)) ca = 1024 - ta; if ((v & 2) && !(modo & 2)) cb = 16 * (256 - tb); modo = v; break;
        case 0x18: lfrq = v; break; case 0x19: (v & 0x80 ? pmd : amd) = v & 0x7f; break; case 0x1b: onda = v & 3; break; } break;
    case 1: switch (r >> 3 & 3) { case 0: c.rl = v >> 6; c.fb = v >> 3 & 7; c.con = v & 7; break; case 1: c.kc = v & 0x7f; break; case 2: c.kf = v >> 2; break; case 3: c.pms = v >> 4 & 7; c.ams = v & 3; } break;
    case 2: o.dt1 = v >> 4 & 7; o.mul = v & 15; break; case 3: o.tl = v & 0x7f; break; case 4: o.ks = v >> 6; o.ar = v & 31; break;
    case 5: o.am = v >> 7; o.d1r = v & 31; break; case 6: o.dt2 = v >> 6; o.d2r = v & 31; break; case 7: o.d1l = v >> 4; o.rr = v & 15; break;
    }
}
uint32_t YM2151::pasoDe(const Ch& c, const Op& o, int dpm) const {
    static const int D2[4] = {0, 384, 500, 608}; int n = c.kc & 15; n -= n >> 2;                    // removes the gaps in the note table
    int k = (c.kc >> 4) * 768 + n * 64 + c.kf + D2[o.dt2] + dpm; if (k < 0) k = 0; if (k > 6143) k = 6143;
    uint32_t p = PASO[k % 768]; int oc = k / 768; p = oc >= 4 ? p << (oc - 4) : p >> (4 - oc); p >>= 4;
    int d = DT[c.kc >> 2 & 31][o.dt1 & 3]; p = (p + (o.dt1 & 4 ? -d : d)) & 0x1ffff; return o.mul ? p * o.mul : p >> 1;
}
void YM2151::envolvente(Op& o, int kc) {
    if (o.et == 0 && o.att == 0) o.et = 1;
    int sl = o.d1l == 15 ? 31 << 5 : o.d1l << 5; if (o.et == 1 && o.att >= sl) o.et = 2;
    int b = o.et == 0 ? o.ar * 2 : o.et == 1 ? o.d1r * 2 : o.et == 2 ? o.d2r * 2 : o.rr * 4 + 2; if (!b) return;
    int r = b + (kc >> (3 - o.ks)); if (r > 63) r = 63; int s = r >> 2; uint32_t e = eg << s; if (e & 0x7ff) return;
    int n = INC[r] >> (4 * (e >> (s <= 11 ? 11 : s) & 7)) & 15;
    if (o.et == 0) { if (r < 62) o.att += (~o.att * n) >> 4; } else { o.att += n; if (o.att > 0x3ff) o.att = 0x3ff; }
}
int YM2151::vol(const Op& o, uint32_t f, int am) const {
    int a = o.att + (o.tl << 3) + (o.am ? am : 0); if (a > 0x3ff) a = 0x3ff; f &= 0x3ff;
    int s = SEN[(f & 0x100 ? ~f : f) & 0xff] + (a << 2); int v = (s >> 8) > 15 ? 0 : EXPO[s & 0xff] >> (s >> 8); return f & 0x200 ? -v : v;
}
void YM2151::muestra(int& L, int& R) {
    if (modo & 1) { if (--ca <= 0) { ca = 1024 - ta; if (modo & 4) st |= 1; if (modo & 0x80) for (int n = 0; n < 32; n++) { tecla(n, false); tecla(n, true); } } }
    if (modo & 2) { if (--cb <= 0) { cb = 16 * (256 - tb); if (modo & 8) st |= 2; } }
    for (int k = 0; k < 2; k++) if (cr++ >= ((ruido & 31) ^ 31)) { cr = 0; lfsr = lfsr << 1 | (((lfsr >> 16 ^ lfsr >> 13) & 1) ^ 1); }
    if (modo & 0) lfo = 0; lfo = (lfo + ((0x10u | (lfrq & 15)) << (lfrq >> 4))) & 0x3fffffff; int p = lfo >> 22, am, pm;
    switch (onda) { case 0: am = p ^ 255; pm = (int8_t)p; break; case 1: am = p < 128 ? 255 : 0; pm = (int8_t)(am ^ 0x80); break;
        case 2: am = p & 128 ? (p << 1) & 255 : (~p << 1) & 255; pm = (int8_t)(p & 64 ? am : ~am); break; default: am = lfsr >> 1 & 255; pm = (int8_t)am; }
    lam = am * amd >> 7; lpm = pm * pmd >> 7;
    bool e = ++sub == 3; if (e) { sub = 0; eg++; } L = R = 0;
    for (int n = 0; n < 8; n++) { Ch& c = ch[n]; Op *o1 = &op[n], *o3 = &op[n + 8], *o2 = &op[n + 16], *o4 = &op[n + 24]; int kc = c.kc >> 2;
        int dp = c.pms ? (c.pms < 6 ? lpm >> (6 - c.pms) : lpm * (1 << (c.pms - 5))) : 0, a = c.ams ? lam << (c.ams - 1) : 0;
        for (Op* o : {o1, o2, o3, o4}) { if (e) envolvente(*o, kc); o->fase += pasoDe(c, *o, dp); }
        int fb = c.fb ? (c.f0 + c.f1) >> (10 - c.fb) : 0; int v1 = c.f1; c.f0 = c.f1; c.f1 = vol(*o1, (o1->fase >> 10) + fb, a);
        auto V = [&](Op* o, int m) { return vol(*o, (o->fase >> 10) + (m >> 1), a); }; int s = 0, v2, v3;
        auto V4 = [&](int m) { if (n == 7 && (ruido & 0x80)) { int t = o4->att + (o4->tl << 3) + (o4->am ? a : 0); if (t > 0x3ff) t = 0x3ff; t = (t ^ 0x3ff) << 1; return lfsr & 1 ? -t : t; } return V(o4, m); };
        switch (c.con) {
        case 0: v2 = V(o2, v1); v3 = V(o3, v2); s = V4(v3); break;
        case 1: v2 = V(o2, 0); v3 = V(o3, v1 + v2); s = V4(v3); break;
        case 2: v2 = V(o2, 0); v3 = V(o3, v2); s = V4(v1 + v3); break;
        case 3: v2 = V(o2, v1); v3 = V(o3, 0); s = V4(v2 + v3); break;
        case 4: v2 = V(o2, v1); v3 = V(o3, 0); s = v2 + V4(v3); break;
        case 5: s = V(o2, v1) + V(o3, v1) + V4(v1); break;
        case 6: s = V(o2, v1) + V(o3, 0) + V4(0); break;
        case 7: s = v1 + V(o2, 0) + V(o3, 0) + V4(0); break; }
        if (c.rl & 1) L += s; if (c.rl & 2) R += s; }
    auto lim = [](int x) { return x < -32768 ? -32768 : x > 32767 ? 32767 : x; }; L = lim(L); R = lim(R);
}
// ---------------------------------------------------------------- Sega PCM
void SegaPCM::reset() { memset(ram, 0xff, sizeof ram); memset(bajo, 0, sizeof bajo); calla = 0; }
void SegaPCM::muestra(int& L, int& R) {
    L = R = 0;
    for (int n = 0; n < 16; n++) { uint8_t* r = ram + 8 * n; if (r[0x86] & 1) continue;
        const uint8_t* b = &rom[(r[0x86] & 0x70) << 12]; uint32_t a = r[0x85] << 16 | r[0x84] << 8 | bajo[n], lp = r[5] << 16 | r[4] << 8; uint8_t fin = r[6] + 1;
        if ((a >> 16) == fin) { if (r[0x86] & 2) { r[0x86] |= 1; r[0x84] = a >> 8; r[0x85] = a >> 16; bajo[n] = 0; continue; } a = lp; }
        int v = (calla | fuera | tapa) >> n & 1 ? 0 : b[a >> 8 & 0xffff] - 0x80; L += v * (r[2] & 0x7f); R += v * (r[3] & 0x7f); a = (a + r[7]) & 0xffffff;
        r[0x84] = a >> 8; r[0x85] = a >> 16; bajo[n] = a & 255; }
}
// ---------------------------------------------------------------- Z80
enum { CF = 1, NF = 2, PF = 4, XF = 8, HF = 16, YF = 32, ZF = 64, SF = 128 };
static uint8_t szp(uint8_t v) { return (v & 0xa8) | (v ? 0 : ZF) | (__builtin_parity(v) ? 0 : PF); }
static uint8_t sz(uint8_t v) { return (v & 0xa8) | (v ? 0 : ZF); }
enum { rB, rC, rD, rE, rH, rL };
void Z80::reset() { pc = 0; sp = 0xffff; a = f = 0xff; i = r = im = 0; iff1 = iff2 = halt = false; nmi = nmiAntes = false; ix = iy = 0xffff; xy = nullptr; }
uint8_t Z80::n8() { return b->lee(pc++); }
uint16_t Z80::n16() { uint8_t l = n8(); return l | n8() << 8; }
uint16_t Z80::hl() { return xy ? *xy : rg[rH] << 8 | rg[rL]; }
uint16_t Z80::par(int p) { return p == 3 ? sp : p == 2 ? hl() : rg[p * 2] << 8 | rg[p * 2 + 1]; }
void Z80::par(int p, uint16_t v) { if (p == 3) sp = v; else if (p == 2 && xy) *xy = v; else { rg[p * 2] = v >> 8; rg[p * 2 + 1] = (uint8_t)v; } }
uint16_t Z80::dirm() { if (!xy) return hl(); cic += 8; return *xy + (int8_t)n8(); }
uint8_t Z80::lr(int k, uint16_t m) { if (k == 6) return b->lee(m); if (k == 7) return a; if (xy && k >= rH) return k == rH ? *xy >> 8 : *xy & 255; return rg[k]; }
void Z80::er(int k, uint8_t v, uint16_t m) { if (k == 6) b->escribe(m, v); else if (k == 7) a = v; else if (xy && k >= rH) *xy = k == rH ? (*xy & 255) | v << 8 : (*xy & 0xff00) | v; else rg[k] = v; }
void Z80::push(uint16_t v) { b->escribe(--sp, v >> 8); b->escribe(--sp, (uint8_t)v); }
uint16_t Z80::pop() { uint8_t l = b->lee(sp++); return l | b->lee(sp++) << 8; }
bool Z80::cond(int c) { static const uint8_t m[4] = {ZF, CF, PF, SF}; return !!(f & m[c >> 1]) == (c & 1); }
uint8_t Z80::inc8(uint8_t v) { uint8_t x = v + 1; f = (f & CF) | sz(x) | ((x & 15) == 0 ? HF : 0) | (x == 0x80 ? PF : 0); return x; }
uint8_t Z80::dec8(uint8_t v) { uint8_t x = v - 1; f = (f & CF) | NF | sz(x) | ((v & 15) == 0 ? HF : 0) | (v == 0x80 ? PF : 0); return x; }
void Z80::alu(int o, uint8_t v) {
    int c = f & CF, x;
    switch (o) {
    case 0: case 1: x = a + v + (o == 1 ? c : 0); f = sz((uint8_t)x) | (x >> 8 & 1) | ((a ^ v ^ x) & HF) | (((a ^ x) & (v ^ x) & 0x80) >> 5); a = (uint8_t)x; break;
    case 2: case 3: case 7: x = a - v - (o == 3 ? c : 0); f = NF | sz((uint8_t)x) | (x >> 8 & 1) | ((a ^ v ^ x) & HF) | (((a ^ v) & (a ^ x) & 0x80) >> 5); if (o == 7) f = (f & ~0x28) | (v & 0x28); else a = (uint8_t)x; break;
    case 4: a &= v; f = szp(a) | HF; break; case 5: a ^= v; f = szp(a); break; case 6: a |= v; f = szp(a); break; }
}
uint8_t Z80::rot(int o, uint8_t v) { int c = f & CF, n; uint8_t x;
    switch (o) { case 0: n = v >> 7; x = v << 1 | n; break; case 1: n = v & 1; x = v >> 1 | n << 7; break; case 2: n = v >> 7; x = v << 1 | c; break; case 3: n = v & 1; x = v >> 1 | c << 7; break;
        case 4: n = v >> 7; x = v << 1; break; case 5: n = v & 1; x = v >> 1 | (v & 0x80); break; case 6: n = v >> 7; x = v << 1 | 1; break; default: n = v & 1; x = v >> 1; }
    f = szp(x) | n; return x; }
void Z80::cb() {
    uint16_t m = hl(); bool ind = xy; if (ind) m = *xy + (int8_t)n8(); uint8_t op = n8(); if (!ind) r++; int y = op >> 3 & 7, z = op & 7; uint16_t* g = xy; xy = nullptr;
    bool mem = ind || z == 6; uint8_t v = mem ? b->lee(m) : lr(z, m), w; cic += ind ? 19 : mem ? 15 : 8;
    switch (op >> 6) { case 0: w = rot(y, v); break;
        case 1: { uint8_t t = v & 1 << y; f = (f & CF) | HF | (t ? t & SF : ZF | PF) | (v & 0x28); if (mem) cic -= ind ? 3 : 3; xy = g; return; }
        case 2: w = v & ~(1 << y); break; default: w = v | 1 << y; }
    if (mem) { b->escribe(m, w); if (ind && z != 6) er(z, w, m); } else er(z, w, m); xy = g;
}
void Z80::ed() {
    uint8_t op = n8(); r++; int y = op >> 3 & 7, z = op & 7, p = y >> 1, q = y & 1; uint16_t* g = xy; xy = nullptr; cic += 8;
    if (op >> 6 == 1) switch (z) {
        case 0: { uint8_t v = b->entra(rg[rC]); f = (f & CF) | szp(v); if (y != 6) er(y, v, 0); cic += 4; } break;
        case 1: b->sale(rg[rC], y == 6 ? 0 : lr(y, 0)); cic += 4; break;
        case 2: { int h = hl(), v = par(p), c = f & CF, x = q ? h + v + c : h - v - c; f = (q ? 0 : NF) | (x >> 16 & 1) | ((h ^ v ^ x) >> 8 & HF) | (x >> 8 & 0xa8) | ((x & 0xffff) ? 0 : ZF) | ((q ? (h ^ x) & (v ^ x) : (h ^ v) & (h ^ x)) >> 13 & PF); par(2, (uint16_t)x); cic += 7; } break;
        case 3: { uint16_t m = n16(); if (q) { uint8_t l = b->lee(m); par(p, l | b->lee(m + 1) << 8); } else { uint16_t v = par(p); b->escribe(m, (uint8_t)v); b->escribe(m + 1, v >> 8); } cic += 12; } break;
        case 4: { uint8_t v = a; a = 0; alu(2, v); } break;
        case 5: pc = pop(); iff1 = iff2; cic += 6; break;
        case 6: { static const uint8_t t[4] = {0, 0, 1, 2}; im = t[y & 3]; } break;
        case 7: switch (y) { case 0: i = a; cic++; break; case 1: r = a; cic++; break; case 2: a = i; f = (f & CF) | sz(a) | (iff2 ? PF : 0); cic++; break; case 3: a = r; f = (f & CF) | sz(a) | (iff2 ? PF : 0); cic++; break;
            case 4: { uint8_t v = b->lee(hl()); b->escribe(hl(), a << 4 | v >> 4); a = (a & 0xf0) | (v & 15); f = (f & CF) | szp(a); cic += 10; } break;
            case 5: { uint8_t v = b->lee(hl()); b->escribe(hl(), v << 4 | (a & 15)); a = (a & 0xf0) | v >> 4; f = (f & CF) | szp(a); cic += 10; } break; } }
    else if (op >> 6 == 2 && z < 4 && y > 3) { int d = y & 1 ? -1 : 1; uint16_t h = hl(), bc = par(0), de = par(1); bool rep = false; cic += 8;
        if (z == 0) { uint8_t v = b->lee(h); b->escribe(de, v); par(1, de + d); par(0, --bc); par(2, h + d); uint8_t n = a + v; f = (f & (SF | ZF | CF)) | (bc ? PF : 0) | (n & XF) | (n << 4 & YF); rep = bc; }
        else if (z == 1) { uint8_t v = b->lee(h), x = a - v; par(0, --bc); par(2, h + d); uint8_t hf = (a ^ v ^ x) & HF, n = x - (hf ? 1 : 0); f = (f & CF) | NF | (x & SF) | (x ? 0 : ZF) | hf | (bc ? PF : 0) | (n & XF) | (n << 4 & YF); rep = bc && x; }
        else { if (z == 2) b->escribe(h, b->entra(rg[rC])); else b->sale(rg[rC], b->lee(h)); par(2, h + d); f = (f & CF) | NF | sz(--rg[rB]); rep = rg[rB]; }
        if (y > 5 && rep) { pc -= 2; cic += 5; } }
    xy = g;
}
static const uint8_t T[256] = {4,10,7,6,4,4,7,4,4,11,7,6,4,4,7,4, 8,10,7,6,4,4,7,4,12,11,7,6,4,4,7,4, 7,10,16,6,4,4,7,4,7,11,16,6,4,4,7,4, 7,10,13,6,11,11,10,4,7,11,13,6,4,4,7,4,
 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 7,7,7,7,7,7,4,7,4,4,4,4,4,4,7,4,
 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4,
 5,10,10,10,10,11,7,11,5,10,10,0,10,17,7,11, 5,10,10,11,10,11,7,11,5,4,10,11,10,0,7,11, 5,10,10,19,10,11,7,11,5,4,10,4,10,0,7,11, 5,10,10,4,10,11,7,11,5,6,10,4,10,0,7,11};
void Z80::instr(uint8_t op) {
    int x = op >> 6, y = op >> 3 & 7, z = op & 7, p = y >> 1, q = y & 1; cic += T[op];
    if (x == 1) { if (op == 0x76) { halt = true; return; } if (y == 6 || z == 6) { uint16_t m = dirm(); uint16_t* g = xy; xy = nullptr; if (z == 6) er(y, b->lee(m), 0); else b->escribe(m, lr(z, 0)); xy = g; } else er(y, lr(z, 0), 0); return; }
    if (x == 2) { alu(y, lr(z, z == 6 ? dirm() : 0)); return; }
    if (x == 0) switch (z) {
        case 0: if (y == 0) break; if (y == 1) { std::swap(a, a2); std::swap(f, f2); break; } { int8_t d = (int8_t)n8(); if (y == 2) { if (--rg[rB]) { pc += d; cic += 5; } } else if (y == 3) pc += d; else if (cond(y - 4)) { pc += d; cic += 5; } } break;
        case 1: if (!q) par(p, n16()); else { int h = hl(), v = par(p), s = h + v; f = (f & (SF | ZF | PF)) | (s >> 16 & 1) | ((h ^ v ^ s) >> 8 & HF) | (s >> 8 & 0x28); par(2, (uint16_t)s); } break;
        case 2: switch (y) { case 0: b->escribe(par(0), a); break; case 1: a = b->lee(par(0)); break; case 2: b->escribe(par(1), a); break; case 3: a = b->lee(par(1)); break;
            case 4: { uint16_t m = n16(), v = hl(); b->escribe(m, (uint8_t)v); b->escribe(m + 1, v >> 8); } break; case 5: { uint16_t m = n16(); uint8_t l = b->lee(m); par(2, l | b->lee(m + 1) << 8); } break;
            case 6: b->escribe(n16(), a); break; case 7: a = b->lee(n16()); } break;
        case 3: par(p, par(p) + (q ? -1 : 1)); break;
        case 4: { uint16_t m = y == 6 ? dirm() : 0; er(y, inc8(lr(y, m)), m); } break; case 5: { uint16_t m = y == 6 ? dirm() : 0; er(y, dec8(lr(y, m)), m); } break;
        case 6: { uint16_t m = y == 6 ? dirm() : 0; if (y == 6 && xy) cic -= 3; er(y, n8(), m); } break;
        case 7: switch (y) { case 0: case 1: case 2: case 3: { uint8_t g = f & (SF | ZF | PF); a = rot(y, a); f = g | (f & CF) | (a & 0x28); } break;
            case 4: { uint8_t v = a, d = 0, c = f & CF; if ((f & HF) || (v & 15) > 9) d = 6; if (c || v > 0x99) { d |= 0x60; c = CF; } uint8_t n = f & NF ? v - d : v + d; f = szp(n) | (f & NF) | c | ((v ^ n) & HF); a = n; } break;
            case 5: a = ~a; f = (f & (SF | ZF | PF | CF)) | HF | NF | (a & 0x28); break; case 6: f = (f & (SF | ZF | PF)) | CF | (a & 0x28); break;
            case 7: f = (f & (SF | ZF | PF)) | (f & CF ? HF : CF) | (a & 0x28); } }
    else switch (z) {
        case 0: if (cond(y)) { pc = pop(); cic += 6; } break;
        case 1: if (!q) { uint16_t v = pop(); if (p == 3) { a = v >> 8; f = (uint8_t)v; } else par(p, v); } else switch (p) { case 0: pc = pop(); break; case 1: for (int k = 0; k < 6; k++) std::swap(rg[k], alt[k]); break; case 2: pc = hl(); break; case 3: sp = hl(); } break;
        case 2: { uint16_t m = n16(); if (cond(y)) pc = m; } break;
        case 3: switch (y) { case 0: pc = n16(); break; case 1: cb(); break; case 2: b->sale(n8(), a); break; case 3: a = b->entra(n8()); break; case 4: { uint16_t v = hl(), w = pop(); push(v); par(2, w); } break;
            case 5: std::swap(rg[rD], rg[rH]); std::swap(rg[rE], rg[rL]); break; case 6: iff1 = iff2 = false; break; case 7: iff1 = iff2 = true; } break;
        case 4: { uint16_t m = n16(); if (cond(y)) { push(pc); pc = m; cic += 7; } } break;
        case 5: if (!q) push(p == 3 ? a << 8 | f : par(p)); else if (p == 0) { uint16_t m = n16(); push(pc); pc = m; } else if (p == 2) { xy = nullptr; ed(); } break;
        case 6: alu(y, n8()); break; case 7: push(pc); pc = y * 8; }
}
int Z80::paso() {
    cic = 0; if (nmi && !nmiAntes) { halt = false; iff1 = false; push(pc); pc = 0x66; nmiAntes = nmi; return 11; } nmiAntes = nmi;
    if (halt) return 4;
    uint8_t op = n8(); r++; xy = nullptr; while (op == 0xdd || op == 0xfd) { xy = op == 0xdd ? &ix : &iy; op = n8(); r++; cic += 4; }
    instr(op); xy = nullptr; return cic;
}
// ---------------------------------------------------------------- all together
void Sonido::carga(std::vector<uint8_t> z, std::vector<uint8_t> p) { rom = std::move(z); pcm.rom = std::move(p); cpu.b = this; reset(); }
void Sonido::reset() { cpu.reset(); ym.reset(); pcm.reset(); memset(ram, 0, sizeof ram); latch = 0; deuda = cm = fasep = pl = pr = 0; suena_ = nullptr; cual_ = -1; enfiesta_ = false; bajaf_ = 0; }
uint8_t Sonido::lee(uint16_t d) { return d < 0xf000 ? rom[d] : d < 0xf800 ? pcm.ram[d & 255] : ram[d & 0x7ff]; }
void Sonido::escribe(uint16_t d, uint8_t v) { if (d >= 0xf800) ram[d & 0x7ff] = v; else if (d >= 0xf000) { pcm.ram[d & 255] = v; if ((d & 0x87) == 0x86) { pcm.calla &= ~(1u << (d >> 3 & 15)); if (!(v & 1)) voz(d >> 3 & 15); } if (trazar) traza.push_back(0x20000u | (d & 255) << 8 | v); } }
uint8_t Sonido::entra(uint8_t p) { if (p & 0x40) { if (p & 0x80) return 0xff; cpu.nmi = false; if (trazar) traza.push_back(0x30000u | latch); return latch; } return p < 0x40 && (p & 1) ? ym.estado() : 0xff; }
void Sonido::sale(uint8_t p, uint8_t v) { static uint8_t rr = 0; if (p < 0x40) { if (p & 1) { ym.escribe(v); if (trazar) traza.push_back(0x10000u | rr << 8 | v); } else { rr = v; ym.dir(v); } } }
// The game starts a channel: if it is a voice that we have as a recording, the channel goes silent (it runs on just the same) and the recording plays. The table of voices is at 0x1ac2: start, end and bank
void Sonido::voz(int c) {
    if (larga_.empty() || !propias) return; const uint8_t* r = pcm.ram + 8 * c;
    for (int k = 0; k < 25; k++) { const uint8_t* t = &rom[0x1ac2 + 5 * k]; if (t[0] != r[0x84] || t[1] != r[0x85] || (t[3] ^ r[0x86]) & 0x70) continue;
        auto i = larga_.find(k | etapa << 8); if (i == larga_.end()) i = larga_.find(k); if (i == larga_.end()) return;
        pcm.calla |= 1u << c; if (suena_ == &i->second && van_ < 3000) { fuerza_ += r[2] & 0x7f; return; }                 // the game plays each voice on two channels at the same time
        suena_ = &i->second; van_ = 0; fuerza_ = r[2] & 0x7f; cual_ = k; return; }
}
void Sonido::dice(int k) { if (!propias) return; auto i = larga_.find(k | etapa << 8); if (i == larga_.end()) i = larga_.find(k); if (i == larga_.end()) return; suena_ = &i->second; van_ = 0; fuerza_ = 116; cual_ = k; }
std::vector<float> leeWav(const std::vector<uint8_t>& b, const std::string& n, std::string& aviso) {      // to mono and 62,500 Hz
    auto u4 = [&](size_t i) { return b[i] | b[i + 1] << 8 | b[i + 2] << 16 | (uint32_t)b[i + 3] << 24; }; int can = 0, bits = 0; uint32_t hz = 0; size_t d = 0, nd = 0;
    if (b.size() > 44 && !memcmp(&b[0], "RIFF", 4)) for (size_t i = 12; i + 8 <= b.size();) { size_t t = u4(i + 4); if (!memcmp(&b[i], "fmt ", 4) && i + 24 <= b.size()) { can = b[i + 10]; hz = u4(i + 12); bits = b[i + 22]; } if (!memcmp(&b[i], "data", 4)) { d = i + 8; nd = std::min(t, b.size() - d); break; } i += 8 + t + (t & 1); }
    if (!nd || bits != 16 || can < 1 || can > 2 || hz < 4000) { aviso += n + ": must be a 16-bit WAV file\n"; return {}; }
    size_t f = nd / 2 / can; auto m = [&](size_t i) { double s = 0; for (int c = 0; c < can; c++) s += (int16_t)(b[d + 2 * (i * can + c)] | b[d + 2 * (i * can + c) + 1] << 8); return s / can / 32768; };
    std::vector<float> v; for (double x = 0; x + 1 < f; x += hz / YM2151::FREC) { size_t i = (size_t)x; v.push_back((float)(m(i) + (m(i + 1) - m(i)) * (x - i))); }
    return v;
}
bool Sonido::musica(const Datos& D, std::string& aviso) {
    final_.clear(); ritmo = 120; std::string cual = "disco.wav"; for (const std::string& s : D.nombres("music")) { if (s.size() < 10 || s.compare(0, 6, "ending") || s.substr(s.size() - 4) != ".wav") continue; cual = s; double r = s[6] == '-' ? atof(s.c_str() + 7) : 0; if (r >= 60 && r <= 200) ritmo = r; }
    if (auto* b = D.busca("music/" + cual)) final_ = leeWav(*b, "music/" + cual, aviso); return !final_.empty();
}
int Sonido::voces(const Datos& D, std::string& aviso) {
    larga_.clear(); suena_ = nullptr;
    for (int k = 0; k < 28; k++) for (int e = 0; e <= 16; e++) { char n[24]; snprintf(n, sizeof n, k == 27 ? e ? "gameover-e%d.wav" : "gameover.wav" : k == 26 ? e ? "vuelo-e%d.wav" : "vuelo.wav" : k == 25 ? e ? "chica-e%d.wav" : "chica.wav" : "%02d", k >= 25 ? e : k); if (k < 25) snprintf(n + 2, sizeof n - 2, e ? "-e%d.wav" : ".wav", e); const std::string f = std::string(k == 26 ? "sounds/" : "voices/") + n; auto* b = D.busca(f); if (!b) continue;
        std::vector<float> v = leeWav(*b, f, aviso); if (!v.empty()) larga_[k | e << 8] = std::move(v); }
    return (int)larga_.size();
}
void Sonido::corre(int n) {
    cpu.b = this; deuda += n;                                  // after copying the machine (the menu and its demos) the Z80 would still talk to the other one
    while (deuda > 0) { int c = quieto ? 4 : cpu.paso(); deuda -= c; cm += c;
        while (cm >= 64) { cm -= 64; int l, r; ym.muestra(l, r); if (!(fasep++ & 1)) { al = pl; ar = pr; pcm.muestra(pl, pr); }
            double ml = fasep & 1 ? (al + pl) * .5 : pl, mr = fasep & 1 ? (ar + pr) * .5 : pr;   // from 31,250 to 62,500 Hz without steps
            if (suena_) { double s = (*suena_)[van_] * 128 * fuerza_; ml += s; mr += s; if (++van_ >= suena_->size()) { suena_ = nullptr; cual_ = -1; } }
            double fm = gfm; if (!enfiesta_ && bajaf_ > 0) bajaf_ -= 1 / 50000.; const bool suenaf = bajaf_ > 0 && propias && !final_.empty(); pcm.tapa = suenaf ? 0x7f : 0;      // the music of the ending covers the music of the game, not its effects
            if (suenaf) { fm = gfm * (1 - bajaf_); const size_t i = (size_t)vaf_, j = i + 1 < final_.size() ? i + 1 : 0; double s = (final_[i] + (final_[j] - final_[i]) * (vaf_ - i)) * 14000 * bajaf_ * (triste_ && tf_ > 3.6 ? .7 : 1); ml += s; mr += s; }
            if (bajaf_ > 0 && !final_.empty()) { tf_ += 1 / YM2151::FREC; const double v = !triste_ || tf_ < 1.8 ? 1 : tf_ < 3.4 ? (3.4 - tf_) / 1.6 : tf_ < 4.4 ? 0 : std::min(.58, (tf_ - 4.4) * .5); if ((vaf_ += v) >= final_.size()) vaf_ -= final_.size(); }      // two seconds of party, it slows down to a stop and then drags along
            auto lim = [](double x) { return (int16_t)(x < -32768 ? -32768 : x > 32767 ? 32767 : x); }; sal.push_back(lim(l * fm + ml * gpcm)); sal.push_back(lim(r * fm + mr * gpcm)); } }
}
