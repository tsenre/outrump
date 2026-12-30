// SPDX-License-Identifier: GPL-3.0-or-later
// Small deflate decompressor, used to read PNG and ZIP files.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
struct Infla {
    const uint8_t* s; size_t n; size_t i = 0; uint32_t b = 0; int q = 0; bool mal = false; std::vector<uint8_t> o;
    int bits(int k) { while (q < k) { if (i >= n) { mal = true; return 0; } b |= (uint32_t)s[i++] << q; q += 8; } int r = b & ((1u << k) - 1); b >>= k; q -= k; return r; }
    struct Arbol { uint16_t c[16] = {}, v[320] = {}; };
    static void monta(Arbol& a, const uint8_t* l, int n) { for (auto& x : a.c) x = 0; for (int i = 0; i < n; i++) a.c[l[i]]++; a.c[0] = 0; int o[17] = {}; for (int i = 1; i < 16; i++) o[i + 1] = o[i] + a.c[i]; for (int i = 0; i < n; i++) if (l[i]) a.v[o[l[i]]++] = i; }
    int lee(const Arbol& a) { int c = 0, f = 0, x = 0; for (int l = 1; l < 16; l++) { c |= bits(1); int k = a.c[l]; if (c - f < k) return a.v[x + c - f]; x += k; f = (f + k) << 1; c <<= 1; if (mal) break; } mal = true; return 0; }
    bool corre() {
        static const uint16_t LB[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258}, DB[] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
        static const uint8_t LE[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0}, OR[] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
        for (bool fin = false; !fin && !mal; ) { fin = bits(1); int t = bits(2); Arbol L, D; uint8_t l[320] = {};
            if (t == 0) { b = 0; q = 0; if (i + 4 > n) return false; size_t k = s[i] | s[i + 1] << 8; i += 4; if (i + k > n) return false; o.insert(o.end(), s + i, s + i + k); i += k; continue; }
            if (t == 1) { for (int k = 0; k < 288; k++) l[k] = k < 144 ? 8 : k < 256 ? 9 : k < 280 ? 7 : 8; monta(L, l, 288); for (int k = 0; k < 30; k++) l[k] = 5; monta(D, l, 30); }
            else if (t == 2) { int nl = bits(5) + 257, nd = bits(5) + 1, nc = bits(4) + 4; for (int k = 0; k < nc; k++) l[OR[k]] = bits(3); Arbol C; monta(C, l, 19); uint8_t z[320] = {}; for (int k = 0; k < nl + nd && !mal; ) { int c = lee(C); if (c < 16) { z[k++] = c; continue; }
                    int v = c == 16 && k ? z[k - 1] : 0, r = c == 16 ? 3 + bits(2) : c == 17 ? 3 + bits(3) : 11 + bits(7); while (r-- && k < nl + nd) z[k++] = v; } monta(L, z, nl); monta(D, z + nl, nd); }
            else return false;
            while (!mal) { int c = lee(L); if (c < 256) { o.push_back(c); continue; } if (c == 256) break; c -= 257; if (c > 28) return false; int k = LB[c] + bits(LE[c]), d = lee(D); if (d > 29) return false; size_t e = DB[d] + bits(d < 2 ? 0 : d / 2 - 1); if (e > o.size()) return false; while (k--) o.push_back(o[o.size() - e]); } }
        return !mal;
    }
};
