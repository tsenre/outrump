// SPDX-License-Identifier: GPL-3.0-or-later
// The network for two players: they find each other on the home network (or at the address in network.txt) and send short packets over UDP
#pragma once
#include <cstdint>
#include <string>
#include "nube.h"
struct Muestra { int16_t etapa = 0, x = 0; int32_t avance = 0; uint16_t vel = 0; uint8_t golpe = 0, turbo = 0; };      // where the car is: stage (ram2[0x38]), deviation, advance x 65536, speed
struct Paquete {
    enum { PROTOCOLO = 3, ULTIMAS = 8 };
    char firma[4] = {'O', 'R', 'P', '2'}; uint16_t version = PROTOCOLO; uint8_t listo = 0, sale = 0, corre = 0, fuera = 0, acaba = 0, papel = 0; char placa[4] = {};      // papel: 1 = created the room with its plate, 2 = joins that of a friend
         // listo: waiting at the start; sale: the one in charge gives the start; corre: racing; fuera: out of battery or leaving; acaba: finished the leg; placa: the three or four letters of its number plate
    uint32_t id = 0, eco = 0; int16_t tramo = -1, hechas = 0; int32_t t = 0, metas[4] = {}; uint32_t hora = 0, rebote = 0; int32_t ultima = -1; Muestra m[ULTIMAS];      // tramo: stage where it began; metas: when it crossed each checkpoint (steps of 1/30 s); ultima: which step m[0] belongs to, and backwards
};
class Red {
public:
    bool abre(const std::string& direccion, std::string& e); void cierra(); ~Red() { cierra(); }
    void manda(Paquete& p); bool recibe(Paquete& p);          // recibe: the next one from the other player, if there is any
    bool hay() const { return otro_ != 0; } bool mando() const { return yo_ < otro_; }      // mando: of the two, the one that gives the start and breaks the tie
    double calla() const; double vuelta() const { return vuelta_; }      // seconds without news; round trip in seconds
    void porNube(const std::string& codigo, int etapa); void nube(bool con) { conNube_ = con; }      // conNube: instead of the home network, the rooms server (without a code, with anyone)
    double dentro() const { return nube_.dentro(); } void olvida() { otro_ = 0; suHora_ = 0; }
    Nube::Estado estado() const { return nube_.estado(); } bool nadie() const { return nube_.dentro() > 6 && calla() > 6; } bool llamando() const { return nube_.abierta(); }      // nadie: it has been in the room for a while and the other one gives no sign
private:
    uintptr_t s_ = ~(uintptr_t)0; uint32_t yo_ = 0, otro_ = 0; uint32_t ip_ = 0, fija_ = 0, suHora_ = 0; uint16_t puerto_ = 0; double visto_ = 0, busca_ = 0, vuelta_ = 0, suVista_ = 0; bool wsa_ = false, conNube_ = false; Nube nube_; uint32_t antes_ = 0; double toca_ = 0;
};
