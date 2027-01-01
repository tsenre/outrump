// SPDX-License-Identifier: GPL-3.0-or-later
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include "red.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
static const int PUERTO = getenv("RED_PUERTO") ? atoi(getenv("RED_PUERTO")) : 19890, PUERTOS = 4;                  // if it is taken (two games on the same PC), the next one
static double ya() { LARGE_INTEGER a, f; QueryPerformanceCounter(&a); QueryPerformanceFrequency(&f); return double(a.QuadPart) / f.QuadPart; }
static uint32_t ms() { return (uint32_t)(int64_t)(ya() * 1000); }
static uint32_t numero() { LARGE_INTEGER q; QueryPerformanceCounter(&q); const uint32_t n = (uint32_t)(q.QuadPart * 2654435761u) ^ GetCurrentProcessId() * 40503u; return n ? n : 1; }
void Red::porNube(const std::string& codigo, int etapa) { cierra(); yo_ = numero(); vuelta_ = toca_ = 0; suHora_ = antes_ = 0; nube_.abre(codigo, etapa); }
bool Red::abre(const std::string& dir, std::string& e) {
    cierra(); WSADATA w; if (WSAStartup(0x202, &w)) { e = "NETWORK NOT AVAILABLE"; return false; } wsa_ = true;
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP); if (s == INVALID_SOCKET) { e = "NETWORK NOT AVAILABLE"; cierra(); return false; } s_ = s; u_long uno = 1; ioctlsocket(s, FIONBIO, &uno); BOOL si = TRUE; setsockopt(s, SOL_SOCKET, SO_BROADCAST, (char*)&si, sizeof si);
    BOOL no = FALSE; DWORD x; WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &no, sizeof no, 0, 0, &x, 0, 0);      // SIO_UDP_CONNRESET: a closed port on the other side must not cut the listening
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = INADDR_ANY; bool va = false; for (int k = 0; k < PUERTOS && !va; k++) { a.sin_port = htons((u_short)(PUERTO + k)); va = !bind(s, (sockaddr*)&a, sizeof a); } if (!va) { e = "NETWORK PORT IN USE"; cierra(); return false; }
    yo_ = numero(); suHora_ = 0; otro_ = 0; fija_ = 0; busca_ = vuelta_ = 0; if (!dir.empty()) { fija_ = inet_addr(dir.c_str()); if (fija_ == INADDR_NONE) { fija_ = 0; e = "BAD ADDRESS IN NETWORK.TXT"; cierra(); return false; } } return true;
}
void Red::cierra() { nube_.cierra(); if (s_ != ~(uintptr_t)0) closesocket((SOCKET)s_); s_ = ~(uintptr_t)0; if (wsa_) WSACleanup(); wsa_ = false; otro_ = 0; }
double Red::calla() const { return otro_ ? ya() - visto_ : 1e9; }
void Red::manda(Paquete& p) {
    if (conNube_) {      // through the server, 15 times per second (each packet has the last 8 steps) and 4 while waiting; what changes something, at once
        const uint32_t q = p.listo | p.sale << 1 | p.corre << 2 | p.fuera << 3 | p.acaba << 5 | (uint32_t)(p.tramo + 1) << 8; const double t = ya(); if (q == antes_ && t < toca_) return; antes_ = q; toca_ = t + (p.corre ? .064 : .25);
        p.id = yo_; p.eco = otro_; p.hora = ms(); p.rebote = suHora_ ? suHora_ + (uint32_t)((t - suVista_) * 1000) : 0; nube_.manda(&p, sizeof p); return; }
    if (s_ == ~(uintptr_t)0) return; p.id = yo_; p.eco = otro_; p.hora = ms(); p.rebote = suHora_ ? suHora_ + (uint32_t)((ya() - suVista_) * 1000) : 0;      // bounce: its time, with how long I took to answer
    sockaddr_in a{}; a.sin_family = AF_INET; auto va = [&](uint32_t ip, int puerto) { a.sin_addr.s_addr = ip; a.sin_port = htons((u_short)puerto); sendto((SOCKET)s_, (char*)&p, sizeof p, 0, (sockaddr*)&a, sizeof a); };
    if (otro_) { va(ip_, puerto_); return; } const double t = ya(); if (t < busca_) return; busca_ = t + .25;
    std::vector<uint32_t> d; if (fija_) d.push_back(fija_); else { d = {htonl(INADDR_LOOPBACK), INADDR_BROADCAST}; char n[256]; addrinfo q{}, *r = 0; q.ai_family = AF_INET; static std::vector<uint32_t> redes; static double mira = 0; if (redes.empty() || t > mira) { mira = t + 10; redes.clear(); if (!gethostname(n, 256) && !getaddrinfo(n, 0, &q, &r)) { for (auto* i = r; i; i = i->ai_next) redes.push_back(((sockaddr_in*)i->ai_addr)->sin_addr.s_addr | htonl(255)); freeaddrinfo(r); } } d.insert(d.end(), redes.begin(), redes.end()); }      // to the whole network of each adapter
    for (uint32_t ip : d) for (int k = 0; k < PUERTOS; k++) va(ip, PUERTO + k);
}
// Tests: RED_RETARDO=ms,loss in % makes what arrives late or missing
static struct Lento { struct V { double t; sockaddr_in a; int n; char b[sizeof(Paquete) + 16]; }; std::vector<V> q; double ms = -1, falta = 0; } lento;
static int llega(SOCKET s, Nube* nu, char* b, int n, sockaddr_in& a) {
    int l = sizeof a; if (lento.ms < 0) { lento.ms = 0; if (const char* e = getenv("RED_RETARDO")) sscanf(e, "%lf,%lf", &lento.ms, &lento.falta); } if (lento.ms <= 0) return nu ? nu->recibe(b, n) : recvfrom(s, b, n, 0, (sockaddr*)&a, &l);
    for (Lento::V v; l = sizeof v.a, (v.n = nu ? nu->recibe(v.b, sizeof v.b) : recvfrom(s, v.b, sizeof v.b, 0, (sockaddr*)&v.a, &l)) > 0;) if (rand() % 1000 >= lento.falta * 10) { v.t = ya() + lento.ms / 1000 * (1 + .3 * (rand() % 100) / 100.); lento.q.push_back(v); }
    for (size_t i = 0; i < lento.q.size(); i++) if (lento.q[i].t <= ya()) { const auto v = lento.q[i]; lento.q.erase(lento.q.begin() + i); a = v.a; memcpy(b, v.b, std::min(n, v.n)); return v.n; } return -1;
}
bool Red::recibe(Paquete& p) {
    if (s_ == ~(uintptr_t)0 && !conNube_) return false; sockaddr_in a{}; for (;;) { char b[sizeof(Paquete) + 16]; const int n = llega((SOCKET)s_, conNube_ ? &nube_ : 0, b, sizeof b, a); if (n < 0) return false; Paquete q; if (n != (int)sizeof q) continue; memcpy(&q, b, sizeof q);
        if (memcmp(q.firma, Paquete().firma, 4) || q.version != Paquete::PROTOCOLO || q.id == yo_ || !q.id) continue; if (otro_ && q.id != otro_ && ya() - visto_ < 3) continue; if (q.eco && q.eco != yo_) continue;      // it is with somebody else
        otro_ = q.id; ip_ = a.sin_addr.s_addr; puerto_ = ntohs(a.sin_port); visto_ = suVista_ = ya(); suHora_ = q.hora; if (q.rebote) { const double r = (int32_t)(ms() - q.rebote) / 1000.; if (r >= 0 && r < 5) vuelta_ = vuelta_ > 0 ? vuelta_ + (r - vuelta_) * .1 : r; } p = q; return true; }
}
