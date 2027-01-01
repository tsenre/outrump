// SPDX-License-Identifier: GPL-3.0-or-later
// The 3D side of the window: the race, its strip of the menu, the bars of the menu and the loading screen. Only ventana.cpp includes it.
#pragma once
#include "hd.h"
#include "rival.h"
static Hd* hd = nullptr; static bool en3d = true; static int camara = 0;      // hd: null if the hd folder (the 3D drawings) is missing; en3d: F7; camara: F8
static Rival rival; static std::string hdd;      // hdd: where the 3D drawings are
static bool dibuja3d(const Placa& p, double ahora, int W, int H, double dt) {
    static const Hd::Camara C[4] = {{}, {0, 230, -420, 0, .15}, {0, -45, -30, 0, 0}, {-330, 150, -330, .16, .10}}; Hd::Camara &c = hd->cam; const Hd::Camara& o = C[camara]; const double k = 1 - std::exp(-dt * 5); c.x += (o.x - c.x) * k; c.y += (o.y - c.y) * k; c.z += (o.z - c.z) * k; c.gira += (o.gira - c.gira) * k; c.baja += (o.baja - c.baja) * k;
    if (!en3d || !(p.portC & 0x20) || !hd->puede()) return false; const int an = p.vid.W; double f = an == 426 ? 16 / 9. : an * (4 / 3.) / 320; int h = H, w = (int)std::lround(H * f); if (w > W) { w = W; h = (int)std::lround(W / f); }
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); hd->matricula(rival.matricula()); hd->matriculaMia(rival.mia()); hd->pinta(ahora, p, (W - w) / 2, (H - h) / 2, w, h); glViewport(0, 0, W, H); return true;
}
// The bars of the menu, at the resolution of the display: chrome edge, red, white and blue enamel with gold lines, shadow on both sides and a glint that runs along them
static const char* FS_BARRA = R"(#version 130
uniform vec4 r; uniform float an, hora, alfa, luz, osc, y0; uniform vec2 xx; out vec4 o;
float cromo(float n, float s){ float e = n*.5+.5+.07*sin(s*.045+hora*.5); return mix(.10, .62, smoothstep(.0,.42,e)) - .42*smoothstep(.44,.52,e)*(1.-smoothstep(.52,.70,e)) + .62*smoothstep(.66,.95,e); }
void main(){
  vec2 p = vec2((gl_FragCoord.x-r.x)/r.z*an, 224.-(gl_FragCoord.y-r.y)/r.w*224.); if (p.x < 0. || p.x > an || p.y < 0. || p.y > 224.) discard;
  vec4 res = vec4(0.);
  for (int i=0;i<2;i++) { float d = (p.x - xx[i]*an - (112.-p.y)*.24)*.9724, a = abs(d), w = an/r.z*.75, s = p.y; if (a > 15.) continue;
    #define BO(x) smoothstep(-w, w, x)
    float som = .62*exp(-max(a-4.4,0.)*max(a-4.4,0.)/16.)*step(0.,a), cu = BO(4.4-a); vec3 c;
    float n = (a-3.75)/.65*sign(d); c = vec3(.93,.96,1.)*cromo(clamp(-n,-1.,1.), s);                                   // the edge, in chrome
    float en = BO(3.1-a); vec3 esm = d < 0. ? vec3(.80,.03,.06) : vec3(.05,.13,.66); float m = d < 0. ? (d+2.1) : (d-2.1), h = clamp(m/1.0,-1.,1.);      // the enamel, domed
    float v = sqrt(max(0.,1.-h*h*.85)); esm = esm*(.38+.80*v) + vec3(1.,.95,.9)*.55*exp(-pow((h+.38)/.20,2.)) ; 
    float b = BO(.95-a); vec3 bl = vec3(.96,.97,1.)*(.60+.42*sqrt(max(0.,1.-d*d*.95))) - .10*smoothstep(.1,.9,d); esm = mix(esm, bl, b);
    float oro = max(BO(.17-abs(a-1.02)), BO(.20-abs(a-3.12))); esm = mix(esm, mix(vec3(.55,.33,.05), vec3(1.,.86,.42), .5+.5*sin(s*.06+d*2.+1.)), oro);
    c = mix(c, esm, max(en, BO(.20-abs(a-3.12))));
    float g = mod(hora*95.+float(i)*170., 620.)-60., q = (s + d*1.6 - g); c += vec3(1.,.98,.92)*(.85*exp(-q*q/46.)+.25*exp(-q*q/520.))*(1.-.35*b);                    // the glint
    vec4 t = vec4(min(c,1.)*cu, cu); t.a = max(t.a, som*(1.-cu)+cu); res = t + res*(1.-t.a); }
  float k = luz*(1.-osc*step(y0, p.y)); o = vec4(res.rgb*k, res.a)*alfa; })";
