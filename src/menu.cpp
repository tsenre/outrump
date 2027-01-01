// SPDX-License-Identifier: GPL-3.0-or-later
#include "menu.h"
#include "version.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
static const int MARGEN[3] = {0, 53, 126}; static const char* FORMATO[3] = {"4:3", "16:9", "21:9"};
static const int PAGINAS = 6;
static const int PASOS = 28; static const uint32_t PASO[PASOS] = {0xd60dbf3au, 0x5c023320u, 0x3a011f44u, 0x573bd273u, 0x77a48177u, 0xc9d84ec5u, 0xf8f6cc7bu, 0xcb37f216u, 0x259f8412u, 0x47927e52u, 0xe450738bu, 0xe9abf693u, 0x69d9f5dbu, 0xdbd6994fu, 0xc7bf0a21u, 0x82ea7e80u, 0x8eb247a4u, 0x29572df1u, 0x21bd420du, 0x4e887ca7u, 0x987a8722u, 0x8bc0f790u, 0x35339a2eu, 0xc8c34d1du, 0xe9c0608eu, 0x47edcf7eu, 0x277d7bedu, 0x831bfd2eu};      // see escribe
static bool paso(const std::string& s) { uint32_t v = 2166136261u; for (char c : s) v = (v ^ (uint8_t)c) * 16777619u; return !s.empty() && s.size() <= PASOS && (v ^ v >> 15) == PASO[s.size() - 1]; }
static const char* CIUDAD[16] = {"NEW YORK", "WASHINGTON", "PITTSBURGH", "INDIANAPOLIS", "CHICAGO", "ST LOUIS", "MEMPHIS", "ATLANTA", "MIAMI", "NEW ORLEANS", "SAN ANTONIO", "DALLAS", "OKLAHOMA CITY", "DENVER", "GRAND CANYON", "LOS ANGELES"};
void Opciones::lee(const std::string& f) {
    FILE* h = fopen(f.c_str(), "r"); if (!h) return; char l[1200];
    while (fgets(l, sizeof l, h)) {
        char n[32]; int v; std::string s = l; while (!s.empty() && (uint8_t)s.back() < 32) s.pop_back();
        if (s.compare(0, 6, "rom = ") == 0) { rom = s.substr(6); continue; }
        char q[5]; if (sscanf(l, "plate = %4[A-Z0-9]", q) == 1) { if (strlen(q) > 2) placa = (std::string(q) + "_").substr(0, 4), elegida = true; continue; } if (sscanf(l, "friend = %4[A-Z0-9]", q) == 1) { if (strlen(q) > 2) amigo = (std::string(q) + "_").substr(0, 4); continue; }
        if (sscanf(l, " %31[^= ] = %d", n, &v) != 2) continue;
        auto pon = [&](const char* q, int& d, int tope) { if (!strcmp(n, q) && v >= 0 && v <= tope) d = v; };
        pon("game", juego, 1); pon("aspect", formato, 2); pon("smooth", suave, 1); pon("crt", tubo, 1); pon("fullscreen", completa, 1); pon("volume", volumen, 10); pon("rival", rival, 3); pon("room", sala, 99); }
    fclose(h);
}
void Opciones::guarda(const std::string& f) const {
    FILE* h = fopen(f.c_str(), "w"); if (!h) return;
    fprintf(h, "game = %d\naspect = %d\nsmooth = %d\ncrt = %d\nfullscreen = %d\nvolume = %d\n", juego, formato, suave, tubo, completa, volumen);
    if (!rom.empty()) fprintf(h, "rom = %s\n", rom.c_str());
    if (rival) fprintf(h, "rival = %d\n", rival);
    if (sala) fprintf(h, "room = %d\n", sala);
    if (elegida && placa.find('_') > 2) fprintf(h, "plate = %s\n", limpia(placa).c_str()); if (amigo.find('_') > 2) fprintf(h, "friend = %s\n", limpia(amigo).c_str());
    fclose(h);
}
// Each logo comes from the title screen of its game: run a second machine, without sound, until it has stayed still for a moment
bool Menu::sacaLogo(int k) {
    Placa& p = k ? *b_ : *a_; Imagen& logo_ = this->logo_[k]; std::vector<uint32_t>& im_ = this->im_[k]; Vista w; w.m = &p.vm; auto es = [](const Trozo& t) { return (t.banco == 1 && t.dir == 0x3c41) || (t.banco == 3 && t.dir == 0xd220); }; int van = 0; p.sordo = p.aparte = true;
    for (int f = 0; f < 4000 && van < 60; f++) { p.cuadro(Mandos()); ::lista(p.vm.spr, w.spr); van = std::count_if(w.spr.begin(), w.spr.end(), es) >= 2 ? van + 1 : 0; }
    if (van < 60) return false;
    lineas(p.vm.road, w.road); for (int k = 0; k < 2; k++) { w.xs[k] = p.vm.text[0x74c + k]; w.ys[k] = p.vm.text[0x748 + k]; }
    w.spr.erase(std::remove_if(w.spr.begin(), w.spr.end(), [&](const Trozo& t) { return !es(t); }), w.spr.end()); p.vid.letras = false; p.vid.render(w, im_.data());
    int x0 = 320, x1 = -1, y0 = 224, y1 = -1; auto hay = [&](int x, int y) { return (p.vid.idx[y * 320 + x] & 0xfff) >= 0x800; };
    for (int y = 0; y < 224; y++) for (int x = 0; x < 320; x++) if (hay(x, y)) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
    if (x1 < x0) return false;
    logo_.w = x1 - x0 + 1; logo_.h = y1 - y0 + 1; logo_.px.assign(logo_.w * logo_.h, 0);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (hay(x, y)) logo_.px[(y - y0) * logo_.w + x - x0] = im_[y * 320 + x];
    return true;
}
// Drives by itself: inserts the coin, chooses and follows the centre of the road
static Mandos conduce(const Placa& p, int f) {
    Mandos m; m.moneda = f >= 60 && f < 160 && f % 32 < 12; m.start = f >= 200 && f < 1100 && f % 60 < 10; m.volante = 32; if (f <= 1100) return m;
    auto c = [&](int y) { return (int)(p.vm.road[0x200 + (p.vm.road[y] & 0x1ff)] & 0xfff) - 1620; };
    m.volante = (uint8_t)(int)(128 + std::max(-96., std::min(96., -.5 * c(196) - .25 * c(150)))); m.gas = 255; return m;
}
bool Menu::carga(const Rom& r, const Rom& n, const Datos& d) {
    a_.reset(new Placa); b_.reset(new Placa); for (auto& i : im_) i.assign((320 + 2 * Video::MAXM) * 224, 0xff000000); avisos.clear();
    for (int k = 0; k < 2; k++) { lim_[k].reset(new Placa); lim_[k]->carga(k ? n : r, k ? &d : nullptr); avisos += lim_[k]->avisos; (k ? *b_ : *a_) = *lim_[k]; if (!sacaLogo(k)) return false; }
    for (int k = 0; k < 2; k++) { const std::string f = k ? "voices/on.wav" : "menu/credits.wav"; if (auto* b = d.busca(f)) (k ? activa_ : warez_) = leeWav(*b, f, avisos); }
    gfx_ = r.gfx;
    static const char* U[7] = {"111.111.1551551.1551551.1661661.1661661.1771771.1777771..11111..", "..1111...155551.155111..1661111.1661661.1771771.1177771..111111.", "..1111...155551.155111..1661....1661....177111...177771...1111..", "..........1111...155551.1661111..166661..11177711777711..11111..", "........1111111.1551551.1666661.1661111.1771....1771.....11.....",
        "............11.....1551..1115511.1666661.1117711...1771.....11..", ".........11..11.155115511551661..116611..166177117711771.11..11."};      // the U, G and C of the game look like W, 6 and G; the lower case s and r of the signature go in [ and ]; + and % are missing
    for (int k = 0; k < 7; k++) for (int i = 0; i < 64; i++) for (int p = 0; p < 3; p++) { uint8_t& b = gfx_[p * 0x10000 + "UGC[]+%"[k] * 8 + i / 8]; int c = U[k][i] == '.' ? 0 : U[k][i] - '0', m = 128 >> i % 8; b = (uint8_t)(c >> p & 1 ? b | m : b & ~m); }
    if (escenas.empty()) escenas = {{0, 880, 2600}, {9, 880, 2600}, {17, 880, 2600}, {28, 1080, 2300}, {25, 880, 2600}};     // New York, Chicago, Miami, Los Angeles and Oklahoma City: no crashes, and both games side by side
    a_->vid = lim_[0]->vid; a_->vid.render(a_->vm, im_[0].data()); hilo_ = std::thread([this] { trabaja(); }); return true;
}
void Menu::abre(Opciones& o) { if (!libre_) o.juego = 1; escrito_.clear(); tecla_ = -9; aviso_ = gw_ = 0; vaa_ = (size_t)-1; fila_ = 0; panel_ = fin_ = 0; jugar_ = sale_ = cred_ = ayu_ = eli_ = false; edi_ = 0; velo_ = vela_ = vele_ = 0; x_ = .5; if (tres) { vista_ = 0; x_ = .5; x2_ = 1.05; for (double& q : foco_) q = .6; } reloj_ = 0; empieza(); }
// Each scene is a new game; until the start of the race it runs at full speed and is not shown
void Menu::empieza() {
    t_ = -1; f_ = 0; luz_ = gana_ = 0; hasta_ = escenas[esc_].hasta; adel_ = false; Placa* p[2] = {a_.get(), b_.get()};
    for (int k = 0; k < 2; k++) { *p[k] = *lim_[k]; p[k]->posicion = escenas[esc_].posicion; p[k]->aparte = true; p[k]->son.soloMusica(true); p[k]->vid.letras = false; sua_[k].reset(new Suave); sua_[k]->carga(p[k]->sub); }
}
void Menu::avanza() { f_++; Mandos m = conduce(*a_, f_); a_->cuadro(m); b_->cuadro(m); }
void Menu::trabaja() { std::unique_lock<std::mutex> l(mu_); for (;;) { cv_.wait(l, [&] { return pide_ != 0; }); if (pide_ < 0) return; l.unlock(); a_->vid.render(vis_[0], im_[0].data()); l.lock(); pide_ = 0; cv_.notify_all(); } }
Menu::~Menu() { if (!hilo_.joinable()) return; { std::unique_lock<std::mutex> l(mu_); cv_.wait(l, [&] { return pide_ == 0; }); pide_ = -1; } cv_.notify_all(); hilo_.join(); }
bool Menu::aLaPar() const { return !memcmp(a_->vm.road, b_->vm.road, sizeof a_->vm.road) && !memcmp(a_->vm.text + 0x740, b_->vm.text + 0x740, 32); }
void Menu::cuadro(const Opciones& o) {
    juegos(o); for (size_t i = 0; i + 1 < sal.size(); i += 2) {              // on top, the music of the credits (it loops) and the other sound
        double s = 0; if (!warez_.empty()) { gw_ += ((cred_ ? 1 : 0) - gw_) * .00006; if (gw_ > .001) { s += warez_[(size_t)vaw_] * 9500 * gw_; if (++vaw_ >= warez_.size()) vaw_ = 0; } }
        if (vaa_ < activa_.size()) s += activa_[vaa_++] * 13000;
        if (s != 0) for (int c = 0; c < 2; c++) sal[i + c] = (int16_t)std::max(-32768., std::min(32767., sal[i + c] + s)); }
}
void Menu::edita(const Opciones& o) { edi_ = 1; puesta_ = false; antes_ = sel_ == 3 ? o.amigo : o.placa; }
void Menu::acaba(Opciones& o) {          // the letters are in: three or four
    const size_t k = (sel_ == 3 ? o.amigo : o.placa).find('_'); if (k < 3) { edi_ = (int)k + 1; return; } edi_ = 0; if (sel_ == 3) puesta_ = true; else { o.elegida = true; if (vuelve_) sel_ = 3; vuelve_ = false; }
}
bool Menu::escribe(char c, Opciones& o) {
    if (placa(o) && !jugar_ && ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) { if (!edi_) edita(o); std::string& m = sel_ == 3 ? o.amigo : o.placa; if (edi_ == 1) m = "____"; m[edi_ - 1] = c; if (edi_ < 4) edi_++; else acaba(o); return true; }      // the plate can be typed too
    if (libre_ || jugar_ || sale_ || cred_ || ayu_ || eli_ || fila_) return false; if (reloj_ - tecla_ > 4) { escrito_.clear(); if (c == ' ') return false; }
    tecla_ = reloj_; if (escrito_.empty() && c == ' ') return true; if (paso(escrito_ + ' ')) { escrito_ += ' '; if (c == ' ') return true; } else if (c == ' ') return true;      // spaces can be skipped
    escrito_ = paso(escrito_ + c) ? escrito_ + c : paso(std::string(1, c)) ? std::string(1, c) : "";
    if (escrito_.size() == PASOS) { libre_ = true; escrito_.clear(); o.juego = 0; aviso_ = 4.5; vaa_ = 0; } return true;
}
void Menu::juegos(const Opciones& o) {
    sal.assign(2084, 0); const Escena& s = escenas[esc_]; if (a_->margen != MARGEN[o.formato]) { a_->ancho(MARGEN[o.formato]); b_->ancho(MARGEN[o.formato]); }
    if (t_ < 0) { auto t0 = std::chrono::steady_clock::now(); while (f_ < s.desde && std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < .009) avanza(); if (f_ < s.desde) return; }
    else if (f_ < hasta_ || adel_) { if (!adel_) avanza(); adel_ = false; if (!aLaPar() && hasta_ > f_ + 40) hasta_ = f_ + 40; }      // in 21:9 one of them sometimes loses a step (Miami): fade out and go to the next scene
    else { esc_ = (esc_ + 1) % (int)escenas.size(); empieza(); return; }
    t_++; toco_ = true; ahora_ = a_->cuadros; const uint16_t* via = a_->camino(); sua_[0]->nuevo(a_->vm, a_->cuadros, via); sua_[1]->nuevo(b_->vm, b_->cuadros, aLaPar() ? via : b_->camino());     // they run side by side: the road worked out for one is good for both
    if (tres && paso3d) paso3d(*b_, b_->camino(), t_ == 0);
    const std::vector<int16_t>& q = o.juego ? b_->son.sal : a_->son.sal; sal.resize(q.size()); double g = f_ > hasta_ - 60 || jugar_ || sale_ || cred_ ? 0 : aviso_ > 1.5 ? .3 : ayu_ ? .5 : 1;
    for (size_t i = 0; i < q.size(); i++) { gana_ += (g - gana_) * .00004; sal[i] = (int16_t)(q[i] * gana_); }
}
void Menu::prepara() { if (t_ < 0) return; if (toco_) { toco_ = false; if (!adel_) a_->prepara(); } else if (!adel_ && f_ < hasta_) { avanza(); adel_ = true; } }
void Menu::pulsa(Tecla t, Opciones& o) {
    if (jugar_ || sale_) return; if (cred_) { if (t == VALE || t == ATRAS) cred_ = false; return; } int d = t == IZQUIERDA ? -1 : t == DERECHA ? 1 : 0;
    const int hojas = PAGINAS - !tres;      // with the 3D version there is one more page of help
    if (ayu_) { if (d) pag_ = (pag_ + d + hojas) % hojas; else if (t == VALE || t == ATRAS || t == AYUDA) ayu_ = false; return; } if (t == AYUDA) { ayu_ = true; pag_ = pagVe_ = eli_ ? PAGINAS - 1 : 0; hoja_ = 1; return; }
    if (eli_ && edi_) { static const std::string L = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"; std::string& m = sel_ == 3 ? o.amigo : o.placa; char& c = m[edi_ - 1]; const int N = edi_ == 4 ? 37 : 36, k = c == '_' ? edi_ == 4 ? 36 : t == ARRIBA ? -1 : 36 : (int)L.find(c), v = t == ARRIBA ? 1 : t == ABAJO ? -1 : 0; if (v) c = (L + "_")[(k + v + N) % N]; if (d) edi_ = std::clamp(edi_ + d, 1, 4); if (t == VALE) { if (edi_ < 4) edi_++; else { acaba(o); if (puesta_) o.rival = 3, jugar_ = true; } } if (t == ATRAS) { if (m.find('_') < 3) m = antes_; edi_ = 0; vuelve_ = false; } return; }      // the letters of the plate
    if (eli_) { if (t == ARRIBA && sel_ > 0) sel_--; if (t == ABAJO && sel_ < 4) sel_++; if (t == ARRIBA || t == ABAJO || d) puesta_ = false; if (d && sel_ == 3) o.sala = (o.sala + d + 3) % 3; if (t == ATRAS) eli_ = false; if (t == VALE || (d && sel_ == 4)) { if (sel_ == 4 || (sel_ == 3 && o.sala == 2 && !puesta_)) edita(o); else if (sel_ == 3 && o.sala == 1 && !o.elegida) sel_ = 4, edita(o), vuelve_ = true; else o.rival = sel_, jugar_ = true; } return; }      // who to race against
    if (t == ARRIBA && fila_ > 0) fila_--; if (t == ABAJO && fila_ < 9) fila_++;
    if (t == ATRAS) { if (fila_) fila_ = 0; else sale_ = true; } if (t == VALE) { if (fila_ == 9) sale_ = true; else if (fila_ == 7) { ayu_ = true; pag_ = pagVe_ = 0; hoja_ = 1; } else if (fila_ == 8) { cred_ = true; rueda_ = vaw_ = 0; } else if (tres && o.juego && o.hd) { eli_ = true; puesta_ = false; sel_ = o.rival; } else if (o.juego || libre_) jugar_ = true; } if (fila_ && !libre_) o.juego = 1; if (!d) return;
    auto gira = [&](int& v, int n) { v = (v + d + n) % n; };
    switch (fila_) { case 0: if (tres) { const int c = std::max(0, std::min(2, (o.juego ? o.hd ? 0 : 1 : 2) + d)); o.juego = c < 2; o.hd = !c; } else o.juego = d > 0; break; case 1: gira(o.formato, 3); break; case 2: o.suave ^= 1; break; case 3: o.tubo ^= 1; break; case 4: o.completa ^= 1; break; case 5: o.volumen = std::max(0, std::min(10, o.volumen + d)); break; case 6: o.etapa--; gira(o.etapa, 16); o.etapa++; break; }
}
static uint32_t tono(uint32_t c, double k) { if (k >= 1) return c; if (k <= 0) return 0xff000000; int q = (int)(k * 256); return (255 - ((255 - (c >> 24)) * q >> 8)) << 24 | ((c & 0xff00ff) * q >> 8 & 0xff00ff) | ((c & 0xff00) * q >> 8 & 0xff00); }
static uint32_t mez(uint32_t a, uint32_t b, double k) { const uint32_t c = (tono(a, 1 - k) & 0xffffff) + (tono(b, k) & 0xffffff); if ((a & b) >> 24 == 255) return 0xff000000 | c; const int q = (int)(std::max(0., std::min(1., k)) * 256); return ((a >> 24) * (256 - q) + (b >> 24) * q) >> 8 << 24 | c; }
// The 8x8 letters of the game itself, in the colours of the menu: 0 gold, 1 white, 2 grey, 3 red
void Menu::letras(uint32_t* o, int x, int y, const std::string& s, int color, int e) const {
    static const uint32_t C[4][2] = {{0xfffff080, 0xffff9000}, {0xffffffff, 0xffb8c8f0}, {0xff98a0b0, 0xff687080}, {0xffff8070, 0xffe01818}};
    for (size_t i = 0; i < s.size(); i++, x += 8 * e) { int c = (uint8_t)s[i]; if (c == ':') { letras(o, x, y - 4 * e, ".", color, e); c = '.'; } else if (c && c < 5) c = "\0;:=<"[c]; else if (c == 's' || c == 'r') c = c == 's' ? '[' : ']'; if (c <= 32 || c > 95) continue;
        for (int v = 0; v < 8 * e; v++) for (int u = 0; u < 8 * e; u++) { int n = 0; for (int p = 0; p < 3; p++) n |= (gfx_[p * 0x10000 + c * 8 + v / e] >> (7 - u / e) & 1) << p; int X = x + u, Y = y + v;
            if (n && X >= 0 && X < W && Y >= 0 && Y < 224) o[Y * W + X] = n == 1 ? 0xff000000 : mez(C[color][0], C[color][1], (v / e - 1) / 5. > 1 ? 1 : std::max(0., (v / e - 1) / 5.)); } }
}
void Menu::estampa(uint32_t* o, const Imagen& g, double cx, double cy, double k, double luz) const {     // like the chip: scales by skipping pixels, without blurring
    int w = (int)(g.w * k), h = (int)(g.h * k), x0 = (int)(cx - w / 2.), y0 = (int)(cy - h / 2.);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { uint32_t c = g.px[(int)((y + .5) / k) * g.w + (int)((x + .5) / k)]; int X = x0 + x, Y = y0 + y; if (c >> 24 && X >= 0 && X < W && Y >= 0 && Y < 224) o[Y * W + X] = tono(c, luz); }
}
// Help: five pages, turned with the arrows. Each line: colour (0 gold, 1 white, 2 grey) and text, 38 letters at most; or an action with its keys and buttons, separated by |
struct Renglon { int color; const char *t, *teclas, *botones; };
static const struct { const char* titulo; int alto; std::vector<Renglon> r; } HOJAS[PAGINAS] = {
    {"CONTROLS", 17, {{2, "", "KEYBOARD", "GAMEPAD"}, {1, "STEER", "\1|\2", "L STICK"}, {1, "ACCELERATE", "\4", "R TRIGGER"}, {1, "BRAKE", "\3", "L TRIGGER"}, {1, "THRUSTERS", "SPACE", "A"}, {1, "GEAR LOW/HIGH", "CTRL|Z", "X|RB"}, {1, "INSERT COIN", "5", "BACK"}, {1, "START", "1|ENTER", "START"}, {2, "ANY XBOX COMPATIBLE GAMEPAD WORKS"}}},
    {"DURING THE GAME", 17, {{1, "PAUSE", "P"}, {1, "BACK TO THE MENU", "ESC"}, {1, "VOLUME", "+|-"}, {1, "MUTE", "M"}, {1, "PICTURE, CRT OR PIXELS", "F2"}, {1, "MOTION, SMOOTH OR ORIGINAL", "F3"}, {1, "4:3, 16:9 OR 21:9", "F4"}, {1, "NEW ART AND VOICES ON/OFF", "F6"}, {1, "FULL SCREEN OR WINDOW", "F11"}}},
    {"THE RACE", 11, {{0, "START"}, {1, "INSERT A COIN, PUSH START AND CHOOSE"}, {1, "MANUAL OR AUTOPILOT, THE AUTO GEARBOX"}, {0, "GOAL"}, {1, "NEW YORK TO LOS ANGELES IN 16 STAGES"}, {0, "BATTERY"}, {1, "BAT% IS YOUR TIME. EVERY CHECKPOINT"}, {1, "GIVES YOU MORE. AT ZERO IT IS OVER"}, {0, "THRUSTERS"}, {1, "TAP FOR A BOOST, DO NOT HOLD. IF YOU"}, {1, "OVERHEAT THEM, LET THEM COOL DOWN"}}},
    {"RIVAL AND GARAGE", 11, {{0, "THE RIVAL"}, {1, "BEAT HIM TO CHICAGO, MIAMI, OKLAHOMA"}, {1, "CITY AND LOS ANGELES, OR THE GIRL"}, {1, "LEAVES WITH HIM. WIN THE NEXT LEG"}, {1, "TO GET HER BACK"}, {0, "THE GARAGE"}, {1, "AFTER STAGES 4, 8 AND 12, PICK A PART"}, {1, "BATTERY, TIRES OR THRUSTERS"}, {0, "THE END"}, {1, "THERE ARE TWO. IT DEPENDS ON HER"}}},
    {"THE MENU", 11, {{0, "\1 \2 COMPARE"}, {1, "THE SAME ROAD IN 1989 AND IN 2026"}, {0, "ASPECT RATIO"}, {1, "4:3 IS THE ARCADE. WIDER SHOWS MORE"}, {0, "MOTION"}, {1, "SMOOTH, OR 30 FPS LIKE THE ARCADE"}, {0, "PICTURE"}, {1, "AN OLD CRT SCREEN, OR CLEAN PIXELS"}, {0, "START AT"}, {1, "BEGIN THE RACE ON ANY OF 16 STAGES"}}},
    {"RACE AGAINST", 11, {{0, "YOUR GHOST"}, {1, "YOUR BEST RUN OF EACH LEG. IT CANNOT"}, {1, "TOUCH YOU. RECORDS ARE ALWAYS KEPT"}, {0, "SECOND PC"}, {1, "PICK IT ON TWO PCS AT HOME AND THEY"}, {1, "FIND EACH OTHER"}, {0, "ONLINE"}, {1, "ANYONE, OR A ROOM WITH YOUR PLATE:"}, {1, "YOUR FRIEND TYPES IT TO JOIN YOU"}, {0, "YOU ARE ALWAYS TRUMP"}, {1, "THE OTHER PLAYER DRIVES JENSEN"}}}};
int Menu::tope(uint32_t* o, int x, int y, const std::string& s, bool boton) const {      // draws a key, or a gamepad button (round and red); returns its width
    const int w = (int)s.size() * 8 + 8, h = 14, r = boton ? 4 : 1;
    for (int v = 0; v < h; v++) for (int u = 0; u < w; u++) { int a = std::min(u, w - 1 - u), b = std::min(v, h - 1 - v); if (a + b < r) continue; const bool borde = !a || !b || a + b == r; int X = x + u, Y = y + v; if (X < 0 || X >= W || Y < 0 || Y >= 224) continue;
        o[Y * W + X] = borde ? (v < h - 2 ? boton ? 0xffff9080 : 0xffb8c8f0 : boton ? 0xff801018 : 0xff485880) : v == h - 2 ? boton ? 0xff801018 : 0xff485880 : boton ? 0xffa01828 : 0xff283868; }
    letras(o, x + 4, y + 3, s, 1); return w;
}
void Menu::ayuda(uint32_t* o, double dt) {
    if (pag_ != pagVe_) { hoja_ -= dt * 9; if (hoja_ <= 0) { hoja_ = 0; pagVe_ = pag_; } } else hoja_ = std::min(1., hoja_ + dt * 7);
    for (int i = 0; i < W * 224; i++) o[i] = mez(o[i], 0xff060a20, .88 * vela_);
    std::vector<uint32_t> b(o, o + W * 224); const auto& p = HOJAS[pagVe_]; const int X = W / 2 - 152; letras(o, (W - (int)strlen(p.titulo) * 16) / 2, 12, p.titulo, 0, 2);
    bool mandos = false; int alto = 0; for (auto& r : p.r) { mandos |= r.botones != 0; alto += p.alto + (p.alto < 12 && !r.color ? 5 : 0); } int y = 122 - alto / 2;
    for (auto& r : p.r) { if (p.alto < 12 && !r.color) y += 5; const int ty = y + (p.alto > 12 ? 3 : 0);
        if (!r.teclas) { const char* q = tres && !strncmp(r.t, "THE SAME ROAD", 13) ? "3D, 16 BITS AND THE 1989 ARCADE" : r.t; letras(o, p.alto > 12 ? (W - (int)strlen(q) * 8) / 2 : X, ty, q, r.color); }
        else { letras(o, mandos ? X : X + 82, ty, r.t, r.color); for (int k = 0; k < 2; k++) if (const char* q = k ? r.botones : r.teclas) { int x = mandos ? X + (k ? 214 : 118) : X; std::string s = q; if (r.color == 2) { letras(o, x, ty, s, 0); continue; } for (size_t i = 0; i <= s.size();) { size_t f = std::min(s.size(), s.find('|', i)); x += tope(o, x, y, s.substr(i, f - i), k) + 4; i = f + 1; } } }
        y += p.alto; }
    for (int i = 0; i < W * 224; i++) o[i] = mez(b[i], o[i], vela_ * hoja_);
    const int hojas = PAGINAS - !tres; for (int i = 0; i < hojas; i++) for (int v = 0; v < 4; v++) for (int u = 0; u < 4; u++) { uint32_t& c = o[(34 + v) * W + W / 2 - hojas * 5 + 3 + i * 10 + u]; c = mez(c, i == pag_ ? 0xffffc040 : 0xff485880, vela_); }
    if (ayu_ && vela_ > .7) { const std::string t = mando ? "\1 \2 PAGE   B BACK" : "\1 \2 PAGE   ESC BACK"; letras(o, (W - (int)t.size() * 8) / 2, 211, t, 0); }
}
// Who to race against: it comes out on pressing play, only with the 3D version
void Menu::elige(uint32_t* o, const Opciones& op) const {
    static const char* const N[4] = {"JENSEN", "YOUR GHOST", "SECOND PC", "ONLINE"}; const std::string D[4] = {"THE COMPUTER, AS ALWAYS", "YOUR BEST RUN DRIVES HIS CAR", "TWO PCS IN THE SAME HOUSE", op.sala == 1 ? "CREATE ROOM: YOUR PLATE" : op.sala ? "JOIN ROOM: FRIEND PLATE" : "ANYONE STARTING AT THE SAME STAGE"};
    std::vector<uint32_t> b(o, o + W * 224); for (int i = 0; i < W * 224; i++) o[i] = mez(o[i], 0xff060a20, .84); const std::string t = "RACE AGAINST"; letras(o, (W - (int)t.size() * 16) / 2, 10, t, 0, 2); const int X = W / 2 - 148, c = X + 240;
    for (int i = 0; i < 5; i++) { const int y = 37 + i * 34; const bool es = i == sel_; if (es) for (int v = y - 3; v < y + 29; v++) for (int u = X - 8; u < X + 304; u++) if (u >= 0 && u < W) o[v * W + u] = mez(o[v * W + u], 0xffc01010, .6);
        letras(o, X, y, i < 4 ? N[i] : "YOUR PLATE", es ? 0 : 1, 2); letras(o, X, y + 18, i < 4 ? D[i] : vuelve_ ? "IT NAMES YOUR ROOM TOO" : "3 OR 4 LETTERS OR DIGITS", es ? 1 : 2);
        if (i == 3) { const int fy = y + (op.sala ? 9 : 4); if (!op.sala) letras(o, c - 24, fy, "ANYONE", es ? 0 : 1); if (es && !edi_) letras(o, c - 54, fy, "\1", 1), letras(o, c + 46, fy, "\2", 1); }
        if (i == 4 || (i == 3 && op.sala)) { const std::string& mat = i == 3 && op.sala == 2 ? op.amigo : op.placa; const int ed = es ? edi_ : 0, n4 = ed || mat[3] != '_' || mat[2] == '_' ? 4 : 3, x0 = c - n4 * 19 / 2 + 1; for (int v = 0; v < 24; v++) for (int u = 0; u < 84; u++) { const bool esq = (u < 2 || u > 81) && (v < 2 || v > 21), borde = !u || u == 83 || !v || v == 23; if (!esq) o[(y + v + 1) * W + c - 42 + u] = borde ? 0xff303848 : 0xfff4f4f6; }
            for (int k = 0; k < n4; k++) { if (ed == k + 1) for (int v = 2; v < 22; v++) for (int u = 0; u < 18; u++) o[(y + v + 1) * W + x0 - 1 + k * 19 + u] = 0xffffc040; const int ch = (uint8_t)mat[k]; if (ch == '_') { for (int u = 3; u < 15; u++) for (int v = 18; v < 20; v++) o[(y + v + 1) * W + x0 - 1 + k * 19 + u] = 0xff8088a0; continue; } for (int v = 0; v < 16; v++) for (int u = 0; u < 16; u++) { int n = 0; for (int p = 0; p < 3; p++) n |= (gfx_[p * 0x10000 + ch * 8 + v / 2] >> (7 - u / 2) & 1) << p; if (n > 1) o[(y + v + 5) * W + x0 + k * 19 + u] = 0xff181c2c; } } } }
    const std::string q = edi_ ? mando ? "\4 \3 LETTER   \1 \2 MOVE   A OK" : "\4 \3 OR TYPE IT   \1 \2 MOVE   ENTER OK" : sel_ == 3 && op.sala == 2 && !puesta_ ? mando ? "A PLATE   \4 \3 CHOOSE   B BACK" : "TYPE PLATE   \4 \3 CHOOSE   ESC BACK" : sel_ == 4 ? mando ? "A CHANGE   \4 \3 CHOOSE   B BACK" : "ENTER CHANGE   \4 \3 CHOOSE   ESC BACK" : mando ? "A RACE   \4 \3 CHOOSE   B BACK" : "ENTER RACE   \4 \3 CHOOSE   ESC BACK"; letras(o, (W - (int)q.size() * 8) / 2, 211, q, 0); for (int i = 0; i < W * 224; i++) o[i] = mez(b[i], o[i], vele_);
}
// Credits: they roll slowly over the game, which keeps running. Colour of each line: 0 gold, 1 white, 2 grey; -1 = the logo. 38 letters at most, so they fit in 4:3
static const struct { int color; const char* t; } CREDITOS[] = {
    {-1, ""}, {1, "A FAN-MADE PARODY OF TURBO OUTRUN"}, {2, "VERSION " VERSION "   2026"}, {2, ""}, {0, "CREATED BY"}, {1, "7s3Nr3"}, {2, ""}, {2, ""},
    {0, "UNOFFICIAL"}, {2, ""}, {1, "NOT AFFILIATED WITH"}, {1, "OR ENDORSED BY SEGA"}, {2, ""}, {1, "TURBO OUTRUN IS COPYRIGHT SEGA 1989"}, {1, "SEGA AND OUTRUN ARE"}, {1, "TRADEMARKS OF SEGA"}, {2, ""}, {2, ""},
    {0, "PARODY"}, {2, ""}, {1, "NOBODY SHOWN HERE TOOK PART"}, {1, "IN THIS GAME OR ENDORSES IT"}, {2, ""}, {1, "ALL OTHER NAMES AND BRANDS"}, {1, "BELONG TO THEIR OWNERS"}, {2, ""}, {1, "MADE FOR FUN. NOT FOR SALE"}, {2, ""}, {2, ""},
    {0, "THANKS TO"}, {2, ""}, {1, "SEGA AND THE 1989 TEAM"}, {2, "FOR A GREAT GAME"}, {2, ""}, {1, "KARL STENERUD"}, {2, "MUSASHI, THE 68000 EMULATOR"}, {2, ""}, {1, "THE MAME TEAM"}, {2, "FOR KEEPING ARCADES ALIVE"}, {2, ""}, {1, "RETROREJUVENATION"}, {2, "XENON 2 ON PC, THE INSPIRATION"}, {2, ""}, {2, ""},
    {0, "MADE WITH AI TOOLS"}, {2, ""}, {1, "CLAUDE"}, {2, "CODE, MUSIC AND PIXEL ART"}, {2, ""}, {1, "GEMINI"}, {2, "ARTWORK"}, {2, ""}, {2, ""}, {2, ""},
    {0, "THANK YOU FOR PLAYING"}};
void Menu::creditos(uint32_t* o, double dt) {
    const int Y0 = 34; rueda_ += dt * 22; std::vector<uint32_t> b(o, o + W * 224);
    for (auto& c : b) c = mez(c, 0xff060a20, .86 * velo_);
    std::copy(b.begin(), b.end(), o); double y = Y0 - rueda_;
    for (const auto& l : CREDITOS) { if (l.color < 0) { if (y > -60) estampa(o, logo_[1], W / 2., y + 30, 1, 1); y += 72; } else { int yy = (int)std::floor(y); if (*l.t && yy > -8 && yy < 224) letras(o, (W - (int)strlen(l.t) * 8) / 2, yy, l.t, l.color); y += *l.t ? 12 : 9; } }
    if (y < -10) rueda_ = Y0 - 224;                          // at the end it comes in again from below
    for (int v = 0; v < 224; v++) { double k = velo_ * std::max(0., std::min(1., std::min((v - 2) / 22., (204 - v) / 22.))); if (k < 1) for (int x = 0; x < W; x++) o[v * W + x] = mez(b[v * W + x], o[v * W + x], k); }
    if (cred_ && velo_ > .7) { const std::string t = mando ? "B BACK" : "ESC BACK"; letras(o, (W - (int)t.size() * 8) / 2, 211, t, 0); }
}
void Menu::fondo(int k, const Opciones& o, double frac, bool dibuja) {
    Placa& p = k ? *b_ : *a_; Vista& v = vis_[k]; if (o.suave) sua_[k]->vista(ahora_ + frac, v); else { v.m = &p.vm; ::lista(p.vm.spr, v.spr, p.vm.obj); lineas(p.vm.road, v.road); for (int i = 0; i < 2; i++) { v.xs[i] = p.vm.text[0x74c + i]; v.ys[i] = p.vm.text[0x748 + i]; } }
    v.spr.erase(std::remove_if(v.spr.begin(), v.spr.end(), [](const Trozo& t) { return t.banco == 1 && (t.dir == 0xae32 || t.dir == 0x3acf || t.dir == 0x3ac4 || (t.dir >= 0xb0d0 && t.dir < 0xb300 && (t.cp & 0xfff0) == 0x3510)); }), v.spr.end());    // without the dials
    if (dibuja) p.vid.render(v, im_[k].data());
}
void Menu::pinta(const Opciones& o, double dt, double frac, uint32_t* out) {
    if (dt > .05) dt = .05; reloj_ += dt; W = 320 + 2 * a_->margen; auto va = [&](double& v, double a, double r) { v += (a - v) * (1 - std::exp(-dt * r)); };
    const bool sigue = !jugar_ && !sale_; aviso_ = std::max(0., aviso_ - dt); const int cual = o.juego ? o.hd ? 0 : 1 : 2;
    if (tres) { if (cual != 1) vista_ = cual / 2; // Two large versions to compare them; the third one only peeps out behind its bar, at the end. The view changes on moving to the one that is not in sight
        const double ex = 9. / W; const double A[4][2] = {{.53, 1 + ex}, {.43, 1 + ex}, {-ex, .57}, {-ex, .47}}; static const double J[3][2] = {{1.25, 1.55}, {-.25, 1.25}, {-.55, -.25}}; va(x_, jugar_ ? J[cual][0] : A[cual + vista_][0], jugar_ ? 7 : 8); va(x2_, jugar_ ? J[cual][1] : A[cual + vista_][1], jugar_ ? 7 : 8); for (int k = 0; k < 3; k++) va(foco_[k], k == cual ? 1 : .84, 8); }
    else va(x_, jugar_ ? (o.juego ? -.25 : 1.25) : o.juego ? .36 : .64, jugar_ ? 7 : 9); va(panel_, fila_ && sigue && !cred_ && !ayu_ && !eli_ ? 1 : 0, 14); va(velo_, cred_ ? 1 : 0, 9); va(vela_, ayu_ ? 1 : 0, 12); va(vele_, eli_ && sigue && !ayu_ ? 1 : 0, 12);
    luz_ = std::max(0., std::min(1., luz_ + dt * (t_ < 0 || f_ > hasta_ - 40 ? -1.6 : 1.6))); if (!sigue) fin_ += dt / (jugar_ ? .9 : .35); const double cierra = fin_ < .5 ? 1 : std::max(0., 2 - 2 * fin_);
    if (t_ >= 0) { fondo(0, o, frac, false); { std::lock_guard<std::mutex> l(mu_); pide_ = 1; } cv_.notify_all(); fondo(1, o, frac, true); std::unique_lock<std::mutex> l(mu_); cv_.wait(l, [&] { return pide_ == 0; }); }
    const double L = luz_ * (1 - .55 * panel_); const double ka = std::max(.38, std::min(1., .38 + (x_ - .36) / .28 * .62)), kb = std::max(.38, std::min(1., .38 + (.64 - x_) / .28 * .62));
    if (tres) for (int y = 0; y < 224; y++) { const double s = (112 - y) * .24; const int b1 = (int)std::floor(x_ * W + s), b2 = (int)std::floor(x2_ * W + s); const uint32_t noche = 0xff000000 | (6 + y / 16) << 16 | (8 + y / 12) << 8 | (28 + y / 5);
        for (int x = 0; x < W; x++) { const int k = x < b1 ? 0 : x < b2 ? 1 : 2; uint32_t c = tono(!k ? 0 : im_[k == 1][y * W + x], foco_[k]); c = L >= 1 ? c : mez(noche, c, L); out[y * W + x] = c; } }
    else for (int y = 0; y < 224; y++) { int xb = (int)std::floor(x_ * W + (112 - y) * .24); uint32_t noche = 0xff000000 | (6 + y / 16) << 16 | (8 + y / 12) << 8 | (28 + y / 5);
        for (int x = 0; x < W; x++) { int d = x - xb; uint32_t c = d < 0 ? tono(im_[0][y * W + x], ka) : tono(im_[1][y * W + x], kb); c = L >= 1 ? c : mez(noche, c, L);
            if (d >= -3 && d < 3) c = d < -1 ? 0xff2848d8 : d < 1 ? 0xffffffff : 0xffe02020; out[y * W + x] = c; } }
    // The logo and the version, hidden by the credits and the help
    if (tres) { liso_.assign(out, out + W * 224); barra = {x_, x2_, std::max(0., 1 - 4 * std::max({velo_, vela_, vele_})), (.35 + .65 * L) * cierra, 0, 224, reloj_, 0, 0, 0, 1, 0}; }      // the window paints the bars, at the resolution of the display; "cima" is what goes in front of them: signs and texts
    const double tapa = std::max({velo_, vela_, vele_}); std::vector<uint32_t> sin; if (tapa > .02) sin.assign(out, out + W * 224);
    if (tres) for (int k = 0; k < 3; k++) { if (jugar_ && k != cual) continue; const double a = std::max(0., k == 0 ? 0 : (k == 1 ? x_ : x2_) * W), b = std::min((double)W, k == 0 ? x_ * W : k == 1 ? x2_ * W : W), g = std::clamp((foco_[k] - .84) / .16, 0., 1.); double cx = (a + b) / 2 + (k == 1 ? 10 : 5); if (b - a < 76) continue; if (jugar_) cx += (W / 2. - cx) * std::min(1., fin_ * 2.5);
        if (!k && nitido) { barra.lx = cx; barra.lk = std::min(.74 + .26 * g, (b - a - 12) / 196); barra.lg = g; barra.ll = (.74 + .26 * g) * cierra; barra.la = 1 - tapa; continue; }      // the window paints that of the 3D version, sharp
        static const char* R[3] = {"", "2026 16 BITS", "ARCADE 1989"}; const double e = std::min(.74 + .26 * g, (b - a - 12) / 196); estampa(out, logo_[k < 2], jugar_ ? cx : std::min(cx, W - 98 * e - 2), 72, e, .74 + .26 * g); const std::string t = R[k]; const int n = g > .5 && b - a > (int)t.size() * 16 + 20 ? 2 : 1; if (b - a > (int)t.size() * 8 * n + 4) letras(out, std::min((int)cx + (k < 2 || n == 2 ? 6 : 0), k == 2 ? W - (int)t.size() * 4 * n - 3 : W) - (int)t.size() * 4 * n, n == 2 ? 12 : 20, t, k == cual && (k < 2 || libre_) ? 0 : 2, n); }
    else for (int k = 0; k < 2; k++) { double q = k ? kb : ka, g = (q - .38) / .62; bool es = o.juego == k; double a = k ? x_ * W + 14 : 0, b = k ? W : x_ * W + 14, cx = std::max(k ? W - 104. : 52., std::min(k ? W - 52. : 104., (a + b) / 2)); if (W > 330) cx = (a + b) / 2; if (jugar_ && !es) continue; if (jugar_) cx = cx + (W / 2. - cx) * std::min(1., fin_ * 2.5);
        estampa(out, logo_[k], cx, 72, .5 + .5 * g, .55 + .45 * g); std::string t = k ? "USA 2026" : "USA 1989"; const bool oro = es && (k || libre_); int e = oro ? 2 : 1; letras(out, (int)cx - 32 * e, oro ? 12 : es ? 16 : 32, t, oro ? 0 : 2, e); }
    if (sigue) letras(out, W - 8 * (int)strlen("V" VERSION) - 5, 3, "V" VERSION, 2);
    for (size_t i = 0; i < sin.size(); i++) out[i] = mez(out[i], sin[i], tapa);
    auto banda = [&](int y0, int y1, double k) { for (int y = std::max(0, y0); y < y1; y++) for (int x = 0; x < W; x++) { out[y * W + x] = mez(out[y * W + x], 0xff060a20, k); if (tres) liso_[y * W + x] = mez(liso_[y * W + x], 0xff060a20, k); } if (y0 < barra.y0) barra.y0 = y0, barra.osc = k; };
    if (sigue && panel_ < .5 && !fila_) { banda(206, 224, .72 * (1 - 2 * panel_)); if (tapa > .1) {} else if (panel_ < .1 && aviso_ > 0) { const std::string t = "TURBO OUTRUN UNLOCKED"; if (std::fmod(aviso_, .3) < .2 || aviso_ < 2.5) letras(out, (W - (int)t.size() * 8) / 2, 211, t, 0); } else if (panel_ < .1 && !escrito_.empty() && reloj_ - tecla_ < 4) letras(out, (W - PASOS * 8) / 2, 211, escrito_, 0); else if (panel_ < .1) { const bool mira = !libre_ && !o.juego; const std::string j = mira ? "" : mando ? "A PLAY   " : "ENTER PLAY   ", t = libre_ ? "\1 \2 SELECT   \3 OPTIONS" : "\1 \2 COMPARE   \3 OPTIONS", h = W < 330 ? "" : mando ? "   Y HELP" : "   F1 HELP"; int x = (W - (int)(j.size() + t.size() + h.size()) * 8) / 2; if (std::fmod(reloj_, 1.1) < .75) letras(out, x, 211, j, 0); letras(out, x + (int)j.size() * 8, 211, t + h, 1); } }
    if (panel_ > .02) { const int R = 9, h = 112, y0 = 224 - (int)(h * panel_); banda(y0, 224, .8); for (int x = 0; x < W; x++) if (y0 < 224) { out[y0 * W + x] = 0xffe02020; if (y0 + 1 < 224) out[(y0 + 1) * W + x] = 0xffffffff; }
        char et[40], mo[40]; snprintf(et, 40, "%d %s", o.etapa, CIUDAD[o.etapa - 1]); snprintf(mo, 40, o.suave ? "SMOOTH, %d FPS" : "ORIGINAL, 30 FPS", hz);
        std::vector<std::string> N = {"ASPECT RATIO", "MOTION", "PICTURE", "DISPLAY", "VOLUME", "START AT", "HELP", "CREDITS", "QUIT"}, V = {FORMATO[o.formato], mo, o.tubo ? "CRT" : "PIXELS", o.completa ? "FULL SCREEN" : "WINDOW", "", et, "", "", ""};
        for (int i = 0; i < R; i++) { int y = y0 + 7 + i * 11, x = W / 2 - 132, c = W / 2 + 62; bool es = fila_ == i + 1; if (es) for (int v = y - 2; v < y + 9 && v < 224; v++) for (int u = W / 2 - 142; u < W / 2 + 142; u++) if (v >= 0) out[v * W + u] = mez(out[v * W + u], 0xffc01010, .6);
            if (i == 4) for (int b = 0; b < 10; b++) for (int v = 0; v < 7; v++) for (int u = 0; u < 5; u++) { int X = c - 35 + b * 7 + u, Y = y + v; if (Y < 224) out[Y * W + X] = b < o.volumen ? es ? 0xffffd040 : 0xffb8c8f0 : 0xff303848; }
            letras(out, x, y, N[i], es ? 0 : 1); letras(out, c - (int)V[i].size() * 4, y, V[i], es ? 0 : 1); if (es && i < 6) { letras(out, c - 74, y, "\1", 1); letras(out, c + 66, y, "\2", 1); } } }
    if (tres) { cima.resize(W * 224); const bool ve = tapa < .02; for (int i = 0; i < W * 224; i++) cima[i] = ve && out[i] != liso_[i] ? tono(out[i], cierra) | 0xff000000 : 0; }
    if (const double r = (aviso_ - 4.1) / .4; r > 0) for (int i = 0; i < W * 224; i++) out[i] = mez(out[i], 0xffffffff, std::min(1., r));      // flash
    if (vele_ > .02) elige(out, o); if (velo_ > .02) creditos(out, dt); if (vela_ > .02) ayuda(out, dt);
    if (cierra < 1) for (int i = 0; i < W * 224; i++) out[i] = tono(out[i], cierra);
}
