// SPDX-License-Identifier: GPL-3.0-or-later
// Who drives the blue car: the machine (as always), your best saved run (ghost) or the other player (network)
#pragma once
#include "placa.h"
#include "red.h"
#include <functional>
#include <string>
#include <vector>
// A race, step by step (1/30 s) from when the traffic light goes off until the end of the leg of four stages
struct Rastro {
    std::vector<Muestra> m; bool entera = false; int metas[4] = {-1, -1, -1, -1}; int etapa0 = -1;      // metas: the step in which it crosses each checkpoint
    void pon(int t, const Muestra& q); bool en(double t, double& avance, double& x, int& vel, int& etapa, bool& golpe) const;      // where it is at that moment; beyond what is known, it carries on as it was
    bool lee(const std::string& f); bool guarda(const std::string& f) const; double lejos() const; void borra() { *this = Rastro(); }
};
class Rival {
public:
    enum Modo { MAQUINA, FANTASMA, RED, NUBE };      // NUBE: over the internet, with the rooms server; inside it is RED
    void empieza(int modo, const std::string& raiz, bool original); void acaba();
    bool puedo(const Placa& p);                          // on the network and reaching the goal, it waits to know where the other one is (at most a third of a second in the whole leg)
    void antes(Placa& p, const Mandos& m); void despues(Placa& p); void sigue(const Placa& p);      // before and after each frame; sigue: on each turn of the window loop
    int modo() const { return modo_; } bool enRed() const { return modo_ == RED; } bool junto() const { return modo_ == RED && red_.hay() && red_.calla() < 3; }
    struct Aviso { std::string a, b; int color = 0; bool grande = false; }; Aviso aviso() const;      // what has to be shown now
    static std::string fichero(const std::string& raiz, int etapa, bool original); static int fase(int e) { return e / 8 * 4 + e % 8; }
    std::string dir, placa, amigo; int sala = 0;      // sala: 0 = with anyone, 1 = creates one with my plate, 2 = joins that of a friend (amigo: its letters)
    static std::string codigo(const std::string& placa); std::string matricula() const, mia() const; static std::string valePlaca(const char* t);      // placa: my three or four letters; matricula: the ones the blue car has now (empty: its usual ones); mia: those of the white car, only on the network
    const Rastro& mio() const { return yo_; } const Rastro& suyo() const { return el_; } int t() const { return (f_ - t0_) / 2; }
private:
    void salida(Placa& p); void fin(Placa& p, bool entera); void envia(const Placa& p); void suelta(Placa& p); void di(const std::string& s, int color, double seg); void compara(); bool cola() const { return nube_ && !sala; }      // cola: with anyone; it joins the queue at each start
    int modo_ = MAQUINA; bool original_ = false, continua_ = false, corre_ = false, solo_ = false, espero_ = false, manda_ = false, perdido_ = false, start_ = false, golpe_ = false, dado_ = false, nube_ = false, cogida_ = false; std::string raiz_, error_; Rastro yo_, el_; Red red_; Paquete su_, mi_; int s0_ = -1, paso_ = -1, tramo_ = -1, dichas_ = 0; long f_ = 0, t0_ = 0, sale_ = 0, desde_ = 0; double dx_ = 0, frena_ = 0, desdeFrena_ = 0, suelta_ = 0;
    std::string di_; int diColor_ = 0; double diHasta_ = 0;
};
