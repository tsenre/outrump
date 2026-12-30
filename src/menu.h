// SPDX-License-Identifier: GPL-3.0-or-later
// Start menu, over a race that the machine drives by itself.
#pragma once
#include "placa.h"
#include "suave.h"
#include "datos.h"
#include <memory>
#include <condition_variable>
#include <mutex>
#include <thread>
struct Opciones {                                  // saved in options.txt, next to the program
    int juego = 1, formato = 1, suave = 1, tubo = 1, completa = 1, volumen = 10, etapa = 1;       // juego: 0 = 1989, 1 = 2026; formato: 0 = 4:3, 1 = 16:9, 2 = 21:9; etapa (the stage to start at) is not saved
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
    void abre(Opciones& o); bool escribe(char c, Opciones& o); void pulsa(Tecla t, Opciones& o);
    void cuadro(const Opciones& o);                                            // runs 1/60 s; leaves the music in "sal"
    void pinta(const Opciones& o, double dt, double frac, uint32_t* out);      // frac: fraction of the next frame
    ~Menu();
    void prepara();                                                            // spare time: brings forward work of the next frame
    Orden orden() const { return fin_ < 1 ? NADA : sale_ ? SALIR : JUGAR; }
    const Placa& limpia(int juego) const { return *lim_[juego]; }              // the game just switched on
    std::string avisos; std::vector<int16_t> sal; int W = 320; bool aLaPar() const;   // aLaPar: for the tests
    int escena() const { return esc_; } bool lista() const { return t_ >= 0; }
private:
    std::unique_ptr<Placa> lim_[2], a_, b_; std::unique_ptr<Suave> sua_[2]; Imagen logo_[2]; std::vector<uint8_t> gfx_; std::vector<uint32_t> im_[2];
    int esc_ = 0, f_ = 0, hasta_ = 0, fila_ = 0; long t_ = -1; long ahora_ = 0; bool toco_ = false, adel_ = false, jugar_ = false, sale_ = false; double x_ = .5, luz_ = 0, panel_ = 0, fin_ = 0, reloj_ = 0, gana_ = 0; bool cred_ = false; double velo_ = 0, rueda_ = 0;      // credits: open, how visible and how far they have rolled
    Vista vis_[2]; std::thread hilo_; std::mutex mu_; std::condition_variable cv_; int pide_ = 0;      // both backgrounds are drawn at the same time, each one on its own core; pide_: 1 = draw the 1989 one, -1 = it is over
    // escribe: a letter typed in the menu; returns whether the menu used it
    bool libre_ = false; std::string escrito_; double tecla_ = 0, aviso_ = 0; std::vector<float> warez_, activa_; double vaw_ = 0, gw_ = 0; size_t vaa_ = (size_t)-1; void juegos(const Opciones& o);
    bool ayu_ = false; int pag_ = 0, pagVe_ = 0; double vela_ = 0, hoja_ = 1;      // help: open, page chosen, page on screen, how visible the veil and the page are
    void ayuda(uint32_t* o, double dt); int tope(uint32_t* o, int x, int y, const std::string& s, bool boton) const;
    bool sacaLogo(int k); void trabaja(); void creditos(uint32_t* o, double dt); void empieza(); void avanza(); void fondo(int k, const Opciones& o, double frac, bool dibuja);
    void letras(uint32_t* o, int x, int y, const std::string& s, int color, int escala = 1) const; void estampa(uint32_t* o, const Imagen& g, double cx, double cy, double k, double luz) const;
};
