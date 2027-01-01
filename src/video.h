// SPDX-License-Identifier: GPL-3.0-or-later
// Video of the Out Run board (Turbo Out Run): two tile planes, text, road and zooming sprites.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>
struct Propio;
class Fondo;
class Datos;
struct VideoMem {                                  // in words, already in the order of the machine
    uint16_t tile[0x8000], text[0x800], pal[0x1000], spr[0x800], road[0x800];
    uint16_t obj[0x100] = {};                       // which object each piece belongs to (not part of the machine: see Trozo::obj)
    int etapa = 0; long reloj = 0; int baile = 0, foto = 0; bool pierde = false; double compas = 30; int vuelo = 0;     // vuelo: frames since it stops raining in Washington (Marine One), or since the car enters St. Louis (the F-47) or the Grand Canyon (the saucer); foto: how long the picture of the ending has been on screen; pierde: the rival got there first
        // baile: how long the troupe of the ending has been dancing (0 = not there); compas: frames per beat of its music
                    // stage (1 to 16) and frames of the game, for our own drawings
    int roadctl = 0, margen = 0;                    // margen: extra pixels on each side
};
struct Trozo {                                     // one decoded sprite; zoom in 1/64 (32768 = natural size)
    int top, x, alto, vz, hz; int8_t yd, xd; bool flip; uint8_t banco; uint16_t dir; int pitch; uint16_t cp; uint32_t tinta = 0; uint16_t col[16] = {}; int8_t franja = 0; bool espejo = false; uint16_t obj = 0;   // obj: which object of the game it is (number in its table + 1; bits 11-13 = which of the eight rhythms it follows; bit 14 = the other palette when it blinks, bit 15 = left side of the road)
};
// Is it a piece of the band? 1 = at the finish line, top left; 2 = in the final picture, bottom right (on a wide screen they stay at their edge)
inline int musico(const Trozo& t) { return t.banco != 3 || t.obj || t.dir < 0xf6f0 || t.dir > 0xff90 || t.hz != 32768 || t.vz != 32768 ? 0 : t.xd < 0 && t.x >= 45 && t.x <= 120 && t.top >= 30 && t.top <= 50 ? 1 : t.xd > 0 && t.x >= 200 && t.x <= 270 && t.top >= 160 && t.top <= 180 ? 2 : 0; }
// Is the CONGRATULATIONS picture on screen?
inline bool fotofinal(const VideoMem& m) { return m.text[0x741] == 0x8888 && !m.text[0x74d] && !m.text[0x749] && (m.tile[8 * 0x800 + 9 * 64 + 24] & 0x1fff) == 0x1149; }
struct Linea { uint16_t d0, d1, h0, h1, c0, c1; };  // one line of road
struct Vista { const VideoMem* m = nullptr; double ahora = -9; std::vector<Trozo> spr; Linea road[224]; uint16_t xs[2], ys[2]; };
void lista(const uint16_t* spr, std::vector<Trozo>& v, const uint16_t* obj = nullptr);
void lineas(const uint16_t* road, Linea* l);
class Video {
    friend class Hd;                                 // the high resolution renderer (hd.cpp) reads the graphics from here
public:
    static constexpr int H = 224, MAXM = 128;
    int M = 0, W = 320;                             // M: extra pixels on each side (wide screen); W = 320 + 2 * M
    void margen(int m) { M = m < 0 ? 0 : m > MAXM ? MAXM : m; W = 320 + 2 * M; }
    void load(const uint8_t* gfx, const uint8_t* sprites, const uint8_t* road); // 0x30000, 0x100000, 0x10000
    bool fondos(const Datos& d, std::string& aviso);     // animated backgrounds (fondo.cpp)
    int dibujos(const Datos& d, const uint8_t* rom, std::string& aviso);     // loads our own drawings; returns how many
    int grupo(const Datos& d, std::string& aviso);     // the disco troupe of the ending (dancers/1.png to 6.png, and 7.png = Trump)
    bool letras = true;                             // the menu hides the texts of the game
    bool propios = true;                            // use our own drawings
    bool enEtapa(const VideoMem& m, int e) const;                   // is the background of that stage loaded?
    void render(const VideoMem& m, uint32_t* out);  // BGRA W x 224
    void render(const Vista& v, uint32_t* out);
    uint16_t idx[(320 + 2 * MAXM) * H];             // final colour index
private:
    std::vector<uint8_t> tiles_, road_;
    std::vector<uint32_t> spr_, jen_, jen3_, poli_[2], ice_[2]; uint16_t colj_[16];           // poli_: the sprites with the ICE of the police, for the car as it is [0] and for when the game mirrors it [1]
    uint8_t pri_[(320 + 2 * MAXM) * H]; uint16_t buf_[(320 + 2 * MAXM) * H], fila_[1024];
    std::map<std::string, std::shared_ptr<Propio>> propio_; std::vector<std::shared_ptr<Propio>> suelto_; uint16_t colp_[256 * 16]; std::shared_ptr<Fondo> fondo_;       // colp_: the second half belongs to the animated backgrounds
    struct Lamina { int w = 0, h = 0, n = 0; std::vector<uint8_t> px; std::vector<uint16_t> col; }; Lamina pieza_[19]; bool mesa_ = false;        // mesa_: the high score table with our car is on screen
    struct Puesto { int que, f; double x, y; int w, h; }; std::vector<Puesto>* apunta_ = nullptr; double adelanto_ = 0;       // for the high resolution renderer: the characters of the ending are not painted, where they go is noted down
    void escena(const VideoMem& m); std::vector<uint8_t> bailan_[7]; uint16_t colb_[7][16]; void baila(const VideoMem& m, int donde); bool hay_[0x400] = {}; const Propio* propio(const Trozo& t, int etapa) const;
    void plane(const Vista& v, int which, int cat, uint8_t p);
    void text(const VideoMem& m, int cat, uint8_t p);
    void roadLayer(const Vista& v, bool fg);
    void sprites(const Vista& v); void tapa(const Vista& v);
};