// The logo of the 3D version, at the resolution of the display, with a reflection that crosses it now and then
static const char* FS_PEGA = R"(#version 130
uniform vec4 q; uniform sampler2D t; uniform float luz, alfa, hora, tubo; out vec4 o;
void main(){ vec2 u = vec2((gl_FragCoord.x-q.x)/q.z, 1.-(gl_FragCoord.y-q.y)/q.w); if (u.x < 0. || u.x > 1. || u.y < 0. || u.y > 1.) discard; vec4 k = texture(t, u);
  float s = u.x + (1.-u.y)*-.16 - (mod(hora, 5.)*1.1-.4); k.rgb += k.a*vec3(1.,.97,.88)*(.42*exp(-s*s/.0009)+.14*exp(-s*s/.010))*smoothstep(.12,.55,max(k.r,k.b)); o = vec4(min(k.rgb, vec3(k.a))*luz, k.a)*alfa; })";
static GLuint programa(const char* fs) { auto sh = [](GLenum t, const char* s) { GLuint x = glCreateShader(t); glShaderSource(x, 1, &s, 0); glCompileShader(x); GLint ok = 0; glGetShaderiv(x, GL_COMPILE_STATUS, &ok); if (!ok) { char b[600]; glGetShaderInfoLog(x, 600, 0, b); printf("%s\n", b); } return x; }; const GLuint p = glCreateProgram(); glAttachShader(p, sh(GL_VERTEX_SHADER, VS)); glAttachShader(p, sh(GL_FRAGMENT_SHADER, fs)); glLinkProgram(p); return p; }
static struct Lamina { GLuint t = 0; int w = 0, h = 0; } lam3d[1];
static bool cargaLaminas() {
    static const char* N[1] = {"menu_logo3d"}; for (int k = 0; k < 1; k++) { Imagen im; std::string e; if (!leePng(hdd + "/prueba_foto/" + N[k] + ".png", im, e, 4096)) return false; for (auto& c : im.px) { const uint32_t a = c >> 24; c = a << 24 | (c >> 16 & 255) * a / 255 << 16 | (c >> 8 & 255) * a / 255 << 8 | (c & 255) * a / 255; }
        Lamina& l = lam3d[k]; l.w = im.w; l.h = im.h; glGenTextures(1, &l.t); glBindTexture(GL_TEXTURE_2D, l.t); glTexParameteri(GL_TEXTURE_2D, 0x8191, 1); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, l.w, l.h, 0, GL_BGRA, GL_UNSIGNED_BYTE, im.px.data()); } return true;
}
static void dibujaBarras(const Menu& m, int W, int H, int an) {
    static GLuint pb = 0, pp = 0; if (!pb) pb = programa(FS_BARRA), pp = programa(FS_PEGA);
    const auto& b = m.barra; if (b.alfa <= 0 || m.cima.size() < (size_t)an * 224) return; double f = an == 426 ? 16 / 9. : an * (4 / 3.) / 320; int h = H, w = (int)std::lround(H * f); if (w > W) { w = W; h = (int)std::lround(W / f); }
    auto U = [&](const char* n) { return glGetUniformLocation(pb, n); }; glUseProgram(pb); glUniform4f(U("r"), (float)((W - w) / 2), (float)((H - h) / 2), (float)w, (float)h); glUniform1f(U("an"), (float)an); glUniform1f(U("hora"), (float)b.hora); glUniform1f(U("alfa"), (float)b.alfa); glUniform1f(U("luz"), (float)b.luz); glUniform1f(U("osc"), (float)b.osc); glUniform1f(U("y0"), (float)b.y0); glUniform2f(U("xx"), (float)b.x1, (float)b.x2);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glBegin(GL_TRIANGLES); glVertex2f(-1, -1); glVertex2f(3, -1); glVertex2f(-1, 3); glEnd();
    if (m.nitido && b.la > 0 && b.lk > 0) { glUseProgram(pp); auto V = [&](const char* n) { return glGetUniformLocation(pp, n); }; const double ux = w / (double)an, uy = h / 224., X = (W - w) / 2, Y = (H - h) / 2; glUniform1i(V("t"), 0); glUniform1f(V("luz"), (float)b.ll); glUniform1f(V("alfa"), (float)b.la); glUniform1f(V("hora"), (float)b.hora);
        { const Lamina& l = lam3d[0]; const double an2 = 196 * 1.05 * b.lk, al = an2 * ux * l.h / l.w / uy, cy = 72 - 8 * b.lg; glUniform4f(V("q"), (float)(X + (b.lx - an2 / 2) * ux), (float)(Y + h - (cy + al / 2) * uy), (float)(an2 * ux), (float)(al * uy)); glBindTexture(GL_TEXTURE_2D, l.t); glBegin(GL_TRIANGLES); glVertex2f(-1, -1); glVertex2f(3, -1); glVertex2f(-1, 3); glEnd(); } }
    glDisable(GL_BLEND);
    std::copy(m.cima.begin(), m.cima.begin() + an * 224, img); encima2 = true; dibuja(W, H, an); encima2 = false;      // and in front, the signs and the texts
}
// The loading screen: the car plugged in at the garage. The battery fills with what has been read; at the end the four tubes light up and it fades to black (measures in pixels of fondo.png)
struct Cargando {
    GLuint t[4] = {}; int w[3] = {}, h[3] = {}, truco = 0; bool hay = false; double ve = 0, ini = 0, ult = -1; GLuint fb = 0, tf = 0; std::string saca; int sacadas = 0; static double ya() { LARGE_INTEGER a, f; QueryPerformanceCounter(&a); QueryPerformanceFrequency(&f); return double(a.QuadPart) / f.QuadPart; }
    void abre(const std::string& d, const char* prueba) {
        static const char* N[3] = {"fondo", "letras", "trucos"}; for (int k = 0; k < 3; k++) { Imagen im; std::string e; if (!leePng(d + "/" + N[k] + ".png", im, e, 4096)) return; w[k] = im.w; h[k] = im.h; pon(t[k], im.w, im.h, im.px.data()); }
        std::vector<uint32_t> l(64 * 64); for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { const double r = std::hypot(x - 31.5, y - 31.5) / 31.5; l[y * 64 + x] = 0xffffff | (uint32_t)(255 * std::pow(std::max(0., 1 - r), 2.2)) << 24; } pon(t[3], 64, 64, l.data());
        hay = true; ini = ya(); truco = (int)(GetTickCount() / 7 % (h[2] / 64)); if (prueba) { saca = prueba; glGenTextures(1, &tf); glBindTexture(GL_TEXTURE_2D, tf); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1920, 1080, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glGenFramebuffers(1, &fb); glBindFramebuffer(GL_FRAMEBUFFER, fb); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tf, 0); glBindFramebuffer(GL_FRAMEBUFFER, 0); } }
    static void pon(GLuint& x, int w, int h, const void* p) { glGenTextures(1, &x); glBindTexture(GL_TEXTURE_2D, x); glTexParameteri(GL_TEXTURE_2D, 0x8191, 1); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_BGRA, GL_UNSIGNED_BYTE, p); }
    // q: what has been read, from 0 to 1; f: seconds since it finished (or -1)
    void pinta(double q, double f = -1) {
        if (!hay) return; const double n = ya(), dt = ult < 0 ? 0 : n - ult; if (f < 0 && ult >= 0 && dt < 1 / 62.) return; ult = n; MSG m; while (PeekMessage(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessage(&m); } if (fin) ExitProcess(0);
        ve = f >= 0 ? 1 : std::min(q, ve + dt * std::max(.15, (q - ve) * 6)); int W = 1920, H = 1080; if (fb) { if (const char* q = getenv("OUTRUMP_SIZE")) sscanf(q, "%dx%d", &W, &H); } if (fb) glBindFramebuffer(GL_FRAMEBUFFER, fb); else { RECT r; GetClientRect(win, &r); W = r.right; H = r.bottom; if (W < 1 || H < 1) return; }
        glUseProgram(0); glViewport(0, 0, W, H); glDisable(GL_DEPTH_TEST); glDisable(GL_SCISSOR_TEST); glEnable(GL_TEXTURE_2D); glEnable(GL_BLEND); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); const double e = std::min(H / 1440., W / 1900.); glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(1720 - W / 2 / e, 1720 + W / 2 / e, 720 + H / 2 / e, 720 - H / 2 / e, -1, 1); glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
        auto caja = [&](GLuint x, double x0, double y0, double x1, double y1, double u0 = 0, double v0 = 0, double u1 = 1, double v1 = 1) { glBindTexture(GL_TEXTURE_2D, x); glBegin(GL_TRIANGLE_STRIP); for (int k = 0; k < 4; k++) { glTexCoord2d(k & 1 ? u1 : u0, k & 2 ? v1 : v0); glVertex2d(k & 1 ? x1 : x0, k & 2 ? y1 : y0); } glEnd(); };
        auto liso = [&](double x0, double y0, double x1, double y1, const double* a, const double* b, double al) { glDisable(GL_TEXTURE_2D); glBegin(GL_TRIANGLE_STRIP); for (int k = 0; k < 4; k++) { const double* c = k & 2 ? b : a; glColor4d(c[0], c[1], c[2], al); glVertex2d(k & 1 ? x1 : x0, k & 2 ? y1 : y0); } glEnd(); glEnable(GL_TEXTURE_2D); glColor4d(1, 1, 1, 1); };
        auto luz = [&](double x, double y, double rx, double ry, double r, double g, double b, double a) { glColor4d(r, g, b, a); caja(t[3], x - rx, y - ry, x + rx, y + ry); };
        glColor4d(1, 1, 1, 1); glBlendFunc(GL_ONE, GL_ZERO); caja(t[0], 0, 0, 3440, 1440); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); const double s = n - ini;
        // the battery: red, orange or green, like the one in the race, with a shine that runs along it
        const double X0 = 1410, X1 = 2030, Y0 = 1229, Y1 = 1311, x = X0 + (X1 - X0) * std::max(.012, ve); static const double C[3][2][3] = {{{1, .42, .34}, {.72, .05, .05}}, {{1, .80, .30}, {.90, .42, .02}}, {{.55, 1, .52}, {.05, .58, .16}}}; const auto& c = C[ve < .2 ? 0 : ve < .5 ? 1 : 2]; liso(X0, Y0, x, Y1, c[0], c[1], 1); static const double bl[3] = {1, 1, 1}; liso(X0, Y0 + 5, x, Y0 + 26, bl, bl, .28);
        for (int k = 1; k < 10; k++) { const double a = X0 + (X1 - X0) * k / 10; static const double ng[3] = {0, 0, .1}; liso(a - 2, Y0, a + 2, Y1, ng, ng, .35); } glBlendFunc(GL_SRC_ALPHA, GL_ONE); { const double a = X0 + std::fmod(s * 420, X1 - X0 + 300) - 150; if (a < x) luz(a, (Y0 + Y1) / 2, std::min(110., x - a), 60, 1, 1, .9, .45); }
        // the current along the cable and the rear lights, which beat
        if (f < 0) for (int k = 0; k < 5; k++) { const double u = std::fmod(s * .75 + k / 5., 1), i = 1 - u, bx = i * i * i * 834 + 3 * i * i * u * 880 + 3 * i * u * u * 1080 + u * u * u * 1215, by = i * i * i * 1008 + 3 * i * i * u * 1290 + 3 * i * u * u * 1290 + u * u * u * 982, a = std::sin(3.1416 * u); luz(bx, by, 40, 40, .2, 1, .45, .75 * a); luz(bx, by, 13, 13, .9, 1, .9, a); }
        const double la = .5 + .5 * std::sin(s * 3.2); luz(909, 760, 90, 260, 1, .10, .10, .10 + .16 * la); for (int k = -1; k < 2; k += 2) luz(1720 + k * 402, 948, 120, 60, 1, .08, .05, .20 + .35 * la);
        if (f >= 0) { const double g = std::min(1., f / .06) * (1 + .15 * std::sin(f * 160)); for (double a : {1544., 1662., 1775., 1896.}) { luz(a, 978, 95, 95, .35, .65, 1, .9 * g); luz(a, 978, 34, 34, 1, 1, 1, g); } luz(1720, 978, 760, 26, .4, .75, 1, .8 * g); luz(1720, 1180, 900, 120, .3, .6, 1, .55 * g); }
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glColor4d(1, 1, 1, 1); auto letra = [&](double a, double y, double u, double an) { caja(t[1], a, y, a + an, y + h[1], u / w[1], 0, (u + an) / w[1], 1); }; letra(1320 - 538, 1218, 990, 538); { char b[8]; snprintf(b, 8, "%d", (int)(ve * 100 + 1e-6)); double a = 2125; for (const char* q = b; *q; q++, a += 66) letra(a, 1218, (*q - '0') * 90, 90); letra(a + 4, 1218, 900, 90); }
        const double tw = w[2]; const int tr = (truco + (int)(s / 6)) % (h[2] / 64); caja(t[2], 1720 - tw / 2, 1362, 1720 + tw / 2, 1426, 0, tr * 64. / h[2], 1, (tr + 1) * 64. / h[2]); const double neg = f >= 0 ? std::clamp((f - .28) / .30, 0., 1.) : std::clamp(1 - s / .25, 0., 1.); static const double no[3] = {0, 0, 0}; if (neg > 0) liso(-4000, -4000, 8000, 8000, no, no, neg);
        glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW); glPopMatrix(); glDisable(GL_BLEND); glDisable(GL_TEXTURE_2D);
        if (fb) { static const double Q[] = {.12, .45, .85, 9}; if ((sacadas < 3 && ve >= Q[sacadas]) || (sacadas == 3 && f >= .15)) { std::vector<uint8_t> b(1920 * 1080 * 4); glReadPixels(0, 0, 1920, 1080, GL_RGBA, GL_UNSIGNED_BYTE, b.data()); char r[300]; snprintf(r, 300, "%s/carga_%d_1920x1080.raw", saca.c_str(), sacadas++); if (FILE* z = fopen(r, "wb")) { fwrite(b.data(), 1, b.size(), z); fclose(z); } } glBindFramebuffer(GL_FRAMEBUFFER, 0); } else { HDC d = GetDC(win); SwapBuffers(d); ReleaseDC(win, d); } }
    void acaba() { if (!hay) return; while (ve < .995) { pinta(1); Sleep(2); } for (const double a = ya(); ya() - a < .62; Sleep(4)) pinta(1, ya() - a); glDeleteTextures(4, t); hay = false; }
};
// The menu: the 3D strip, under what Menu paints
static bool menu3d(const Menu& men, double frac, int W, int H) {
    const Placa* p = men.placa3d(); glViewport(0, 0, W, H); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); if (!p || !hd->puede()) return false; const int an = p->vid.W; double f = an == 426 ? 16 / 9. : an * (4 / 3.) / 320; int h = H, w = (int)std::lround(H * f); if (w > W) { w = W; h = (int)std::lround(W / f); }
    hd->cam = {}; hd->matricula(""); hd->matriculaMia(""); hd->pinta(men.ahora3d(frac), *p, (W - w) / 2, (H - h) / 2, w, h); return true;
}
