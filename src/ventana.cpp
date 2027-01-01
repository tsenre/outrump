// SPDX-License-Identifier: GPL-3.0-or-later
// The game window (Windows + OpenGL): the original 320x224 picture with a CRT filter, or the 3D version (ventana3d.h).
#include "version.h"
#include "datos.h"
#include "placa.h"
#include "altavoz.h"
#include "menu.h"
#include <windows.h>
#include <commdlg.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <xinput.h>
#include <mmsystem.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#define F(t, n) static t n;
#define LISTA F(PFNGLCREATESHADERPROC,glCreateShader) F(PFNGLSHADERSOURCEPROC,glShaderSource) F(PFNGLCOMPILESHADERPROC,glCompileShader) F(PFNGLGETSHADERIVPROC,glGetShaderiv) \
 F(PFNGLGETSHADERINFOLOGPROC,glGetShaderInfoLog) F(PFNGLUNIFORM2FPROC,glUniform2f) F(PFNGLCREATEPROGRAMPROC,glCreateProgram) F(PFNGLATTACHSHADERPROC,glAttachShader) F(PFNGLLINKPROGRAMPROC,glLinkProgram) \
 F(PFNGLUSEPROGRAMPROC,glUseProgram) F(PFNGLGETUNIFORMLOCATIONPROC,glGetUniformLocation) F(PFNGLUNIFORM1IPROC,glUniform1i) F(PFNGLUNIFORM1FPROC,glUniform1f) F(PFNGLUNIFORM4FPROC,glUniform4f) \
 F(PFNGLGENFRAMEBUFFERSPROC,glGenFramebuffers) F(PFNGLBINDFRAMEBUFFERPROC,glBindFramebuffer) F(PFNGLFRAMEBUFFERTEXTURE2DPROC,glFramebufferTexture2D)
LISTA
#undef F
static void cargaGL() {
#define F(t, n) n = (t)(void*)wglGetProcAddress(#n);
    LISTA
#undef F
}
static const char* FS = R"(#version 130
uniform sampler2D t; uniform vec4 r; uniform float an; uniform int modo; uniform float fuerza; uniform float capa; out vec4 o;
vec3 px(ivec2 p){ return pow(texelFetch(t, clamp(p, ivec2(0), ivec2(int(an)-1,223)), 0).rgb, vec3(2.2)); }
vec3 fila(float x, int y){                       // the beam, horizontally: joins neighbouring pixels without blurring
  int b = int(floor(x)); vec3 s = vec3(0.); float w = 0.;
  for (int d=-1; d<=2; d++){ float k = (x-float(b+d))/.38; float g = exp(-.5*k*k); s += px(ivec2(b+d,y))*g; w += g; } return s/w; }
