// SPDX-License-Identifier: GPL-3.0-or-later
// Animated backgrounds: a layer stuck to each background plane, which moves with it. Only the picture changes; the game knows nothing about it.
#pragma once
#include "video.h"
class Datos;
struct Imagen;
class Fondo {
public:
    enum { ANCHO = 2048, BORRA = 0x7fff, LUZ = 0x7ffe, COLORES = 2048 };   // each pixel: 0 nothing; BORRA removes what is there; LUZ lightens the sky; otherwise colour + 1, with bit 15 if it goes in front of the picture
    bool carga(const Datos& d, std::string& aviso);
    void prepara(const Vista& v, const uint8_t* tiles, int M, uint16_t* col);   // works out the layers of this picture; col: where to leave their colours
    const uint16_t* capa(int k, int pagina) const { int p = pagina - base_[k]; return sirve_ && p >= 0 && p < (k ? 3 : 4) ? capa_[k].data() + trozo(k, p) * 512 : nullptr; }     // 2048 pixels per row
    bool activo() const { return sirve_; } bool foto = false;      // foto: hd.cpp paints the background; here only what flies
    bool puesta(const VideoMem& m) const;                      // are the backgrounds of its stage loaded?
    double delante(const Vista& v, uint16_t* buf, int W);      // whatever overtakes the car, among the objects of the road; returns its size per unit (0: there is nothing), and without buf it does not draw
private:
    enum Modo { DETRAS, ENCIMA };
    struct Salida { long n = -1; double x = 0, h = 0; }; struct Punto { int k, x, y; uint32_t c, s; };
    std::map<std::string, std::shared_ptr<Imagen>> dib_; std::vector<uint8_t> firma_; std::vector<uint16_t> capa_[2]; std::vector<int> sucio_[2]; std::vector<int16_t> cual_; std::vector<uint16_t> gastados_;
    const Vista* v_ = nullptr; const uint8_t* tiles_ = nullptr; uint16_t* col_ = nullptr;
    bool sirve_ = false, lista_ = false; int base_[2] = {}, M_ = 0, etapa_ = 0; double T = 0, H = 0, ini_ = 0, tono_ = 1, x0_[2] = {}, visto_ = 0, desde_ = -1, sale_ = -1, fuera_ = 0; Salida cruce_[16]; long vuela_ = -1; double meta_ = 0; std::vector<Punto> pun_;
    static int trozo(int k, int p) { int n = k ? 3 : 4; return (n - p) % n; }      // the pages go backwards: to the right of each one is the one before
    int largo(int k) const { return k ? 1536 : 2048; }
    const Imagen& dib(const char* n) const; void marca(int k, int x, int y, uint16_t v); int tinta(uint32_t c, double luz); double anda(Salida& s, double x, int k = 1); void escribe47(double t); void pittsburgh(); void oklahoma(); void pon(int k, int x, int y, uint32_t c, Modo m, double luz = 1); int indice(int k, int x, int y) const; uint32_t rgb(int i) const;
    void estampa(int k, const char* n, double x, double y, Modo m, int foto = 0, int fotos = 1, bool gira = false, double luz = 1); void quita(int k, const char* n, int x, int y);
    void bola(int k, double x, double y, double r, uint32_t claro, uint32_t oscuro, double densidad, Modo m); void llama(int k, double x, double y, double largo, double ancho, int color); void rotulo(int k, int x0, int y0, int x1, int y1, uint32_t claro, bool enciende);
    double pantalla(int k, double x) const; bool alaVista(int k, double x) const { return std::abs(pantalla(k, x) - 160) < 150 + M_; } bool suceso(double x, double espera, double dura); bool cruza(int id, double periodo, double retraso, double v, int ancho, double& x, double& u);
    void estrellas(int n, int y0, int y1); void fugaz(int id, double periodo, double retraso); void satelite(double q, double y, double sol); void choque(int id, double periodo, double retraso); void reactor(int id, double periodo, double retraso, double v, int y, bool noche); void estela(int id, double periodo, double retraso, double v, int y);
    void bandada(int id, double periodo, double retraso, double v, int y, uint32_t c); void flota(int id, double periodo, double retraso, double v, int y, const char* n, double sube); void remolque(int id, double periodo, double retraso, double v, int y, const char* texto); void helicoptero(int id, double periodo, double retraso, double v, int y, bool noche);
    void apunta(); void ventanas(); void baliza(int k, int x, int y, double fase); void foco(int x, int y, double angulo, double abre);
    void dallas(); void muro(); void sanAntonio(); void area51(); double marineOne(const Vista& v, uint16_t* buf, int W); double platillo(const Vista& v, uint16_t* buf, int W); void pega(const Imagen& g, int foto, int fotos, double cx, double cy, double an, uint16_t* buf, int W); void sombra(double cx, double cy, double a, double b, uint16_t* buf, int W); double llevo() const { return v_->m->vuelo / 60. + T - v_->m->reloj / 60.; } void tornado(); void washington(); void memphis();
};
