// SPDX-License-Identifier: GPL-3.0-or-later
// Installer and uninstaller, in one file. It contains no game data: it asks for the player's own ROM set and checks it before installing.
// Installs for the current user, without administrator rights. Silent: /S /ROM=file.zip [/D=folder] [/NODESKTOP] (returns 2 if the ROM set is not valid); to remove: uninstall.exe /uninstall [/S]
#include "../src/version.h"
#include "../src/rom.h"
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>
typedef std::wstring W;
static const wchar_t *TITLE = L"" NAME, *KEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\OUTRUMP", *EXE = L"outrump.exe", *ROM = L"toutrun.zip";
static const struct { int id; const wchar_t* name; } FILES[] = {{10, L"outrump.exe"}, {11, L"LICENSE.txt"}, {12, L"THIRD_PARTY.txt"}, {13, L"outrump.dat"}, {14, L"VOICES.txt"}};      // kept inside this .exe
static const wchar_t* INSTALLED[] = {L"outrump.exe", L"LICENSE.txt", L"THIRD_PARTY.txt", L"VOICES.txt", L"outrump.dat", L"toutrun.zip", L"options.txt", L"install.log", L"uninstall.exe"};      // all that is ever removed

// The 3D drawings (the hd folder) come after the program, in a .zip without compression: tools/pack.cpp
static W self() { wchar_t b[2048]; GetModuleFileNameW(0, b, 2048); return b; }
static W folderOf(const W& f) { return f.substr(0, f.rfind(L'\\')); }
static std::string utf8(const W& w) { const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), 0, 0, 0, 0); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, 0, 0); return s; }
static W wide(const std::string& s) { const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), 0, 0); W w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w; }
static bool exists(const W& f) { return GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES; }
static bool write(const W& f, const void* p, size_t n) { HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0); if (h == INVALID_HANDLE_VALUE) return false; DWORD k = 0; const bool ok = WriteFile(h, p, (DWORD)n, &k, 0) && k == n; return CloseHandle(h) && ok; }
struct Mapped { const uint8_t* p = nullptr; size_t n = 0; HANDLE f = INVALID_HANDLE_VALUE, m = 0; Mapped(const W& s) { f = CreateFileW(s.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); LARGE_INTEGER k; if (f == INVALID_HANDLE_VALUE || !GetFileSizeEx(f, &k)) return; m = CreateFileMappingW(f, 0, PAGE_READONLY, 0, 0, 0); if (m) p = (const uint8_t*)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0); if (p) n = k.QuadPart; } ~Mapped() { if (p) UnmapViewOfFile(p); if (m) CloseHandle(m); if (f != INVALID_HANDLE_VALUE) CloseHandle(f); } Mapped(const Mapped&) = delete; };
static bool ours(const std::string& s) { return s.rfind("hd\\", 0) == 0 && s.find("..") == s.npos && s.find(':') == s.npos; }      // the only other files that are written or removed: those of the hd folder
struct Piece { const uint8_t* p; size_t n; uint32_t crc; };
static uint32_t crcOf(const uint8_t* p, size_t n) { static uint32_t t[256]; if (!t[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xedb88320 : c >> 1; t[i] = c; } uint32_t c = ~0u; while (n--) c = c >> 8 ^ t[(c ^ *p++) & 255]; return ~c; }
// What is after the program; begin: where it starts (the size of the program alone). False if it is damaged
static bool extras(const Mapped& q, std::map<std::string, Piece>& l, size_t& begin) {
    l.clear(); begin = q.n; if (!q.p || q.n < 0x200) return false; auto n = [&](size_t a, int k) { uint32_t v = 0; for (int i = 0; i < k; i++) v |= (uint32_t)q.p[a + i] << 8 * i; return v; };
    const size_t pe = n(0x3c, 4); if (pe + 0x108 > q.n) return false; size_t end = 0; const size_t sec = pe + 24 + n(pe + 20, 2); for (unsigned i = 0; i < n(pe + 6, 2); i++) { const size_t s = sec + i * 40; if (s + 40 > q.n) return false; end = std::max(end, (size_t)n(s + 16, 4) + n(s + 20, 4)); }
    if (end >= q.n) return end == q.n; begin = end; const size_t e = q.n - 22; if (e < end || n(e, 4) != 0x06054b50) return false; size_t a = end + n(e + 16, 4);
    for (int i = n(e + 10, 2); i--; ) { if (a + 46 > q.n || n(a, 4) != 0x02014b50) return false; const size_t k = n(a + 28, 2), m = n(a + 24, 4), at = end + n(a + 42, 4) + 30 + k; if (a + 46 + k > q.n || at + m > q.n || n(a + 10, 2)) return false;
        std::string s((const char*)q.p + a + 46, k); for (auto& c : s) if (c == '/') c = '\\'; if (!ours(s)) return false; l[s] = {q.p + at, m, n(a + 16, 4)}; a += 46 + k; }
    return true;
}
static std::vector<std::string> logged(const W& dir) { std::vector<std::string> r; Mapped q(dir + L"\\install.log"); std::string s; for (size_t i = 0; i < q.n; i++) if (q.p[i] == '\n') { if (ours(s)) r.push_back(s); s.clear(); } else if (q.p[i] != '\r') s += (char)q.p[i]; return r; }
static W known(REFKNOWNFOLDERID id) { PWSTR p = 0; W r; if (SUCCEEDED(SHGetKnownFolderPath(id, 0, 0, &p))) r = p; CoTaskMemFree(p); return r; }
static W onDesktop() { return known(FOLDERID_Desktop) + L"\\" + TITLE + L".lnk"; }
static W onMenu() { return known(FOLDERID_Programs) + L"\\" + TITLE + L".lnk"; }
static void shortcut(const W& at, const W& exe, const W& dir) {
    IShellLinkW* l = 0; if (FAILED(CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&l))) return;
    l->SetPath(exe.c_str()); l->SetWorkingDirectory(dir.c_str()); l->SetDescription(TITLE); IPersistFile* f = 0; if (SUCCEEDED(l->QueryInterface(IID_IPersistFile, (void**)&f))) { f->Save(at.c_str(), TRUE); f->Release(); } l->Release();
}
static W target(const W& lnk) {
    IShellLinkW* l = 0; W r; if (FAILED(CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&l))) return r;
    IPersistFile* f = 0; if (SUCCEEDED(l->QueryInterface(IID_IPersistFile, (void**)&f))) { wchar_t b[2048] = {}; if (SUCCEEDED(f->Load(lnk.c_str(), STGM_READ)) && SUCCEEDED(l->GetPath(b, 2048, 0, SLGP_RAWPATH))) r = b; f->Release(); } l->Release(); return r;
}
static W previous() { wchar_t b[2048]; DWORD k = sizeof b; return RegGetValueW(HKEY_CURRENT_USER, KEY, L"InstallLocation", RRF_RT_REG_SZ, 0, b, &k) ? W() : W(b); }
static void makeFolders(const W& f) { for (size_t i = f.find(L'\\', 3); i != W::npos; i = f.find(L'\\', i + 1)) CreateDirectoryW(f.substr(0, i).c_str(), 0); CreateDirectoryW(f.c_str(), 0); }
static bool running(const W& exe) { if (!exists(exe)) return false; HANDLE h = CreateFileW(exe.c_str(), GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return true; CloseHandle(h); return false; }
// Every chip is compared by checksum
static void shorten(std::string& s) { size_t a = s.find("different: "), n = 0; if (a == s.npos) return; for (size_t i = a; (i = s.find(", ", i)) != s.npos; i += 2) if (++n == 3) a = i; if (n > 2) s = s.substr(0, a) + " and " + std::to_string(n - 2) + " more."; }      // three chips are enough to show
static bool check(const W& f, std::string& why) { if (f.empty()) { why.clear(); return false; } Rom r; return readRom(utf8(f), r, why); }
static bool install(const W& dir, const W& rom, bool desktop, W& bad) {
    const W exe = dir + L"\\" + EXE, copy = dir + L"\\" + ROM; std::string why, log; if (!check(rom, why)) { bad = wide(why); return false; }
    if (running(exe)) { bad = L"The game is running. Close it and try again."; return false; }
    const Mapped me(self()); std::map<std::string, Piece> more; size_t alone = 0; if (!extras(me, more, alone)) { bad = L"This installer is damaged. Please download it again."; return false; }
    for (auto& q : more) if (crcOf(q.second.p, q.second.n) != q.second.crc) { bad = L"This installer is damaged. Please download it again."; return false; }
    makeFolders(dir); size_t total = 0; const std::vector<std::string> before = logged(dir);
    for (auto& q : more) { const W f = dir + L"\\" + wide(q.first); makeFolders(folderOf(f)); if (!write(f, q.second.p, q.second.n)) { bad = L"Cannot write to:\n" + dir + L"\n\nIs there enough free space?"; return false; } total += q.second.n; log += q.first + "\n"; }
    for (auto& s : before) if (!more.count(s)) DeleteFileW((dir + L"\\" + wide(s)).c_str());      // what an older version had and is no longer needed
    for (auto& f : FILES) { HRSRC q = FindResourceW(0, MAKEINTRESOURCEW(f.id), RT_RCDATA); const DWORD n = q ? SizeofResource(0, q) : 0; const void* p = n ? LockResource(LoadResource(0, q)) : 0; if (!p || !write(dir + L"\\" + f.name, p, n)) { bad = L"Cannot write to:\n" + dir; return false; } total += n; log += utf8(f.name) + "\n"; }
    if (_wcsicmp(rom.c_str(), copy.c_str()) && !CopyFileW(rom.c_str(), copy.c_str(), FALSE)) { bad = L"Cannot write to:\n" + dir; return false; }
    if (!check(copy, why)) { bad = L"The ROM set could not be copied. Please try again."; return false; }
    log += utf8(ROM) + "\n"; const W un = dir + L"\\uninstall.exe"; if (!write(dir + L"\\install.log", log.data(), log.size()) || (_wcsicmp(self().c_str(), un.c_str()) && !write(un, me.p, alone))) { bad = L"Cannot write to:\n" + dir; return false; }
    shortcut(onMenu(), exe, dir); if (desktop) shortcut(onDesktop(), exe, dir);
    HKEY k; if (!RegCreateKeyExW(HKEY_CURRENT_USER, KEY, 0, 0, 0, KEY_WRITE, 0, &k, 0)) {
        auto put = [&](const wchar_t* q, const W& v) { RegSetValueExW(k, q, 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)(v.size() + 1) * 2); }; auto num = [&](const wchar_t* q, DWORD v) { RegSetValueExW(k, q, 0, REG_DWORD, (BYTE*)&v, 4); };
        put(L"DisplayName", TITLE); put(L"DisplayVersion", L"" VERSION); put(L"DisplayIcon", exe); put(L"InstallLocation", dir); put(L"UninstallString", L"\"" + un + L"\" /uninstall"); put(L"QuietUninstallString", L"\"" + un + L"\" /uninstall /S");
        num(L"EstimatedSize", (DWORD)((total + alone) / 1024)); num(L"NoModify", 1); num(L"NoRepair", 1); RegCloseKey(k); }
    return true;
}
// Removes only what the installer put there: anything else (recordings, ghosts...) stays
static bool uninstall(const W& dir, W& bad) {
    const W exe = dir + L"\\" + EXE; if (!exists(dir + L"\\install.log")) { bad = L"install.log was not found, so nothing was removed."; return false; }
    if (running(exe)) { bad = L"The game is running. Close it and try again."; return false; }
    const std::vector<std::string> l = logged(dir); for (auto& s : l) { const W f = dir + L"\\" + wide(s); for (int t = 0; t < 20 && exists(f) && !DeleteFileW(f.c_str()); t++) Sleep(50); }
    for (auto& s : l) for (W d = folderOf(dir + L"\\" + wide(s)); d.size() > dir.size(); d = folderOf(d)) RemoveDirectoryW(d.c_str());      // only if they are empty
    for (auto f : INSTALLED) for (int t = 0; t < 40 && exists(dir + L"\\" + f) && !DeleteFileW((dir + L"\\" + f).c_str()); t++) Sleep(100);
    RemoveDirectoryW(dir.c_str()); for (const W& a : {onDesktop(), onMenu()}) if (exists(a) && !_wcsicmp(target(a).c_str(), exe.c_str())) DeleteFileW(a.c_str());
    if (!_wcsicmp(previous().c_str(), dir.c_str())) RegDeleteKeyW(HKEY_CURRENT_USER, KEY);
    return true;
}
static bool launch(W line, const wchar_t* dir) { STARTUPINFOW s{}; s.cb = sizeof s; PROCESS_INFORMATION p; if (!CreateProcessW(0, &line[0], 0, 0, FALSE, CREATE_NO_WINDOW, 0, dir, &s, &p)) return false; CloseHandle(p.hThread); CloseHandle(p.hProcess); return true; }

