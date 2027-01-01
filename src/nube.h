// SPDX-License-Identifier: GPL-3.0-or-later
// Two players over the internet: it talks over WebSocket to the rooms server. Everything goes through it: no ports to open, and nobody sees the address of the other
#pragma once
#include <memory>
#include <string>
class Nube {
public:
    enum Estado { CERRADA, LLAMANDO, COLA, SALA, LLENA, VIEJA, SIN_LINEA };      // COLA: waiting for someone to come; SALA: inside (the other one may not be there); VIEJA: the game has to be updated; SIN_LINEA: it does not answer, and it keeps trying
    void abre(const std::string& codigo, int etapa); void cierra(); ~Nube() { cierra(); }      // codigo: the 10 letters of the room, or empty = with anyone starting at that stage
    bool abierta() const { return (bool)d_; } Estado estado() const; double dentro() const;      // dentro: seconds since it entered the room
    void manda(const void* b, int n); int recibe(void* b, int n);      // recibe: size, or -1 if there is nothing
    struct Dentro;
private:
    std::shared_ptr<Dentro> d_;
};
