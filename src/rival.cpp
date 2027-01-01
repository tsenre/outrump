// SPDX-License-Identifier: GPL-3.0-or-later
#include "rival.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
static const double AVANZA = .0046234;                        // advance per step and unit of speed
static double ya() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static inline int g16(const uint8_t* p) { return p[0] << 8 | p[1]; }
void Rastro::pon(int t, const Muestra& q) {
    if (t < 0 || t > 60000) return; if (etapa0 < 0) etapa0 = q.etapa; while ((int)m.size() < t) m.push_back(m.empty() ? q : m.back());
    if ((int)m.size() == t) m.push_back(q); else m[t] = q;
    const int k = Rival::fase(q.etapa) - Rival::fase(etapa0) - 1 + Rival::fase(etapa0) % 4; if (q.etapa != etapa0 && k >= 0 && k < 4 && metas[k] < 0) metas[k] = t;
}
bool Rastro::en(double t, double& avance, double& x, int& vel, int& etapa, bool& golpe) const {
    if (m.empty()) return false; const int n = (int)m.size() - 1; t = std::max(0., t); const int i = std::min(n, (int)t); const Muestra &a = m[i], &b = m[std::min(n, i + 1)]; const double q = t - i; etapa = a.etapa; vel = a.vel; golpe = a.golpe; avance = a.avance / 65536.; x = a.x;
    if (i < n) { avance += a.etapa == b.etapa ? (b.avance - a.avance) / 65536. * q : a.vel * AVANZA * q; if ((a.x < 0) == (b.x < 0)) x += (b.x - a.x) * q; return true; }
    if (!entera && q > 45) vel = 0;                            // nothing more is known about it
    avance += a.vel * AVANZA * (entera ? q : std::min(q, 45.)); if (n && !entera) { const double d = std::clamp((double)(a.x - m[n - 1].x), -24., 24.), y = x + d * std::min(q, 5.); if ((y < 0) == (x < 0)) x = y; } return true;
}
double Rastro::lejos() const { return m.empty() ? 0 : Rival::fase(m.back().etapa) * 1424. + m.back().avance / 65536.; }
bool Rastro::lee(const std::string& f) {
    borra(); FILE* h = fopen(f.c_str(), "rb"); if (!h) return false; char c[4]; int32_t n[3]; bool va = fread(c, 1, 4, h) == 4 && !memcmp(c, "GHO1", 4) && fread(n, 4, 3, h) == 3 && n[2] > 0 && n[2] < 60000; std::vector<Muestra> q; if (va) { q.resize(n[2]); va = fread(q.data(), sizeof(Muestra), q.size(), h) == q.size(); } fclose(h); if (!va) return false;
    for (size_t i = 0; i < q.size(); i++) pon((int)i, q[i]); etapa0 = n[0]; entera = n[1]; if (entera) metas[3] = n[2] - 1; return true;
}
bool Rastro::guarda(const std::string& f) const {
    const std::string t = f + ".tmp"; FILE* h = fopen(t.c_str(), "wb"); if (!h) return false; const int32_t n[3] = {etapa0, entera, (int32_t)m.size()}; bool va = fwrite("GHO1", 1, 4, h) == 4 && fwrite(n, 4, 3, h) == 3 && fwrite(m.data(), sizeof(Muestra), m.size(), h) == m.size(); va = !fclose(h) && va; if (!va) { remove(t.c_str()); return false; } remove(f.c_str()); return !rename(t.c_str(), f.c_str());
}
std::string Rival::fichero(const std::string& raiz, int etapa, bool original) { char b[60]; snprintf(b, 60, "/ghosts/stage_%02d%s.gho", fase(etapa) + 1, original ? "_1989" : ""); return raiz + b; }
void Rival::empieza(int modo, const std::string& raiz, bool original) {
    acaba(); nube_ = modo == NUBE; modo_ = nube_ ? (int)RED : modo; raiz_ = raiz; original_ = original; continua_ = corre_ = solo_ = espero_ = manda_ = perdido_ = golpe_ = dado_ = false; start_ = true; error_.clear(); yo_.borra(); el_.borra(); su_ = mi_ = Paquete(); s0_ = paso_ = tramo_ = -1; dichas_ = 0; f_ = t0_ = 0; di_.clear(); diHasta_ = 0; suelta_ = 0;
    red_.nube(nube_); mi_.papel = nube_ ? (uint8_t)sala : 0; cogida_ = false; if (nube_) { if (sala) red_.porNube(codigo(sala == 2 ? amigo : placa), 0); } else if (modo_ == RED) red_.abre(dir, error_);
}
void Rival::acaba() { if (modo_ == RED) { mi_.fuera = 2; mi_.corre = mi_.listo = 0; for (int k = 0; k < 3; k++) if (red_.hay()) red_.manda(mi_); red_.cierra(); } modo_ = MAQUINA; }
std::string Rival::valePlaca(const char* t) {                  // what comes from outside: three or four letters or digits, and nothing ugly
    std::string s; for (int k = 0; k < 4 && (k < 3 || t[k]); k++) { if (!((t[k] >= 'A' && t[k] <= 'Z') || (t[k] >= '0' && t[k] <= '9'))) return ""; s += t[k]; } for (const char* q : {"KKK", "NIG", "FAG", "CUM", "FUK", "FUC", "FCK", "SHIT", "CUNT", "DICK", "COCK", "RAPE", "NAZI", "1488", "PUTA"}) if (s.find(q) != s.npos) return ""; return s;
}
std::string Rival::codigo(const std::string& p) {             // the room is named after the plate. The server takes 10 letters, A to Z and 2 to 9; those of the queue never have an O: they cannot clash
    std::string s = "RO"; for (int k = 0; k < 4; k++) { const int c = k < (int)p.size() ? p[k] : 0, n = c >= '0' && c <= '9' ? 26 + c - '0' : c >= 'A' && c <= 'Z' ? c - 'A' : 36; s += (char)('A' + n / 6); s += (char)('A' + n % 6); } return s;
}
std::string Rival::mia() const { return modo_ == RED ? placa : ""; }
std::string Rival::matricula() const { if (modo_ == FANTASMA) return manda_ && corre_ ? placa : ""; return modo_ == RED && !solo_ && junto() && su_.fuera < 2 ? valePlaca(su_.placa) : ""; }
void Rival::di(const std::string& s, int color, double seg) { di_ = s; diColor_ = color; diHasta_ = ya() + seg; }
bool Rival::puedo(const Placa& p) {
    if (modo_ != RED || !corre_ || !manda_ || !junto() || el_.entera || su_.fuera || fase(g16(p.ram2 + 0x38)) % 4 != 3 || g16(p.ram2 + 6) < 1385) return true;
    if ((int)el_.m.size() > t()) { desdeFrena_ = 0; return true; } const double n = ya(); if (!desdeFrena_) desdeFrena_ = n; frena_ += n - desdeFrena_; desdeFrena_ = n; if (frena_ > .35) return true; envia(p); return false;
}
void Rival::antes(Placa& p, const Mandos& m) {
    const bool st = m.start && !start_; start_ = m.start; if (!espero_) return; if (cola() && red_.nadie()) red_.porNube("", tramo_);      // the one it was paired with does not show up: back to the queue
    if (st && f_ - desde_ > 60) { solo_ = true; suelta(p); if (cola()) red_.cierra(); return; }      // does not want to wait: races against the machine
    if (!junto()) return; if (red_.mando()) { if (suelta_) { if (ya() >= suelta_) suelta(p); } else if (su_.listo && su_.tramo == tramo_) { suelta_ = ya() + std::min(.25, red_.vuelta() / 2); mi_.sale = 1; for (int k = 0; k < 2; k++) envia(p); } }      // the one in charge gives notice and starts when it reckons that the notice has arrived
    else if (su_.sale && su_.tramo == tramo_ && su_.t < 120) suelta(p);
}
void Rival::suelta(Placa& p) { espero_ = false; p.espera = false; sale_ = f_; suelta_ = 0; mi_.listo = 0; dado_ = true; }
void Rival::salida(Placa& p) {
    if (continua_ && modo_ == RED && tramo_ >= 0) { continua_ = false; corre_ = true; mi_.fuera = 0; return; }      // put in another coin: the same leg goes on, with the clock running
    continua_ = false; corre_ = true; t0_ = f_; paso_ = -1; dichas_ = 0; frena_ = desdeFrena_ = 0; tramo_ = g16(p.ram2 + 0x38); yo_.borra(); golpe_ = false; mi_.fuera = mi_.acaba = 0; for (int& q : mi_.metas) q = -1;
    if (modo_ == FANTASMA) { manda_ = el_.lee(fichero(raiz_, tramo_, original_)); if (manda_) di("RACING YOUR BEST RUN", 0, 4); else di("NO GHOST YET, SET A TIME", 1, 4); }
    else if (modo_ == RED) { el_.borra(); manda_ = !solo_ && junto(); perdido_ = false; if (su_.tramo == tramo_) for (int k = std::min(su_.ultima, (int)Paquete::ULTIMAS - 1); k >= 0; k--) el_.pon(su_.ultima - k, su_.m[k]); }
    // Both start from the same place: the other one begins where the game puts the blue car and goes to its own line little by little
    p.ajeno = Placa::Ajeno(); p.ajeno.x = (int16_t)g16(p.ram2 + 0x50); dx_ = (int16_t)g16(p.ram + 0x3f02) - (int16_t)p.xAjena(); 
}
void Rival::compara() {                                       // when both have crossed a checkpoint, how far apart they are
    while (dichas_ < 4) { const int a = yo_.metas[dichas_], b = el_.metas[dichas_]; if (a < 0 && b < 0 && fase(yo_.etapa0) % 4 > dichas_) { dichas_++; continue; } if (a < 0 || b < 0) return; dichas_++; char s[40]; const double d = std::abs(a - b) / 30.; if (d < .017) di("NECK AND NECK", 1, 3.5); else { snprintf(s, 40, a < b ? "%.1f S AHEAD" : "%.1f S BEHIND", d); di(s, a < b ? 0 : 3, 3.5); } }
}
void Rival::fin(Placa& p, bool entera) {
    corre_ = false; p.ajeno.manda = false; yo_.entera = entera; if (entera && !yo_.m.empty()) { yo_.metas[3] = (int)yo_.m.size() - 1; mi_.acaba = 1; } if (manda_) compara();
    if (modo_ == MAQUINA && raiz_.empty()) return; if (yo_.m.size() < 90) return; const std::string f = fichero(raiz_, tramo_, original_); Rastro v; const bool hay = v.lee(f);      // the best one of each leg is kept, whoever it races against
    if (hay && (v.entera != entera ? v.entera : entera ? v.m.size() <= yo_.m.size() : v.lejos() >= yo_.lejos())) return; if (yo_.guarda(f) && entera) { const double s = yo_.m.size() / 30.; char b[48]; snprintf(b, 48, "NEW BEST  %d:%04.1f", (int)s / 60, std::fmod(s, 60)); di(b, 0, 5); }
}
void Rival::despues(Placa& p) {
    f_++; const int s = g16(p.ram + 0x80c), et = g16(p.ram2 + 0x38); const bool entra = s != s0_;
    if (entra && s == 11 && modo_ == RED && !continua_) { tramo_ = et; espero_ = true; solo_ = false; p.espera = true; desde_ = f_; suelta_ = 0; mi_.sale = 0; mi_.fuera = 0; mi_.acaba = 0; mi_.t = 0; dado_ = false; for (int& q : mi_.metas) q = -1; mi_.ultima = -1; mi_.corre = 0; yo_.borra(); if (cola() && !junto()) red_.porNube("", tramo_); }
    if (entra && s == 14) salida(p); else if (entra && s0_ == 14 && corre_) { if (s == 21) { fin(p, false); continua_ = true; mi_.fuera = 1; } else fin(p, s == 15 || s == 19); }
    if (entra && s < 2) { continua_ = false; if (mi_.corre || mi_.fuera) mi_.fuera = 2; if (espero_) { espero_ = false; p.espera = false; } if (cola() && red_.llamando()) { envia(p); red_.cierra(); } } s0_ = s;
    const int paso = g16(p.ram + 0xb5a); if (corre_ && s == 14 && paso != paso_) { paso_ = paso; const int n = t(); Muestra q; q.etapa = (int16_t)et; q.x = (int16_t)g16(p.ram2 + 0x50); q.avance = g16(p.ram2 + 6) << 16 | g16(p.ram2 + 8); q.vel = (uint16_t)std::max<int>(0, (int16_t)g16(p.ram + 0x8c6)); q.golpe = g16(p.ram + 0x40c4) == 0xaf3e; q.turbo = p.in.turbo; yo_.pon(n, q);
        if (manda_) { auto& A = p.ajeno; int e = 0, v = 0; bool g = false; double av = 0, x = 0; const double pide = modo_ == RED && !el_.entera ? std::min(n + 1., (double)el_.m.size() - 1 + 15) : n + 1.;
            if (el_.en(pide, av, x, v, e, g)) { if (modo_ == RED && su_.fuera) v = 0; A.fantasma = modo_ == FANTASMA; A.etapa = e; A.avance = av; A.x = x; A.vel = v; const double w = std::clamp(1 - (n - 45) / 120., 0., 1.); A.dx = dx_ * w * w * (3 - 2 * w); A.manda = true; if (g && !golpe_ && std::fabs(A.dif) < 45) p.ram[0x3f31] |= 0x80; golpe_ = g;
                const int k = fase(et) % 4, c = el_.metas[k]; A.delante = c < 0 || c > n + 1 ? -1 : c < n + 1 ? 1 : modo_ == RED && !red_.mando() ? 1 : -1; } compara(); } else p.ajeno.manda = false; }
    if (modo_ == RED) envia(p);
}
void Rival::envia(const Placa& p) {
    (void)p; for (int k = 0; k < 4; k++) mi_.placa[k] = k < (int)placa.size() ? placa[k] : 0; mi_.listo = espero_; mi_.corre = corre_; mi_.tramo = (int16_t)tramo_; mi_.t = (int)(f_ - (corre_ ? t0_ : dado_ ? sale_ : f_)); for (int k = 0; k < 4; k++) mi_.metas[k] = yo_.metas[k]; const int n = (int)yo_.m.size(); mi_.ultima = n - 1; for (int k = 0; k < Paquete::ULTIMAS; k++) mi_.m[k] = k < n ? yo_.m[n - 1 - k] : Muestra(); red_.manda(mi_);
}
void Rival::sigue(const Placa& p) {
    if (modo_ != RED) return; (void)p; Paquete q; while (red_.recibe(q)) { if (q.papel == 1 && mi_.papel == 1) { if (red_.dentro() > 3) { red_.olvida(); continue; } cogida_ = true; red_.cierra(); return; }      // two with the same plate: the room belongs to the one who was there
        if (q.t < 0 || q.tramo < -1 || q.tramo > 27 || q.ultima > 60000) continue; if (q.tramo == su_.tramo && q.ultima < su_.ultima && q.corre && su_.corre) continue;      // it arrives late
        for (auto& m : q.m) m.etapa = std::clamp<int16_t>(m.etapa, 0, 27), m.vel = std::min<uint16_t>(m.vel, 600), m.avance = std::clamp(m.avance, 0, 1500 << 16), m.x = std::clamp<int16_t>(m.x, -2000, 2000);
        su_ = q; if ((corre_ || mi_.acaba) && q.tramo == tramo_ && (q.corre || q.acaba || q.fuera)) { const int n = (int)el_.m.size(); for (int k = Paquete::ULTIMAS - 1; k >= 0; k--) if (q.ultima - k >= std::max(0, n - Paquete::ULTIMAS)) el_.pon(q.ultima - k, q.m[k]); for (int k = 0; k < 4; k++) if (q.metas[k] >= 0 && q.metas[k] < 60000) el_.metas[k] = q.metas[k]; el_.entera = q.acaba; if (mi_.acaba && !espero_ && !solo_) compara(); } }
    if (!corre_ || solo_) return; const bool j = junto() && su_.fuera < 2; if (manda_ && !j) { manda_ = false; perdido_ = true; di(su_.fuera == 2 ? "THE OTHER DRIVER LEFT" : "CONNECTION LOST", 3, 4); } else if (!manda_ && j && su_.tramo == tramo_ && su_.corre) { manda_ = true; if (perdido_) di("RIVAL IS BACK", 0, 3); perdido_ = false; }
}
Rival::Aviso Rival::aviso() const {
    Aviso a; if (modo_ == RED && !error_.empty()) { a.a = error_; a.color = 3; return a; } const Nube::Estado q = nube_ ? red_.estado() : Nube::CERRADA; const bool mal = q == Nube::LLENA || q == Nube::VIEJA || q == Nube::SIN_LINEA || cogida_;
    const std::string busca = !nube_ ? "LOOKING FOR THE OTHER PC" : cogida_ || (q == Nube::LLENA && sala == 1) ? "PLATE " + placa + " IS IN USE, CHANGE YOURS" : q == Nube::LLENA ? "ROOM " + amigo + " IS FULL" : q == Nube::VIEJA ? "UPDATE THE GAME TO PLAY ONLINE" : q == Nube::SIN_LINEA ? "THE SERVER DOES NOT ANSWER" : sala == 1 ? "ROOM " + placa + " IS OPEN FOR YOUR FRIEND" : sala ? "WAITING FOR " + amigo + " TO OPEN THE ROOM" : "LOOKING FOR ANOTHER DRIVER";
    if (espero_ && f_ - desde_ > 20) { if (!junto()) a.a = busca; else if (su_.tramo != tramo_ && su_.listo) a.a = "THE OTHER DRIVER IS AT ANOTHER STAGE"; else a.a = "WAITING FOR THE OTHER DRIVER"; a.b = "PUSH START TO RACE WITHOUT WAITING"; a.color = mal && !junto() ? 3 : 1; return a; }
    if (modo_ == RED && tramo_ < 0 && !cola() && ya() > diHasta_) { a.a = junto() ? nube_ ? "OTHER DRIVER CONNECTED" : "OTHER PC CONNECTED" : busca; a.color = junto() ? 0 : mal ? 3 : 1; return a; }
    if (ya() < diHasta_) { a.a = di_; a.color = diColor_; a.grande = di_.size() < 14; } return a;
}
