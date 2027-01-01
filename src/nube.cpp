// SPDX-License-Identifier: GPL-3.0-or-later
#include <winsock2.h>
#include <windows.h>
#include <winhttp.h>
#include "nube.h"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>
static double ya() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
struct Nube::Dentro {
    std::mutex m; std::condition_variable cv; std::deque<std::vector<char>> va, viene; HINTERNET ses = 0, con = 0, pet = 0, ws = 0; bool fin = false, echado = false, vacio = false; Estado estado = LLAMANDO; double desde = 0; std::string camino, id;
    void suelta() { for (HINTERNET* h : {&ws, &pet, &con}) if (*h) WinHttpCloseHandle(*h), *h = 0; }      // with the lock on
    bool para(double seg) { std::unique_lock<std::mutex> l(m); return cv.wait_for(l, std::chrono::duration<double>(seg), [&] { return fin; }); }
};
static bool entra(Nube::Dentro& d, DWORD& codigo) {           // opens the connection; the handles stay in d so that it can be cut from outside
    codigo = 0; const char* dir = getenv("RED_SALAS"); std::string s = dir ? dir : "https://salas.60frames.app", camino; const bool tls = !s.compare(0, 8, "https://"); s = s.substr(tls ? 8 : 7); int puerto = tls ? 443 : 80; if (const size_t k = s.find(':'); k != s.npos) puerto = atoi(s.c_str() + k + 1), s = s.substr(0, k);
    { std::lock_guard<std::mutex> l(d.m); if (d.fin) return false; camino = d.camino; } const std::wstring host(s.begin(), s.end()), ruta(camino.begin(), camino.end());
    HINTERNET con = WinHttpConnect(d.ses, host.c_str(), (INTERNET_PORT)puerto, 0), pet = con ? WinHttpOpenRequest(con, L"GET", ruta.c_str(), 0, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, tls ? WINHTTP_FLAG_SECURE : 0) : 0;
    { std::lock_guard<std::mutex> l(d.m); d.con = con; d.pet = pet; if (d.fin || !pet) { d.suelta(); return false; } }
    bool va = WinHttpSetOption(pet, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, 0, 0) && WinHttpSendRequest(pet, WINHTTP_NO_ADDITIONAL_HEADERS, 0, 0, 0, 0, 0) && WinHttpReceiveResponse(pet, 0); DWORD n = sizeof codigo; if (va) WinHttpQueryHeaders(pet, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &codigo, &n, 0);
    HINTERNET ws = va && codigo == 101 ? WinHttpWebSocketCompleteUpgrade(pet, 0) : 0; std::lock_guard<std::mutex> l(d.m); if (!ws || d.fin) { if (ws) WinHttpCloseHandle(ws); d.suelta(); return false; } if (d.pet) WinHttpCloseHandle(d.pet), d.pet = 0; d.ws = ws; d.va.clear(); d.viene.clear(); return true;
}
// One thread listens (and calls again if it is cut) and another one sends: the game never waits for the network
static void escucha(std::shared_ptr<Nube::Dentro> d) {
    int fallos = 0; for (;;) { DWORD codigo; const bool cola = d->camino.find("/any") != std::string::npos; if (entra(*d, codigo)) { fallos = 0; { std::lock_guard<std::mutex> l(d->m); d->estado = cola ? Nube::COLA : Nube::SALA; d->desde = ya(); }
            char b[1024]; DWORD usado = 0; std::string sala; for (;;) { DWORD n = 0; WINHTTP_WEB_SOCKET_BUFFER_TYPE t; if (WinHttpWebSocketReceive(d->ws, b + usado, sizeof b - 1 - usado, &n, &t)) break; if (t == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) break;
                usado += n; if (t == WINHTTP_WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE || t == WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE) { if (usado > 900) break; continue; }
                if (t == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE) { b[usado] = 0; char c[16] = ""; if (cola && sscanf(b, "{\"sala\":\"%10[A-Z2-9]\"}", c) == 1 && strlen(c) == 10) { sala = c; break; } } else { std::lock_guard<std::mutex> l(d->m); if (d->viene.size() < 200) d->viene.emplace_back(b, b + usado); } usado = 0; }
            std::lock_guard<std::mutex> l(d->m); d->suelta(); if (d->fin) break; d->estado = Nube::LLAMANDO; if (!sala.empty()) { d->camino = "/race/" + sala + "?v=1&id=" + d->id; continue; }      // there is someone now: to their room
        } else { std::lock_guard<std::mutex> l(d->m); if (d->fin) break; if (codigo == 426 || codigo == 409) { d->estado = codigo == 426 ? Nube::VIEJA : Nube::LLENA; break; } if (++fallos > 1) d->estado = Nube::SIN_LINEA; }
        if (d->para(fallos ? std::min(8, 1 << fallos) : .5)) break; }
}
static void envia(std::shared_ptr<Nube::Dentro> d) {
    for (;;) { std::vector<char> q; HINTERNET ws; { std::unique_lock<std::mutex> l(d->m); d->cv.wait(l, [&] { return d->fin || !d->va.empty(); }); if (d->va.empty() || !d->ws) { if (d->fin) { if (d->ws) { WinHttpWebSocketShutdown(d->ws, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, 0, 0); l.unlock(); Sleep(200); l.lock(); } d->suelta(); d->vacio = true; d->cv.notify_all(); return; } d->va.clear(); continue; }      // without this wait, closing loses the goodbye
        q = d->va.front(); d->va.pop_front(); ws = d->ws; }
        WinHttpWebSocketSend(ws, WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE, q.data(), (DWORD)q.size()); }
}
void Nube::abre(const std::string& codigo, int etapa) {
    cierra(); auto d = std::make_shared<Dentro>(); LARGE_INTEGER q; QueryPerformanceCounter(&q); char b[80]; snprintf(b, 80, "%08x%08x", (unsigned)(q.QuadPart * 2654435761u), (unsigned)(GetCurrentProcessId() * 40503u ^ GetTickCount())); d->id = b; if (!codigo.empty()) snprintf(b, 80, "/race/%s?v=1&id=%s", codigo.c_str(), d->id.c_str()); else snprintf(b, 80, "/race/any?v=1&e=%d&id=%s", etapa, d->id.c_str()); d->camino = b;
    d->ses = WinHttpOpen(L"OUTRUMP/2.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0); if (d->ses) WinHttpSetTimeouts(d->ses, 5000, 5000, 5000, 5000); d_ = d; std::thread(escucha, d).detach(); std::thread(envia, d).detach();
}
void Nube::cierra() {                                          // lets the last thing that was sent go out (a third of a second at most) and cuts
    if (!d_) return; { std::unique_lock<std::mutex> l(d_->m); d_->fin = true; d_->cv.notify_all(); d_->cv.wait_for(l, std::chrono::milliseconds(350), [&] { return d_->vacio; }); d_->suelta(); } d_.reset();
}
Nube::Estado Nube::estado() const { if (!d_) return CERRADA; std::lock_guard<std::mutex> l(d_->m); return d_->estado; }
double Nube::dentro() const { if (!d_) return 0; std::lock_guard<std::mutex> l(d_->m); return d_->estado == SALA ? ya() - d_->desde : 0; }
void Nube::manda(const void* b, int n) { if (!d_) return; std::lock_guard<std::mutex> l(d_->m); if (d_->estado != SALA || d_->va.size() > 30) return; d_->va.emplace_back((const char*)b, (const char*)b + n); d_->cv.notify_all(); }
int Nube::recibe(void* b, int n) { if (!d_) return -1; std::lock_guard<std::mutex> l(d_->m); if (d_->viene.empty()) return -1; const auto q = std::move(d_->viene.front()); d_->viene.pop_front(); const int k = std::min(n, (int)q.size()); memcpy(b, q.data(), k); return (int)q.size() > n ? n + 1 : k; }
