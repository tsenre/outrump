// SPDX-License-Identifier: GPL-3.0-or-later
// Start menu, over a race that the machine drives by itself.
#pragma once
#include "placa.h"
#include "suave.h"
#include "datos.h"
#include <functional>
#include <memory>
#include <condition_variable>
#include <mutex>
#include <thread>
struct Opciones {                                  // saved in options.txt, next to the program
    int juego = 1, formato = 1, suave = 1, tubo = 1, completa = 1, volumen = 10, etapa = 1, hd = 1, rival = 0, sala = 0;       // rival (only in 3D): 0 = the machine drives it, 1 = the ghost, 2 = another PC at home, 3 = over the internet; sala: 0 = with anyone, 1 = creates its own, 2 = joins that of a friend; juego: 0 = 1989, 1 = 2026; formato: 0 = 4:3, 1 = 16:9, 2 = 21:9; etapa (the stage to start at) and hd are not saved; hd: 1 = the 3D version (only if the menu has three)
    std::string placa = "USA_", amigo = "____"; bool elegida = false; static std::string limpia(std::string s) { while (!s.empty() && s.back() == '_') s.pop_back(); return s; }      // three or four letters or digits (_: empty). placa: the ones the other player sees on the number plate, and the name of the room it creates; elegida: the player has already set them; amigo: those of whoever created the room to join
    std::string rom;                               // where the player's ROM set is
    void lee(const std::string& f); void guarda(const std::string& f) const;
};
class Menu {
public:
    enum Tecla { ARRIBA, ABAJO, IZQUIERDA, DERECHA, VALE, ATRAS, AYUDA };      // up, down, left, right, accept, back, help
    enum Orden { NADA, JUGAR, SALIR };                                         // nothing, play, quit
    struct Escena { int posicion, desde, hasta; };                             // stage to start at and frames of the race that are shown
    std::vector<Escena> escenas; int hz = 60; bool mando = false;               // hz: refresh rate of the display; mando: show gamepad buttons instead of keys
    bool carga(const Rom& r, const Rom& n, const Datos& d);      // r: the player's ROM set; n: the same with the patch
    void abre(Opciones& o); bool escribe(char c, Opciones& o); bool placa(const Opciones& o) const { return eli_ && !ayu_ && (sel_ == 4 || (sel_ == 3 && o.sala == 2)); } void pulsa(Tecla t, Opciones& o);
    void cuadro(const Opciones& o);                                            // runs 1/60 s; leaves the music in "sal"
    void pinta(const Opciones& o, double dt, double frac, uint32_t* out);      // frac: fraction of the next frame
    ~Menu();
    void prepara();                                                            // spare time: brings forward work of the next frame
    Orden orden() const { return fin_ < 1 ? NADA : sale_ ? SALIR : JUGAR; }
    const Placa& limpia(int juego) const { return *lim_[juego]; }              // the game just switched on
    std::string avisos; std::vector<int16_t> sal; int W = 320; bool aLaPar() const;   // aLaPar: for the tests
    // With the 3D version there are three strips: 3D | 16 bits | 1989. The 3D one is left transparent in the picture (alpha says how much the menu covers it, with the colour already multiplied) and the window paints it underneath
    bool tres = false; std::function<void(Placa&, const uint16_t*, bool)> paso3d;      // on each visible frame: the board, its road and whether the scene has just begun
    struct Barra { double x1 = 2, x2 = 2, alfa = 0, luz = 1, osc = 0, y0 = 224, hora = 0, lx = 0, lk = 0, lg = 0, ll = 1, la = 0; } barra; bool nitido = false; std::vector<uint32_t> cima;      // the two bars between the strips (in screen widths) and what goes in front of them
    const Placa* placa3d() const { return tres && t_ >= 0 && x_ > -.2 ? b_.get() : nullptr; } double ahora3d(double frac) const { return ahora_ + frac; }
    void cartel(uint32_t* o, int w, int y, const std::string& s, int color, bool grande = false) { const int a = W, e = grande ? 2 : 1; W = w; letras(o, (w - (int)s.size() * 8 * e) / 2, y, s, color, e); W = a; }      // a loose sign over the race
    int escena() const { return esc_; } bool lista() const { return t_ >= 0; }
private:
    std::unique_ptr<Placa> lim_[2], a_, b_; std::unique_ptr<Suave> sua_[2]; Imagen logo_[2]; std::vector<uint8_t> gfx_; std::vector<uint32_t> im_[2];
    int esc_ = 0, f_ = 0, hasta_ = 0, fila_ = 0; long t_ = -1; long ahora_ = 0; bool toco_ = false, adel_ = false, jugar_ = false, sale_ = false; double x_ = .5, x2_ = 1.3, foco_[3] = {}, luz_ = 0, panel_ = 0, fin_ = 0, reloj_ = 0, gana_ = 0; int vista_ = 0; std::vector<uint32_t> liso_; bool cred_ = false; double velo_ = 0, rueda_ = 0;      // credits: open, how visible and how far they have rolled
    Vista vis_[2]; std::thread hilo_; std::mutex mu_; std::condition_variable cv_; int pide_ = 0;      // both backgrounds are drawn at the same time, each one on its own core; pide_: 1 = draw the 1989 one, -1 = it is over
    // escribe: a letter typed in the menu; returns whether the menu used it
    bool libre_ = false; std::string escrito_; double tecla_ = 0, aviso_ = 0; std::vector<float> warez_, activa_; double vaw_ = 0, gw_ = 0; size_t vaa_ = (size_t)-1; void juegos(const Opciones& o);
    bool eli_ = false, puesta_ = false, vuelve_ = false; std::string antes_; int sel_ = 0, edi_ = 0;      // puesta_: the plate of the friend is already typed; vuelve_: before creating the room you have to choose your own
    double vele_ = 0; void elige(uint32_t* o, const Opciones& op) const; void acaba(Opciones& o); void edita(const Opciones& o);      // who to race against; edi_: the letter of the plate that is being changed (1 to 3)
    bool ayu_ = false; int pag_ = 0, pagVe_ = 0; double vela_ = 0, hoja_ = 1;      // help: open, page chosen, page on screen, how visible the veil and the page are
    void ayuda(uint32_t* o, double dt); int tope(uint32_t* o, int x, int y, const std::string& s, bool boton) const;
    bool sacaLogo(int k); void trabaja(); void creditos(uint32_t* o, double dt); void empieza(); void avanza(); void fondo(int k, const Opciones& o, double frac, bool dibuja);
    void letras(uint32_t* o, int x, int y, const std::string& s, int color, int escala = 1) const; void estampa(uint32_t* o, const Imagen& g, double cx, double cy, double k, double luz) const;
};