// ---- The window
static HWND win, lRom, eRom, bRom, verdict, lDir, eDir, bDir, cDesk, tDesk, note, bGo, bNo; static HBRUSH back; static HFONT font, big; static double scale = 1; static bool good = false, done = false; static W folder;
static const COLORREF BACK = RGB(18, 20, 48);
static int px(int v) { return (int)(v * scale + .5); }
static W textOf(HWND h) { wchar_t t[2048]; GetWindowTextW(h, t, 2048); W r = t; while (r.size() > 3 && (r.back() == L'\\' || r.back() == L' ')) r.pop_back(); return r; }
static void examine() {
    const W f = textOf(eRom); std::string why; good = check(f, why); shorten(why); const W t = f.empty() ? L"This program does not include the game. Choose your own copy of the arcade ROM set, usually called toutrun.zip." : good ? L"ROM set checked: it is the original, and complete." : wide(why);
    SetWindowTextW(verdict, t.c_str()); InvalidateRect(verdict, 0, TRUE); EnableWindow(bGo, good);
}
static W choose(bool dir) {
    IFileDialog* f = 0; W r; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, 0, CLSCTX_INPROC_SERVER, IID_IFileDialog, (void**)&f))) return r;
    const COMDLG_FILTERSPEC z[] = {{L"ROM set (*.zip)", L"*.zip"}}; if (dir) f->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); else { f->SetFileTypes(1, z); f->SetTitle(L"Choose the arcade ROM set"); }
    IShellItem* i = 0; PWSTR p = 0; if (SUCCEEDED(f->Show(win)) && SUCCEEDED(f->GetResult(&i))) { if (SUCCEEDED(i->GetDisplayName(SIGDN_FILESYSPATH, &p))) { r = p; CoTaskMemFree(p); } i->Release(); } f->Release(); return r;
}
static bool hasOtherFiles(const W& d) {
    if (!exists(d) || exists(d + L"\\install.log")) return false;
    WIN32_FIND_DATAW q; HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &q); bool any = false; if (h == INVALID_HANDLE_VALUE) return false;
    do any |= wcscmp(q.cFileName, L".") && wcscmp(q.cFileName, L".."); while (FindNextFileW(h, &q)); FindClose(h); return any;
}
static void go() {
    folder = textOf(eDir); W bad;
    if (folder.size() < 4 || folder[1] != L':' || folder[2] != L'\\') bad = L"Please choose a folder."; else if (hasOtherFiles(folder)) bad = L"That folder already has other files in it. Please choose an empty or new folder.";
    if (bad.empty()) { SetCursor(LoadCursor(0, IDC_WAIT)); install(folder, textOf(eRom), SendMessageW(cDesk, BM_GETCHECK, 0, 0) == BST_CHECKED, bad); }
    if (!bad.empty()) { MessageBoxW(win, bad.c_str(), TITLE, MB_ICONINFORMATION); examine(); return; }
    done = true; for (HWND h : {lRom, eRom, bRom, lDir, eDir, bDir, cDesk, tDesk, note}) ShowWindow(h, SW_HIDE);
    SetWindowTextW(verdict, L"Ready to race.\nPress F1 in the menu for the controls."); SetWindowTextW(bGo, L"Play"); SetWindowTextW(bNo, L"Close"); InvalidateRect(win, 0, TRUE);
}
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_CTLCOLORSTATIC) { const HWND q = (HWND)b; SetTextColor((HDC)a, q == verdict && !done && GetWindowTextLengthW(eRom) ? good ? RGB(130, 230, 150) : RGB(255, 150, 130) : q == note ? RGB(150, 156, 184) : RGB(225, 228, 240)); SetBkColor((HDC)a, BACK); return (LRESULT)back; }
    if (m == WM_PAINT) { PAINTSTRUCT p; HDC d = BeginPaint(w, &p); SetBkMode(d, TRANSPARENT); DrawIconEx(d, px(32), px(20), LoadImageW(GetModuleHandle(0), MAKEINTRESOURCEW(1), IMAGE_ICON, px(56), px(56), LR_SHARED) ? (HICON)LoadImageW(GetModuleHandle(0), MAKEINTRESOURCEW(1), IMAGE_ICON, px(56), px(56), LR_SHARED) : 0, px(56), px(56), 0, 0, DI_NORMAL);
        SetTextColor(d, RGB(255, 208, 90)); SelectObject(d, big); TextOutW(d, px(104), px(18), TITLE, (int)wcslen(TITLE)); const W t = L"Version " VERSION ". Free software, not affiliated with SEGA."; SetTextColor(d, RGB(150, 156, 184)); SelectObject(d, font); TextOutW(d, px(105), px(54), t.c_str(), (int)t.size()); EndPaint(w, &p); return 0; }
    if (m == WM_COMMAND && (HWND)b == eRom && HIWORD(a) == EN_CHANGE) { good = false; EnableWindow(bGo, FALSE); SetTimer(w, 1, 400, 0); return 0; }
    if (m == WM_TIMER) { KillTimer(w, 1); if (!done) examine(); return 0; }
    if (m == WM_COMMAND && HIWORD(a) == BN_CLICKED) { const HWND q = (HWND)b;
        if (q == bRom) { const W f = choose(false); if (!f.empty()) SetWindowTextW(eRom, f.c_str()); }
        if (q == bDir) { W f = choose(true); if (!f.empty()) { if (f.back() == L'\\') f.pop_back(); const W end = W(L"\\") + TITLE; if (f.size() < end.size() || _wcsicmp(f.c_str() + f.size() - end.size(), end.c_str())) f += end; SetWindowTextW(eDir, f.c_str()); } }
        if (q == tDesk) SendMessageW(cDesk, BM_CLICK, 0, 0);
        if (q == bNo) DestroyWindow(w);
        if (q == bGo && done) { ShellExecuteW(w, L"open", (folder + L"\\" + EXE).c_str(), 0, folder.c_str(), SW_SHOW); DestroyWindow(w); } else if (q == bGo && good) go();
        return 0; }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(w, m, a, b);
}
int WINAPI wWinMain(HINSTANCE I, HINSTANCE, PWSTR, int) {
    CoInitialize(0); int c; wchar_t** v = CommandLineToArgvW(GetCommandLineW(), &c); bool silent = false, desktop = true, removing = false; W rom, gone, bad;
    for (int i = 1; i < c; i++) { const W a = v[i]; if (a == L"/S") silent = true; else if (a == L"/NODESKTOP") desktop = false; else if (a == L"/uninstall") removing = true; else if (a.rfind(L"/D=", 0) == 0) folder = a.substr(3); else if (a.rfind(L"/ROM=", 0) == 0) rom = a.substr(5); else if (a.rfind(L"/remove=", 0) == 0) gone = a.substr(8); }
    if (!gone.empty()) {                            // second half of the uninstaller: it runs from a copy, so the folder can be emptied
        const bool ok = uninstall(gone, bad); if (!silent) MessageBoxW(0, ok ? (W(TITLE) + L" was removed." + (exists(gone) ? L" Your own files were kept in:\n" + gone : L"")).c_str() : bad.c_str(), TITLE, ok ? MB_ICONINFORMATION : MB_ICONERROR);
        launch(L"cmd.exe /c ping -n 3 127.0.0.1 >nul & del \"" + self() + L"\"", known(FOLDERID_Windows).c_str()); return ok ? 0 : 1; }
    if (removing) {
        const W d = folderOf(self()); if (!exists(d + L"\\install.log")) return 1;
        if (!silent && MessageBoxW(0, (W(L"Remove ") + TITLE + L" from this computer?").c_str(), TITLE, MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;
        wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t); const W copy = W(t) + L"outrump-uninstall-" + std::to_wstring(GetCurrentProcessId()) + L".exe"; if (!CopyFileW(self().c_str(), copy.c_str(), FALSE)) return 1;
        return launch(L"\"" + copy + L"\" \"/remove=" + d + L"\"" + (silent ? L" /S" : L""), t) ? 0 : 1; }
    if (folder.empty()) folder = previous();
    if (folder.empty()) folder = known(FOLDERID_LocalAppData) + L"\\Programs\\" + TITLE;
    if (rom.empty()) for (const W& f : {folder + L"\\" + ROM, folderOf(self()) + L"\\" + ROM}) if (rom.empty() && exists(f)) rom = f;      // already installed, or next to this installer
    if (silent) { std::string why; return !check(rom, why) ? 2 : install(folder, rom, desktop, bad) ? 0 : 1; }
    SetProcessDPIAware(); { HDC d = GetDC(0); scale = GetDeviceCaps(d, LOGPIXELSY) / 96.; ReleaseDC(0, d); } INITCOMMONCONTROLSEX ic{sizeof ic, ICC_STANDARD_CLASSES}; InitCommonControlsEx(&ic); back = CreateSolidBrush(BACK);
    WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = I; wc.lpszClassName = L"outrump-setup"; wc.hCursor = LoadCursor(0, IDC_ARROW); wc.hbrBackground = back; wc.hIcon = LoadIconW(I, MAKEINTRESOURCEW(1)); RegisterClassW(&wc);
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX; RECT r{0, 0, px(560), px(396)}; AdjustWindowRect(&r, style, FALSE); const int an = r.right - r.left, al = r.bottom - r.top;
    win = CreateWindowExW(WS_EX_COMPOSITED, L"outrump-setup", L"" NAME " v" VERSION " - Setup", style | WS_CLIPCHILDREN, (GetSystemMetrics(SM_CXSCREEN) - an) / 2, (GetSystemMetrics(SM_CYSCREEN) - al) / 2, an, al, 0, 0, I, 0);
    auto newFont = [&](int s, int w) { return CreateFontW(-px(s), 0, 0, 0, w, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"); }; font = newFont(15, FW_NORMAL); big = newFont(26, FW_SEMIBOLD);
    auto add = [&](const wchar_t* cl, const wchar_t* t, DWORD s, int x, int y, int w, int h) { HWND q = CreateWindowExW(!wcscmp(cl, L"EDIT") ? WS_EX_CLIENTEDGE : 0, cl, t, WS_CHILD | WS_VISIBLE | s, px(x), px(y), px(w), px(h), win, 0, I, 0); SendMessageW(q, WM_SETFONT, (WPARAM)font, TRUE); return q; };
    verdict = add(L"STATIC", L"", SS_NOPREFIX, 32, 132, 496, 66); lRom = add(L"STATIC", L"Your ROM set:", 0, 32, 92, 100, 22); eRom = add(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, 136, 90, 296, 28); bRom = add(L"BUTTON", L"Browse...", WS_TABSTOP, 440, 89, 88, 30);
    lDir = add(L"STATIC", L"Install in:", 0, 32, 212, 100, 22); eDir = add(L"EDIT", folder.c_str(), WS_TABSTOP | ES_AUTOHSCROLL, 136, 210, 296, 28); bDir = add(L"BUTTON", L"Browse...", WS_TABSTOP, 440, 209, 88, 30);
    cDesk = add(L"BUTTON", L"", WS_TABSTOP | BS_AUTOCHECKBOX, 136, 250, 18, 24); tDesk = add(L"STATIC", L"Desktop shortcut", SS_NOTIFY, 158, 252, 200, 22); SendMessageW(cDesk, BM_SETCHECK, desktop ? BST_CHECKED : BST_UNCHECKED, 0);
    note = add(L"STATIC", L"A copy of your ROM set is kept with the program. Your file is not changed, and it is never sent anywhere.", 0, 32, 288, 496, 44);
    bGo = add(L"BUTTON", L"Install", WS_TABSTOP | BS_DEFPUSHBUTTON, 328, 346, 96, 32); bNo = add(L"BUTTON", L"Cancel", WS_TABSTOP, 432, 346, 96, 32);
    SetWindowTextW(eRom, rom.c_str()); examine(); ShowWindow(win, SW_SHOW); SetForegroundWindow(win); SetFocus(good ? bGo : bRom);
    MSG m; while (GetMessageW(&m, 0, 0, 0) > 0) if (!IsDialogMessageW(win, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    CoUninitialize(); return 0;
}