void main(){
  vec2 s = vec2(gl_FragCoord.x-r.x, r.w-(gl_FragCoord.y-r.y)); vec2 u = s/r.zw;
  if (u.x<0.||u.y<0.||u.x>=1.||u.y>=1.) { o = vec4(0,0,0,1); return; }
  if (modo==0) { vec4 q = texelFetch(t, ivec2(u*vec2(an,224)), 0); o = vec4(q.rgb, mix(1., q.a, capa)); return; }
  // The lines: a thin, sharp beam. The .399/a shares out the light of each line, so the gap does not darken the picture: what is missing there is in the peak
  float fino = .72*224./r.w;                      // in small windows the beam is never thinner than the pixels of the display can show
  vec2 p = u*vec2(an,224)-.5; int b = int(floor(p.y)); vec3 c = vec3(0.);
  for (int d=-1; d<=2; d++){ vec3 L = fila(p.x, b+d); vec3 a = max(.24+.04*sqrt(L), vec3(fino)); vec3 k = vec3(p.y-float(b+d))/a; c += L*exp(-.5*k*k)*(.399/a); }
  vec3 h = vec3(0.); float w = 0.;                // wide glow of the phosphor
  for (int j=-3;j<=3;j++) for (int i=-3;i<=3;i++){ float g = exp(-float(i*i+j*j)/6.); h += px(ivec2(floor(p+.5))+ivec2(i,j)*2)*g; w += g; }
  c = (c + h/w*.05)*1.12;
  // The grille: what it takes from two colours it gives to the third, only as far as there is room (beyond white it would be lost, and bright colours with it)
  float paso = max(1., floor(r.w/1080.+.01));     // dots of 1 px at 1080p and 2 px at 4K
  int k = int(floor(s.x/paso))%3; vec3 m = vec3(k==0,k==1,k==2)*3.-1.;
  c *= 1.+m*clamp((1./max(c,vec3(.001))-1.)*.5, .04, .20)*fuerza;
  o = vec4(pow(clamp(c,0.,1.), vec3(1./2.2)), mix(1., texelFetch(t, ivec2(u*vec2(an,224)), 0).a, min(capa, 1.))); if (capa > 1.5) o.rgb *= o.a;      // capa: in the menu with 3D, alpha lets what is underneath show
})";
static const char* VS = "#version 130\nvoid main(){ gl_Position = gl_Vertex; }";
static HWND win; static bool tecla[256], fin = false; static int filtro = 1; static bool pausa = false; static std::string raiz; static WINDOWPLACEMENT antes{sizeof antes, 0, 0, {}, {}, {}};
static void completa() {
    DWORD s = GetWindowLong(win, GWL_STYLE);
    if (s & WS_OVERLAPPEDWINDOW) { MONITORINFO mi{}; mi.cbSize = sizeof mi; GetWindowPlacement(win, &antes); GetMonitorInfo(MonitorFromWindow(win, MONITOR_DEFAULTTOPRIMARY), &mi);
        SetWindowLong(win, GWL_STYLE, s & ~WS_OVERLAPPEDWINDOW); SetWindowPos(win, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED); ShowCursor(FALSE); }
    else { SetWindowLong(win, GWL_STYLE, s | WS_OVERLAPPEDWINDOW); SetWindowPlacement(win, &antes); SetWindowPos(win, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED); ShowCursor(TRUE); }
}
static bool marcha = false; static Altavoz alta; static int vol = 10; static bool callar = false, fluido = true, propios = true; static int cambia = 0; static bool enMenu = false, enPlaca = false; static std::vector<int> pulsadas;      // pulsadas: keys for the menu, or 100 + a letter; enPlaca: in the menu, with the number plate chosen, digits are typed too; propios: new art and voices (F6)
static void volumen() { alta.volumen = callar ? 0 : vol * vol / 100.f; }
static int delMenu(WPARAM w) { return w == VK_UP ? Menu::ARRIBA : w == VK_DOWN ? Menu::ABAJO : w == VK_LEFT ? Menu::IZQUIERDA : w == VK_RIGHT ? Menu::DERECHA : w == VK_RETURN || w == '1' ? Menu::VALE : w == VK_ESCAPE ? Menu::ATRAS : w == VK_F1 ? Menu::AYUDA : -1; }
static void tecla3d(WPARAM w);
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_CLOSE || m == WM_DESTROY) { fin = true; return 0; }
    if (m == WM_KILLFOCUS) memset(tecla, 0, sizeof tecla);
    if (m == WM_KEYUP || m == WM_SYSKEYUP) { tecla[w & 255] = false; if (m == WM_SYSKEYUP) return 0; }
    if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) {
        const bool rep = l & 0x40000000, alt = m == WM_SYSKEYDOWN; tecla[w & 255] = true;
        if (!rep && (w == VK_F11 || (w == VK_RETURN && alt))) completa();
        else if (!rep && enMenu) { if ((w >= 'A' && w <= 'Z') || w == VK_SPACE || (w >= '0' && w <= '9' && enPlaca)) pulsadas.push_back(100 + (int)w); else if (delMenu(w) >= 0) pulsadas.push_back(delMenu(w)); }
        else if (!rep) switch (w) {
            case VK_ESCAPE: enMenu = true; break; case VK_F2: filtro ^= 1; break; case VK_F3: fluido = !fluido; break; case VK_F4: if (!alt) cambia++; break; case VK_F6: propios = !propios; break;
            case 'P': pausa = !pausa; break; case 'M': callar = !callar; volumen(); break; case VK_ADD: case VK_OEM_PLUS: vol += vol < 10; volumen(); break; case VK_SUBTRACT: case VK_OEM_MINUS: vol -= vol > 0; volumen(); break;
            case VK_CONTROL: case 'Z': marcha = !marcha; break; default: tecla3d(w); }
        if (alt && w != VK_F4) return 0; }
    return DefWindowProcA(h, m, w, l);
}
// Recording of a game (option --record): 4 bytes per frame with the controls. The game repeats itself exactly from them: see tests/replay.cpp
static FILE* graba = nullptr;
static void anota(const Mandos& m) { if (!graba) return; const uint8_t b[4] = {m.volante, m.gas, m.freno, (uint8_t)(m.moneda | m.start << 1 | m.turbo << 2 | m.marcha << 3 | (m.ancho ? 128 : 0))}; fwrite(b, 1, 4, graba); }
static void cierraGrabacion() { if (graba) fclose(graba); graba = nullptr; }
static void abreGrabacion(int juego, int etapa) {
    const std::string d = raiz + "/recordings"; CreateDirectoryA(d.c_str(), 0); SYSTEMTIME h; GetLocalTime(&h); char b[80];
    snprintf(b, sizeof b, "/game_%04d%02d%02d_%02d%02d%02d_%s_stage%d.bin", h.wYear, h.wMonth, h.wDay, h.wHour, h.wMinute, h.wSecond, juego ? "2026" : "1989", etapa); graba = fopen((d + b).c_str(), "wb");
}
typedef DWORD(WINAPI* XGet)(DWORD, XINPUT_STATE*);
static Mandos lee(XGet xg) {
    static float vol = 0; static bool rbAntes = false; Mandos m; float obj = (tecla[VK_RIGHT] ? 1.f : 0.f) - (tecla[VK_LEFT] ? 1.f : 0.f);
    float v = obj == 0 ? .16f : .075f; if (vol * obj < 0) v = .2f; vol += obj > vol ? fminf(v, obj - vol) : -fminf(v, vol - obj);
    float giro = vol; m.gas = tecla[VK_UP] ? 255 : 0; m.freno = tecla[VK_DOWN] ? 255 : 0; m.turbo = tecla[VK_SPACE]; m.moneda = tecla['5'] || tecla[VK_NUMPAD5]; m.start = tecla['1'] || tecla[VK_NUMPAD1] || (tecla[VK_RETURN] && !tecla[VK_MENU]);
    XINPUT_STATE s{}; if (xg && GetForegroundWindow() == win && xg(0, &s) == 0) { auto& g = s.Gamepad; float x = g.sThumbLX / 32767.f; if (fabsf(x) > .15f) giro = (x - (x > 0 ? .15f : -.15f)) / .85f;
        if (g.bRightTrigger > 20) m.gas = g.bRightTrigger; if (g.bLeftTrigger > 20) m.freno = g.bLeftTrigger;
        if (g.wButtons & XINPUT_GAMEPAD_A) m.turbo = true; if (g.wButtons & XINPUT_GAMEPAD_START) m.start = true; if (g.wButtons & XINPUT_GAMEPAD_BACK) m.moneda = true;
        bool rb = g.wButtons & (XINPUT_GAMEPAD_RIGHT_SHOULDER | XINPUT_GAMEPAD_X); if (rb && !rbAntes) marcha = !marcha; rbAntes = rb; }
    int q = 128 + (int)(giro * 112); m.volante = (uint8_t)(q < 0 ? 0 : q > 255 ? 255 : q); m.marcha = marcha; return m;
}
// Waits for the refresh of the display where the window is (even if the graphics card has vertical sync off)
struct Refresco {
    struct Abre { HDC hDc; UINT hAdapter; LUID l; UINT src; } a{}; struct Espera { UINT hAdapter, hDevice, src; } w{}; HMONITOR mon = 0; LONG(WINAPI* fa)(Abre*) = 0; LONG(WINAPI* fw)(const Espera*) = 0; bool ok = false; int hz = 0;
    void prepara(HWND h) { HMONITOR m = MonitorFromWindow(h, MONITOR_DEFAULTTOPRIMARY); if (m == mon) return; mon = m; ok = false; HMODULE g = GetModuleHandleA("gdi32.dll"); fa = (LONG(WINAPI*)(Abre*))(void*)GetProcAddress(g, "D3DKMTOpenAdapterFromHdc"); fw = (LONG(WINAPI*)(const Espera*))(void*)GetProcAddress(g, "D3DKMTWaitForVerticalBlankEvent");
        MONITORINFOEXA i{}; i.cbSize = sizeof i; GetMonitorInfoA(m, &i); DEVMODEA dm{}; dm.dmSize = sizeof dm; if (EnumDisplaySettingsA(i.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1) { hz = dm.dmDisplayFrequency; if (hz % 10 == 9) hz++; } HDC d = CreateDCA(0, i.szDevice, 0, 0); if (!d) return; a.hDc = d; if (fa && fw && fa(&a) == 0) { w.hAdapter = a.hAdapter; w.src = a.src; ok = true; } DeleteDC(d); }
    bool espera() { return ok && fw(&w) == 0; }
} refresco;
// The gamepad in the menu: pad or stick, A or Start to accept, B to go back and Y for the help
static bool mandoMenu(XGet xg) {
    static int antes = 0; XINPUT_STATE s{}; if (!xg || GetForegroundWindow() != win || xg(0, &s)) return false; auto& g = s.Gamepad; int b = g.wButtons, e = 0; const int X = g.sThumbLX, Y = g.sThumbLY, T = 16000;
    if (b & XINPUT_GAMEPAD_DPAD_UP || Y > T) e |= 1 << Menu::ARRIBA; if (b & XINPUT_GAMEPAD_DPAD_DOWN || Y < -T) e |= 1 << Menu::ABAJO; if (b & XINPUT_GAMEPAD_DPAD_LEFT || X < -T) e |= 1 << Menu::IZQUIERDA; if (b & XINPUT_GAMEPAD_DPAD_RIGHT || X > T) e |= 1 << Menu::DERECHA;
    if (b & (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_START)) e |= 1 << Menu::VALE; if (b & XINPUT_GAMEPAD_B) e |= 1 << Menu::ATRAS; if (b & XINPUT_GAMEPAD_Y) e |= 1 << Menu::AYUDA;
    int n = e & ~antes; antes = e; for (int k = 0; k < 7; k++) if (n >> k & 1) pulsadas.push_back(k); return n != 0;
}
static bool aCompleta() { return !(GetWindowLong(win, GWL_STYLE) & WS_OVERLAPPEDWINDOW); }
static GLuint prog, tex; static uint32_t img[(320 + 2 * Video::MAXM) * 224];
static bool encima = false, encima2 = false;                                // encima: the picture goes in front of the 3D one (the menu)
static void dibuja(int W, int H, int an) {                                  // an: width of the picture in pixels
    double f = an == 426 ? 16 / 9. : an * (4 / 3.) / 320; int h = H, w = (int)std::lround(H * f); if (w > W) { w = W; h = (int)std::lround(W / f); }
    static int anTex = 320; if (an != anTex) { anTex = an; glBindTexture(GL_TEXTURE_2D, tex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, an, 224, 0, GL_BGRA, GL_UNSIGNED_BYTE, 0); }
    glViewport(0, 0, W, H); glBindTexture(GL_TEXTURE_2D, tex); glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, an, 224, GL_BGRA, GL_UNSIGNED_BYTE, img);
    glUseProgram(prog); glUniform1i(glGetUniformLocation(prog, "t"), 0); glUniform1i(glGetUniformLocation(prog, "modo"), filtro); glUniform1f(glGetUniformLocation(prog, "fuerza"), .72f); glUniform1f(glGetUniformLocation(prog, "an"), (float)an); glUniform1f(glGetUniformLocation(prog, "capa"), encima ? encima2 ? 2.f : 1.f : 0.f); if (encima) { glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); } else glDisable(GL_BLEND);
    glUniform4f(glGetUniformLocation(prog, "r"), (float)((W - w) / 2), (float)((H - h) / 2), (float)w, (float)h);
    glBegin(GL_TRIANGLES); glVertex2f(-1, -1); glVertex2f(3, -1); glVertex2f(-1, 3); glEnd(); glDisable(GL_BLEND);
}
#include "ventana3d.h"
static void tecla3d(WPARAM w) { if (w == VK_F7) en3d = !en3d; if (w == VK_F8) camara = (camara + 1) % 4; }      // F7: 3D or 16 bits; F8: camera
static int error(const std::string& e) { MessageBoxA(win, e.c_str(), NAME " v" VERSION, MB_ICONERROR); return 1; }
static int posicionDe(int etapa) { return etapa >= 1 && etapa <= 16 ? etapa + (etapa - 1) / 4 * 4 : 0; }
static bool existe(const std::string& f) { const DWORD a = GetFileAttributesA(f.c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
// The ROM set: the one given, the one used last time or a toutrun.zip next to the program; otherwise, ask for it
static bool buscaRom(Rom& r, Opciones& op, const std::string& dada, const std::string& fOp) {
    std::string e; if (!dada.empty()) { if (readRom(dada, r, e)) return true; error(e); return false; }
    for (const std::string& f : {op.rom, raiz + "/toutrun.zip", raiz + "/roms/toutrun.zip"}) if (!f.empty() && existe(f) && readRom(f, r, e)) return true;
    std::string aviso = "This program does not include the game.\n\nPlease choose your own copy of the arcade ROM set: a .zip file, usually called toutrun.zip.";
    for (;;) {
        if (MessageBoxA(win, aviso.c_str(), NAME " v" VERSION, MB_OKCANCEL | MB_ICONINFORMATION) != IDOK) return false;
        char f[1024] = ""; OPENFILENAMEA o{}; o.lStructSize = sizeof o; o.hwndOwner = win; o.lpstrFilter = "ROM set (*.zip)\0*.zip\0"; o.lpstrFile = f; o.nMaxFile = sizeof f; o.lpstrTitle = "Choose the arcade ROM set"; o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
        if (!GetOpenFileNameA(&o)) return false;
        if (readRom(f, r, e)) { op.rom = f; op.guarda(fOp); return true; }
        aviso = "That file cannot be used:\n\n" + e + "\n\nChoose another one?"; }
}
static bool abreGL(HDC dc) {
    PIXELFORMATDESCRIPTOR pf{}; pf.nSize = sizeof pf; pf.nVersion = 1; pf.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER; pf.cColorBits = 32; pf.cDepthBits = 24;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pf), &pf); wglMakeCurrent(dc, wglCreateContext(dc)); cargaGL(); if (!glCreateShader) { error("This graphics card does not support OpenGL 3"); return false; }
    prog = glCreateProgram();
    for (int k = 0; k < 2; k++) { const GLuint x = glCreateShader(k ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER); const char* t = k ? FS : VS; glShaderSource(x, 1, &t, 0); glCompileShader(x); GLint ok; glGetShaderiv(x, GL_COMPILE_STATUS, &ok);
        if (!ok) { char b[2000]; glGetShaderInfoLog(x, 2000, 0, b); error(b); return false; } glAttachShader(prog, x); }
    glLinkProgram(prog); glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 320, 224, 0, GL_BGRA, GL_UNSIGNED_BYTE, 0); typedef BOOL(WINAPI * SI)(int); if (SI si = (SI)(void*)wglGetProcAddress("wglSwapIntervalEXT")) si(0);    // Refresco does the waiting
    return true;
}
// The rival: the ghosts are saved in the ghosts folder; network.txt (if there is one) has the address of the other PC
static void empiezaRival(const Opciones& o, const std::string& dir) {
    rival.dir.clear(); if (FILE* h = fopen((raiz + "/network.txt").c_str(), "r")) { char b[64]; if (fscanf(h, " %63s", b) == 1) rival.dir = b; fclose(h); } CreateDirectoryA((dir + "/ghosts").c_str(), 0);
    rival.sala = o.sala; rival.placa = Opciones::limpia(o.placa); rival.amigo = Opciones::limpia(o.amigo); rival.empieza(o.juego && o.hd ? o.rival : 0, o.juego ? dir : "", !o.juego);
}
// What the rival has to say (waiting for the other player, how far ahead...), on a dark band so that it can be read on any background
static void cartelRival(Menu& men, const Placa& p, int W, int H) {
    const auto a = rival.aviso(); if (a.a.empty()) return; const int an = p.vid.W; std::fill(img, img + an * 224, 0u);
    const int s = p.ram[0x80c] << 8 | p.ram[0x80d], y = s < 11 ? 8 : a.grande ? 60 : 124, e = a.grande ? 2 : 1, w = 8 * (int)std::max(a.a.size() * e, a.b.size()) + 16, al = 8 * e + (a.b.empty() ? 8 : 20);
    for (int v = y - 4; v < y - 4 + al; v++) for (int u = (an - w) / 2; u < (an + w) / 2; u++) if (v >= 0 && u >= 0 && u < an) img[v * an + u] = 0xb0060a20;
    men.cartel(img, an, y, a.a, a.color, a.grande); if (!a.b.empty()) men.cartel(img, an, y + 12, a.b, 1); encima = encima2 = true; dibuja(W, H, an); encima = encima2 = false;
}
// Tests in a hidden window: OUTRUMP_TEST=folder (options and pictures go there) and OUTRUMP_KEYS="300 shot 320 4 500 k38 600 shot 700 end" = frame and key of Menu, k or u and a key that goes down or up, shot or end
static const char* prueba = nullptr;
static void ventanaOculta() {
    const int A = 1920, B = 1080; RECT q{0, 0, A, B}; AdjustWindowRect(&q, WS_OVERLAPPEDWINDOW, FALSE); SetWindowPos(win, 0, 0, 0, q.right - q.left, q.bottom - q.top, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE | SWP_HIDEWINDOW); GLuint fb, x[2]; glGenTextures(2, x);
    for (int k = 0; k < 2; k++) { glBindTexture(GL_TEXTURE_2D, x[k]); glTexImage2D(GL_TEXTURE_2D, 0, k ? GL_DEPTH_COMPONENT24 : GL_RGBA8, A, B, 0, k ? GL_DEPTH_COMPONENT : GL_RGBA, GL_UNSIGNED_BYTE, 0); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); }
    glGenFramebuffers(1, &fb); glBindFramebuffer(GL_FRAMEBUFFER, fb); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, x[0], 0); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, x[1], 0);
}
static void pasoPrueba(int W, int H, double dt) {
    static std::string g = getenv("OUTRUMP_KEYS") ? getenv("OUTRUMP_KEYS") : "600 end"; static double seg = 0, peor = 0; static int van = 0; seg += dt; van++; if (van > 60 && dt > peor) peor = dt;
    while (!g.empty()) { int en = 0, n = 0; char q[32]; if (sscanf(g.c_str(), "%d %31s %n", &en, q, &n) < 2 || van < en) break; g.erase(0, n);
        if (!strcmp(q, "end")) fin = true; else if (*q == 'k' || *q == 'u') tecla[atoi(q + 1) & 255] = *q == 'k'; else if (strcmp(q, "shot")) pulsadas.push_back(atoi(q));
        else { std::vector<uint8_t> b(W * H * 4); glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, b.data()); char f[300]; snprintf(f, 300, "%s/m_%05d_%dx%d.raw", prueba, van, W, H); if (FILE* h = fopen(f, "wb")) { fwrite(b.data(), 1, b.size(), h); fclose(h); } printf("%d: %.1f per second, worst %.1f ms, %s\n", van, van / seg, peor * 1000, enMenu ? "menu" : en3d && hd ? "3D" : "16 bits"); fflush(stdout); peor = 0; } }
}
int main(int c, char** v) {
    char ruta[1024]; GetModuleFileNameA(0, ruta, sizeof ruta); raiz = ruta; raiz.resize(raiz.find_last_of("\\/")); prueba = getenv("OUTRUMP_TEST"); const std::string fOp = (prueba ? prueba : raiz) + "/options.txt"; static Opciones op; op.lee(fOp);
    bool mudo = false, grabar = false; std::string dada;
    for (int i = 1; i < c; i++) { if (!strcmp(v[i], "--window")) op.completa = 0; else if (!strcmp(v[i], "--mute")) mudo = true; else if (!strcmp(v[i], "--record")) grabar = true; else if (v[i][0] != '-') dada = v[i]; }
    Rom rom; if (!buscaRom(rom, op, dada, fOp)) return 1;
    static Datos datos; Rom nueva; std::string e; if (!datos.abre(raiz + "/outrump.dat", raiz + "/data", e) || !datos.parche(rom, nueva, e)) return error(e);
    static Placa p; static Menu men; filtro = op.tubo; vol = op.volumen; volumen();
    WNDCLASSA wc{}; wc.style = CS_OWNDC; wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandle(0); wc.lpszClassName = "outrump"; wc.hCursor = LoadCursor(0, IDC_ARROW); wc.hIcon = LoadIconA(wc.hInstance, MAKEINTRESOURCEA(1)); RegisterClassA(&wc);
    win = CreateWindowA("outrump", NAME " v" VERSION, WS_OVERLAPPEDWINDOW, 120, 60, 1456, 1119, 0, 0, wc.hInstance, 0); HDC dc = GetDC(win); if (!abreGL(dc)) return 1;
    // The 3D drawings are read at the same time as the menu is set up, with the loading screen on. Without the hd folder, the game goes on with the 16-bit look
    hdd = raiz + "/hd"; if (!existe(hdd + "/prueba_foto/fases.txt")) hdd = raiz + "/../hd";      // the second one, when it is run from build
    enMenu = true; static Cargando car; if (!prueba) { ShowWindow(win, SW_SHOW); SetForegroundWindow(win); if (op.completa) completa(); }
    if (existe(hdd + "/prueba_foto/fases.txt")) {
        car.abre(hdd + "/carga", prueba); car.pinta(0); std::atomic<bool> hecho{false}; bool vale = false; std::thread otro([&] { vale = men.carga(rom, nueva, datos); hecho = true; });
        hd = new Hd; hd->avance = [&](double q) { car.pinta(q * .98); }; std::string q; const bool va = hd->prepara(q); if (va) hd->arte(hdd + "/arte"), hd->fotos(hdd + "/prueba_foto");
        while (!hecho) { car.pinta(.98); Sleep(2); } otro.join(); hd->avance = nullptr; if (!vale) return error("The title screen of the game does not come up");
        if (!va) { error("The 3D version does not work on this graphics card:\n\n" + q); delete hd; hd = nullptr; } }
    else if (!men.carga(rom, nueva, datos)) return error("The title screen of the game does not come up");
    if (hd) { men.tres = true; men.nitido = cargaLaminas(); men.paso3d = [](Placa& q, const uint16_t* ca, bool nueva) { hd->rotulos = false; if (nueva) hd->carga(q); hd->nuevo(q, ca); }; }
    if (!men.avisos.empty()) error(men.avisos);
    HMODULE xi = LoadLibraryA("xinput1_4.dll"); XGet xg = xi ? (XGet)(void*)GetProcAddress(xi, "XInputGetState") : 0; if (prueba) xg = 0; alta.abre(mudo || prueba);
    car.acaba(); if (prueba) ventanaOculta();
    static std::unique_ptr<Suave> suave; static Vista vis; men.abre(op); mandoMenu(xg); pulsadas.clear(); enMenu = true; bool estaba = true, sale = false, cargada = false;
    auto apunta = [&] { op.formato = p.margen == 0 ? 0 : p.margen == 53 ? 1 : 2; op.suave = fluido; op.tubo = filtro; op.volumen = vol; op.completa = aCompleta(); op.guarda(fOp); cierraGrabacion(); };
    timeBeginPeriod(1); LARGE_INTEGER fq, t0, t; QueryPerformanceFrequency(&fq); QueryPerformanceCounter(&t0); double acu = 0, tf = 0; const double T = 1 / 60.054389; int n = 0, anImg = 320; long c0 = 0;
    while (!fin && !sale) {
        MSG m; while (PeekMessage(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessage(&m); }
        if (enMenu != estaba) {                    // from the menu to the game and back
            estaba = enMenu;
            if (enMenu) { rival.acaba(); apunta(); mandoMenu(xg); pulsadas.clear(); pausa = false; men.abre(op); }      // a button still held from the game does not count
            else { p = men.limpia(op.juego); p.posicion = op.etapa > 1 ? posicionDe(op.etapa) : 0; p.aparte = true; fluido = op.suave; cambia = op.formato; marcha = false; memset(tecla, 0, sizeof tecla); if (grabar && !(hd && op.juego && op.hd && op.rival)) abreGrabacion(op.juego, op.etapa);      // against a ghost or a player it could not be replayed
                suave.reset(new Suave); suave->carga(p.sub); suave->nuevo(p.vm, p.cuadros, p.camino()); c0 = 0;
                cargada = false; en3d = op.juego && op.hd; if (hd) { hd->rotulos = true; empiezaRival(op, prueba ? prueba : raiz); } }
            QueryPerformanceCounter(&t0); acu = 0; }
        if (enMenu) {
            enPlaca = men.placa(op); if (!pulsadas.empty()) men.mando = false;
            if (mandoMenu(xg)) men.mando = true;
            for (int k : pulsadas) { if (k < 100) men.pulsa((Menu::Tecla)k, op); else if (!men.escribe((char)(k - 100), op) && k == 100 + VK_SPACE) men.pulsa(Menu::VALE, op); }
            if (!pulsadas.empty()) { filtro = op.tubo; vol = op.volumen; volumen(); if (!!op.completa != aCompleta()) completa(); op.guarda(fOp); pulsadas.clear(); }
            if (men.orden() == Menu::SALIR) { sale = true; continue; }
            if (men.orden() == Menu::JUGAR) { enMenu = false; continue; } }
        // An even share: every refresh advances the same amount of time
        QueryPerformanceCounter(&t); double dt = double(t.QuadPart - t0.QuadPart) / fq.QuadPart; t0 = t;
        static double per = 1 / 60., real = 0, dado = 0; static int vistos = 0; if (dt > .002 && dt < .03) { vistos++; per += (dt - per) * (vistos < 100 ? 1. / vistos : .01); }
        double k = std::floor(dt / per + .5), av = dt; if (vistos > 100 && k >= 1 && k < 4 && std::fabs(dt - k * per) < per * .45) av = k * per;
        real += dt; dado += av; double er = real - dado; if (std::fabs(er) > .05) { real = dado = 0; er = 0; } av += er * .02; dado += er * .02; acu += av; const double tope = !enMenu && rival.junto() ? .5 : .1; if (acu > tope) acu = tope;      // with another player, lost time has to be made up
        if (!enMenu) { rival.sigue(p); if (rival.junto()) pausa = false; }        // and there is no pause
        for (; acu >= T; acu -= T) {
            if (enMenu) { men.cuadro(op); alta.mete(men.sal, 62500); }
            else if (!pausa) { if (!rival.puedo(p)) break; Mandos q = lee(xg); p.vid.propios = p.son.propias = propios; if (cambia) { q.ancho = true; cambia--; } rival.antes(p, q); p.cuadro(q); rival.despues(p); anota(q); const uint16_t* ca = p.camino(); suave->nuevo(p.vm, p.cuadros, ca);
                if (hd) { if (!cargada) { hd->carga(p); cargada = true; } hd->nuevo(p, ca); }
                alta.mete(p.son.sal, 62500); } }
        if (enMenu) { if (refresco.hz) men.hz = refresco.hz; men.pinta(op, dt, op.suave ? acu / T : 0, img); anImg = men.W; }
        else if (!pausa) { if (fluido && (p.portC & 0x20)) { suave->vista(p.cuadros + acu / T, vis); p.vid.render(vis, img); } else p.pinta(img); anImg = p.vid.W; }
        RECT r; GetClientRect(win, &r);
        if (r.right > 0 && r.bottom > 0) {
            encima = enMenu && hd; if (encima) menu3d(men, op.suave ? acu / T : 1, r.right, r.bottom);
            if (enMenu || !hd || !dibuja3d(p, p.cuadros + (fluido ? acu / T : 1), r.right, r.bottom, dt)) dibuja(r.right, r.bottom, anImg);
            if (!enMenu && hd && rival.modo()) cartelRival(men, p, r.right, r.bottom);
            if (enMenu && men.tres) dibujaBarras(men, r.right, r.bottom, anImg);
            if (prueba) pasoPrueba(r.right, r.bottom, dt);
            glFlush(); if (enMenu) men.prepara(); else p.prepara(); glFinish(); refresco.prepara(win); const bool e = refresco.espera(); SwapBuffers(dc); if (!e) Sleep(1); } else Sleep(10);
        n++; tf += dt; if (tf >= 1) { char b[120]; if (enMenu) c0 = p.cuadros; snprintf(b, sizeof b, NAME " v" VERSION " - game %.0f / display %.0f fps", (p.cuadros - c0) / tf, n / tf); SetWindowTextA(win, b); n = 0; tf = 0; c0 = p.cuadros; }
    }
    rival.acaba(); if (!enMenu) apunta();
    alta.cierra(); return 0;
}
