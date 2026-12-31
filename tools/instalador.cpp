// TvC Stars installer: one exe = this stub + appended zip (tools + source) + 16-byte trailer {u64 offset, u32 files, u32 'TVCS'}, with the 64-byte signature of all the previous bytes just before it.
// Asks only for the user's game disc (ISO/RVZ/WBFS) and a folder; builds the native PC version there with the bundled toolchain.
// Also: update (GitHub releases, or this installer's newer payload), uninstall, links. Uses only what Windows ships (tar.exe, WinHTTP).
// No game files are included. Build: clang++ -O2 -municode -mwindows instalador.cpp -lgdiplus -lole32 -lshell32 -lwinhttp -ldwmapi -luuid -lbcrypt -static
#define UNICODE
#define _WIN32_WINNT 0x0A00
#define WINVER 0x0A00
#define _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <algorithm>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <winhttp.h>
#include <bcrypt.h>
#include "../runtime/credits.h"
#include "../runtime/i18n.h"
#include "../runtime/integrity.h"
#include "firma_publica.h"
#include "../runtime/gamefont.h"
#include <string>
#include <vector>
#include <mutex>
#include <atomic>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <cmath>
using namespace Gdiplus;
using std::wstring;

static const wchar_t* VER = L"0.5.5";
static const wchar_t* APP = L"TvC Stars";
static const wchar_t* URL_GH = L"https://github.com/kensaiken/TvC-Stars";
static const wchar_t* URL_TW = L"https://www.twitch.tv/ilesraider";
static const wchar_t* URL_PT = L"https://www.patreon.com/cw/ilesraider/membership";
static const wchar_t* REG = L"Software\\TvC Stars";
static const wchar_t* REG_UN = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\TvC Stars";
static int g_ul = -1;   // UI language pref (tvc.ini ui_lang; -1 = Windows language)
static int UL() { return ui_lang_resolve(g_ul); }
static const wchar_t* T(const wchar_t* s) { return i18n_tr(s, UL()); }
static wstring F(const wchar_t* fmt, ...) { wchar_t b[2048]; va_list ap; va_start(ap, fmt); vswprintf(b, 2048, i18n_tr(fmt, UL()), ap); va_end(ap); return b; }
static const float W = 920; static float H = 640;   // the launcher is taller (release notes panel)

// ---------- state ----------
static HWND hwnd; static float S = 1;
static wstring iso, iso_info, dest, inst_dir, inst_ver, me;
static int iso_ok = -1;                 // -1 none, 0 not supported, 1 ok
static uint64_t pay_off; static uint32_t pay_files;
enum { IDLE, WORK, DONE, FAIL } mode = IDLE; static bool want_hd = true, want_arp = true;   // want_arp: entry in Windows "Add or remove programs" (#22)
static bool want_bso; static wstring jp_iso;   // optional Japanese soundtrack (Cross Generation of Heroes disc)
static std::mutex mu; static wstring st_title, st_detail; static float prog = -1;   // -1 = indeterminate
static std::atomic<HANDLE> child{0}; static std::atomic<bool> cancel{false};
static wstring logpath; static FILE* glog;
static float mx = -1, my = -1; static int hot = -1, down = -1; static DWORD t0;
static bool auto_update, auto_install;
static bool launcher() { return !pay_off && !inst_dir.empty(); }   // installed stub (no payload): game launcher
static std::mutex nv_mu; static wstring new_ver; static wstring notes, notes_ver; static int notes_st = 0; static float notes_scroll = 0, notes_max = 0;   // notes_st: 0 loading, 1 ok, -1 failed                    // newer release on GitHub, if any
static void play();

static void set_status(const wstring& t, const wstring& d, float p) { std::lock_guard<std::mutex> l(mu); st_title = t; st_detail = d; prog = p; }
static void set_detail(const wstring& d) { std::lock_guard<std::mutex> l(mu); st_detail = d; }
static void set_prog(float p) { std::lock_guard<std::mutex> l(mu); prog = p; }
static void logw(const char* s) { if (glog) { fputs(s, glog); fflush(glog); } }
static bool exists(const wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static wstring u2w(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, 0, 0); wstring w(n ? n - 1 : 0, 0); if (n) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n); return w; }
static std::string w2u(const wstring& s) { int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, 0, 0, 0, 0); std::string o(n ? n - 1 : 0, 0); if (n) WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, &o[0], n, 0, 0); return o; }
static int vcmp(const wstring& a, const wstring& b) { int x[3] = {}, y[3] = {}; swscanf(a.c_str(), L"%d.%d.%d", x, x + 1, x + 2); swscanf(b.c_str(), L"%d.%d.%d", y, y + 1, y + 2);
    for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1; return 0; }

// ---------- registry ----------
static wstring reg_get(const wchar_t* key, const wchar_t* name) { wchar_t b[1024]; DWORD n = sizeof b; if (RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_SZ, 0, b, &n) == ERROR_SUCCESS) return b; return L""; }
static void reg_set(HKEY k, const wchar_t* name, const wstring& v) { RegSetValueExW(k, name, 0, REG_SZ, (const BYTE*)v.c_str(), DWORD((v.size() + 1) * 2)); }
static void load_install() { inst_dir = reg_get(REG, L"InstallDir"); inst_ver = reg_get(REG, L"Version"); if (!inst_dir.empty() && !exists(inst_dir + L"\\TvC_Stars\\tvc.exe")) inst_dir.clear(), inst_ver.clear();
    if (!inst_dir.empty()) if (FILE* f = _wfopen((inst_dir + L"\\TvC_Stars\\tvc.ini").c_str(), L"rb")) { char l[256]; while (fgets(l, sizeof l, f)) if (!strncmp(l, "ui_lang=", 8)) g_ul = atoi(l + 8); fclose(f); } }

// ---------- disc probe ----------
static std::string disc_id(const wstring& p) {   // game ID of an ISO / RVZ / WIA / WBFS, "" if not a Wii disc
    FILE* f = _wfopen(p.c_str(), L"rb"); if (!f) return ""; unsigned char b[0x400] = {}; size_t n = fread(b, 1, sizeof b, f); fclose(f);
    size_t o = 0; if (!memcmp(b, "RVZ\x01", 4) || !memcmp(b, "WIA\x01", 4)) o = 0x58; else if (!memcmp(b, "WBFS", 4)) o = 0x200;
    if (n < o + 0x60 || b[o + 0x18] != 0x5D || b[o + 0x19] != 0x1C || b[o + 0x1A] != 0x9E || b[o + 0x1B] != 0xA3) return "";
    return std::string((const char*)b + o, 6);
}
static void probe_iso() {
    iso_ok = 0; iso_info = T(L"No se puede leer el archivo.");
    FILE* f = _wfopen(iso.c_str(), L"rb"); if (!f) return;
    unsigned char b[0x400] = {}; size_t n = fread(b, 1, sizeof b, f); _fseeki64(f, 0, SEEK_END); double gb = _ftelli64(f) / 1073741824.0; fclose(f);
    size_t o = 0; if (!memcmp(b, "RVZ\x01", 4) || !memcmp(b, "WIA\x01", 4)) o = 0x58; else if (!memcmp(b, "WBFS", 4)) o = 0x200;
    if (n < o + 0x60 || b[o + 0x18] != 0x5D || b[o + 0x19] != 0x1C || b[o + 0x1A] != 0x9E || b[o + 0x1B] != 0xA3) { iso_info = T(L"No es un disco de Wii (usa una ISO, RVZ o WBFS)."); return; }
    char id[7] = {}; memcpy(id, b + o, 6); wchar_t t[160];
    if (!strcmp(id, "STKP08")) { iso_ok = 1; swprintf(t, 160, T(L"Tatsunoko vs. Capcom: Ultimate All-Stars · Europa · %.1f GB"), gb); }
    else if (!strncmp(id, "STK", 3)) swprintf(t, 160, T(L"Versión %hs: de momento solo es compatible la europea (STKP08)."), id);
    else swprintf(t, 160, T(L"Este disco (%hs) no es Tatsunoko vs. Capcom."), id);
    iso_info = t;
}

// ---------- processes ----------
// runs cmd hidden, feeds every output line to fn; returns exit code (-1 = could not start / cancelled)
template <class F> static int run(const wstring& cmd, const wstring& cwd, F fn) {
    SECURITY_ATTRIBUTES sa = {sizeof sa, 0, TRUE}; HANDLE rd, wr; if (!CreatePipe(&rd, &wr, &sa, 0)) return -1; SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si = {sizeof si}; si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE; si.hStdOutput = si.hStdError = wr; si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi; wstring c = cmd; { std::string l = "\n> " + w2u(cmd) + "\n"; logw(l.c_str()); }
    if (!CreateProcessW(0, &c[0], 0, 0, TRUE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, 0, cwd.empty() ? 0 : cwd.c_str(), &si, &pi)) { CloseHandle(rd); CloseHandle(wr); logw("(no se pudo iniciar)\n"); return -1; }
    CloseHandle(wr); child = pi.hProcess; std::string line; char buf[4096]; DWORD got;
    while (ReadFile(rd, buf, sizeof buf, &got, 0) && got) { if (glog) fwrite(buf, 1, got, glog);
        for (DWORD i = 0; i < got; i++) { char ch = buf[i]; if (ch == '\n' || ch == '\r') { if (!line.empty()) fn(line); line.clear(); } else line += ch; } }
    if (!line.empty()) fn(line); if (glog) fflush(glog);
    WaitForSingleObject(pi.hProcess, INFINITE); DWORD rc = 1; GetExitCodeProcess(pi.hProcess, &rc); child = 0; CloseHandle(pi.hProcess); CloseHandle(pi.hThread); CloseHandle(rd);
    return cancel ? -1 : (int)rc;
}
static int run0(const wstring& cmd, const wstring& cwd) { return run(cmd, cwd, [](const std::string&) {}); }
static void rmtree(const wstring& p) { if (!exists(p)) return; wstring z = p + L'\0'; SHFILEOPSTRUCTW op = {}; op.wFunc = FO_DELETE; op.pFrom = z.c_str(); op.fFlags = FOF_NO_UI; SHFileOperationW(&op); }
static bool copytree(const wstring& s, const wstring& d) { CreateDirectoryW(d.c_str(), 0); WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((s + L"\\*").c_str(), &fd); if (h == INVALID_HANDLE_VALUE) return false; bool ok = true;
    do { wstring n = fd.cFileName; if (n == L"." || n == L"..") continue; if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ok &= copytree(s + L"\\" + n, d + L"\\" + n); else ok &= !!CopyFileW((s + L"\\" + n).c_str(), (d + L"\\" + n).c_str(), FALSE); } while (FindNextFileW(h, &fd));
    FindClose(h); return ok; }
static void shortcut(const wstring& lnk, const wstring& target, const wstring& dir, const wstring& args, const wstring& icon) {
    IShellLinkW* s = 0; if (FAILED(CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&s))) return;
    s->SetPath(target.c_str()); s->SetWorkingDirectory(dir.c_str()); if (!args.empty()) s->SetArguments(args.c_str()); if (!icon.empty()) s->SetIconLocation(icon.c_str(), 0);
    IPersistFile* pf = 0; if (SUCCEEDED(s->QueryInterface(IID_IPersistFile, (void**)&pf))) { pf->Save(lnk.c_str(), TRUE); pf->Release(); } s->Release(); }
static wstring known(REFKNOWNFOLDERID id) { wchar_t* p = 0; wstring r; if (SUCCEEDED(SHGetKnownFolderPath(id, 0, 0, &p))) r = p; CoTaskMemFree(p); return r; }

// ---------- install / update ----------
static wstring fail_msg;
static bool step_fail(const wstring& m) { fail_msg = m; return false; }
static bool extract_payload() {
    set_status(T(L"Copiando las herramientas…"), L"", 0);
    wstring zip = dest + L"\\_setup.zip"; FILE* f = _wfopen(me.c_str(), L"rb"); FILE* o = _wfopen(zip.c_str(), L"wb"); if (!f || !o) { if (f) fclose(f); if (o) fclose(o); return step_fail(T(L"No se puede escribir en la carpeta elegida.")); }
    _fseeki64(f, 0, SEEK_END); int64_t end = _ftelli64(f) - 80, left = end - (int64_t)pay_off; _fseeki64(f, (int64_t)pay_off, SEEK_SET); static char buf[1 << 20]; int64_t tot = left;
    while (left > 0) { size_t c = fread(buf, 1, left > (int64_t)sizeof buf ? sizeof buf : (size_t)left, f); if (!c || fwrite(buf, 1, c, o) != c) break; left -= c; set_prog(0.03f * (1 - (float)left / tot)); }
    fclose(f); fclose(o); if (left) { DeleteFileW(zip.c_str()); return step_fail(T(L"No hay espacio suficiente en el disco.")); }
    rmtree(dest + L"\\fuente");   // stale sources from an older version
    wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH); uint32_t n = 0;
    int rc = run(L"\"" + wstring(sys) + L"\\tar.exe\" -mxvf \"" + zip + L"\" -C \"" + dest + L"\" --strip-components=1", L"", [&](const std::string& l) {
        if (l.size() > 2 && l[0] == 'x' && l[1] == ' ') { n++; if ((n & 63) == 0) { set_prog(0.03f + 0.09f * std::min(1.f, (float)n / std::max(1u, pay_files))); set_detail(u2w(l.substr(2))); } } });
    DeleteFileW(zip.c_str()); if (rc != 0) return step_fail(T(L"No se pudieron extraer los archivos (¿espacio libre?)."));
    return true;
}
static bool build(bool update) {
    wstring HT = dest + L"\\herramientas", TC = HT + L"\\toolchain", PY = L"\"" + TC + L"\\python\\python.exe\"", SRC = dest + L"\\fuente", WK = dest + L"\\trabajo", GO = dest + L"\\TvC_Stars";
    wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH); wstring path = TC + L"\\bin;" + sys + L";" + wstring(sys).substr(0, wcslen(sys) - 9); SetEnvironmentVariableW(L"PATH", path.c_str());
    wstring data, dol = GO + L"\\juego\\DATA\\sys\\main.dol";
    if (update) {   // do not carry damaged game data into the new list
        std::vector<integ::Item> bad, left; integ::check(GO, bad); integ::restore(GO, bad, left);
        for (auto& it : left) if (it.rel.compare(0, 6, L"juego\\") == 0) { logw((integ::u8(it.rel) + ": datos del juego modificados o incompletos\n").c_str()); return step_fail(T(L"Hay datos del juego dañados: abre el instalador completo y pulsa REINSTALAR con tu disco.")); } }
    if (update && exists(dol)) data = GO + L"\\juego\\DATA";
    else {
        set_status(T(L"Leyendo tu copia del juego…"), iso, -1); rmtree(WK); CreateDirectoryW(WK.c_str(), 0);
        if (run0(L"\"" + HT + L"\\dolphin\\DolphinTool.exe\" extract -i \"" + iso + L"\" -o \"" + WK + L"\\disco\" -q", L"") != 0) return step_fail(T(L"No se pudo leer el disco del juego."));
        if (exists(WK + L"\\disco\\DATA\\sys\\main.dol")) data = WK + L"\\disco\\DATA"; else if (exists(WK + L"\\disco\\sys\\main.dol")) data = WK + L"\\disco"; else return step_fail(T(L"El archivo no parece un disco de Wii válido."));
    }
    CreateDirectoryW(WK.c_str(), 0); set_status(T(L"Comprobando el juego…"), L"", 0.14f);
    if (run0(PY + L" tools\\checkdol.py \"" + data + L"\\sys\\main.dol\"", SRC) != 0) return step_fail(T(L"Este no es el juego correcto: hace falta la versión europea (STKP08)."));
    set_status(T(L"Traduciendo el código del juego a C…"), T(L"Unos minutos; el progreso avanza a saltos."), -1);
    rmtree(SRC + L"\\gen"); if (run0(PY + L" tools\\emit.py \"" + data + L"\\sys\\main.dol\" gen", SRC) != 0 || run0(PY + L" tools\\postpatch.py gen", SRC) != 0) return step_fail(T(L"Falló la traducción del código."));
    set_status(T(L"Compilando la versión para PC…"), T(L"Puede tardar 10-20 minutos; es normal."), 0.22f);
    if (run0(L"cmake -S . -B \"" + WK + L"\\build\" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_SUPPRESS_REGENERATION=ON", SRC) != 0) return step_fail(T(L"Falló la preparación de la compilación."));
    int rc = run(L"cmake --build \"" + WK + L"\\build\"", SRC, [](const std::string& l) { int a, b; if (l[0] == '[' && sscanf(l.c_str(), "[%d/%d]", &a, &b) == 2 && b > 0) {
        set_prog(0.22f + 0.73f * a / b); size_t p = l.find_last_of("/\\ "); set_detail(F(L"Compilando %d de %d", a, b) + L"  ·  " + u2w(p == std::string::npos ? l : l.substr(p + 1))); } });
    if (rc != 0) return step_fail(T(L"Falló la compilación."));
    rmtree(SRC + L"\\gen");
    set_status(T(L"Montando la carpeta del juego…"), L"", 0.96f);
    CreateDirectoryW(GO.c_str(), 0); wstring ini = GO + L"\\tvc.ini", keep = WK + L"\\tvc.ini.keep"; bool had = exists(ini); if (had) CopyFileW(ini.c_str(), keep.c_str(), FALSE);
    if (!copytree(SRC + L"\\dist", GO)) return step_fail(T(L"No se pudieron copiar los archivos del juego."));
    if (had) CopyFileW(keep.c_str(), ini.c_str(), FALSE);
    if (!CopyFileW((WK + L"\\build\\tvc.exe").c_str(), (GO + L"\\tvc.exe").c_str(), FALSE)) return step_fail(T(L"No se pudo copiar tvc.exe (¿está el juego abierto?)."));
    if (data != GO + L"\\juego\\DATA") { rmtree(GO + L"\\juego\\DATA"); CreateDirectoryW((GO + L"\\juego").c_str(), 0); if (!MoveFileExW(data.c_str(), (GO + L"\\juego\\DATA").c_str(), MOVEFILE_COPY_ALLOWED)) return step_fail(T(L"No se pudieron mover los datos del juego.")); }
    rmtree(WK); if (!integ::write_list(GO)) logw("(no se pudo crear integridad.txt: el juego no comprobara sus archivos)\n");
    return true;
}
// ---------- optional Japanese soundtrack ----------
// key=value line in tvc.ini (replaced or appended)
static void ini_set(const wstring& ini, const char* key, const char* val) {
    std::string s, out; if (FILE* f = _wfopen(ini.c_str(), L"rb")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f))) s.append(b, n); fclose(f); }
    bool done = false; size_t k = strlen(key), p = 0;
    while (p < s.size()) { size_t e = s.find('\n', p); std::string l = s.substr(p, e == std::string::npos ? std::string::npos : e - p + 1); p = e == std::string::npos ? s.size() : e + 1;
        if (!l.compare(0, k, key) && l.size() > k && l[k] == '=') { if (!done) out += std::string(key) + "=" + val + "\n"; done = true; } else out += l; }
    if (!done) { if (!out.empty() && out.back() != '\n') out += "\n"; out += std::string(key) + "=" + val + "\n"; }
    if (FILE* f = _wfopen(ini.c_str(), L"wb")) { fwrite(out.data(), 1, out.size(), f); fclose(f); }
}
static bool hak_installed() { return !inst_dir.empty() && exists(inst_dir + L"\\TvC_Stars\\mods\\fpack\\chr\\ts2\\0000.fpk"); }
static bool bso_installed() { return !inst_dir.empty() && exists(inst_dir + L"\\TvC_Stars\\bso_jp\\bgm.srt"); }
// Japanese disc (Cross Generation of Heroes, RF7J08; .zip with the disc inside is fine) -> TvC_Stars\bso_jp\ (bgm.srt + s_bgm_01-18), bso=1,
// and Hakushon Daimao -> TvC_Stars\mods\ (tools/hakmod builds him from both discs and checks the result)
static bool install_bso(wstring disc) {
    wstring HT = inst_dir + L"\\herramientas", GO = inst_dir + L"\\TvC_Stars", WK = inst_dir + L"\\trabajo_bso";
    wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH); rmtree(WK); CreateDirectoryW(WK.c_str(), 0);
    auto ends = [](const wstring& s, const wchar_t* e) { size_t n = s.size(), m = wcslen(e); return n > m && !_wcsicmp(s.c_str() + n - m, e); };
    if (ends(disc, L".zip")) {
        set_status(T(L"Contenido japonés: descomprimiendo el disco…"), disc, -1);
        if (run0(L"\"" + wstring(sys) + L"\\tar.exe\" -xf \"" + disc + L"\" -C \"" + WK + L"\"", L"") != 0) { rmtree(WK); return step_fail(T(L"No se pudo descomprimir el .zip del disco japonés.")); }
        disc.clear(); WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((WK + L"\\*").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) { do { wstring f = fd.cFileName; if (ends(f, L".rvz") || ends(f, L".iso") || ends(f, L".wbfs") || ends(f, L".wia") || ends(f, L".gcz")) { disc = WK + L"\\" + f; break; } } while (FindNextFileW(h, &fd)); FindClose(h); }
        if (disc.empty()) { rmtree(WK); return step_fail(T(L"El .zip no contiene un disco de Wii (ISO, RVZ o WBFS).")); }
    }
    std::string id = disc_id(disc);
    if (id.compare(0, 4, "RF7J")) { rmtree(WK); return step_fail(id.empty() ? T(L"El archivo elegido no es un disco de Wii.") : F(L"Ese disco (%ls) no es Tatsunoko vs. Capcom: Cross Generation of Heroes (Japón, RF7J08).", u2w(id).c_str())); }
    set_status(T(L"Contenido japonés: leyendo el disco…"), disc, -1);
    if (run0(L"\"" + HT + L"\\dolphin\\DolphinTool.exe\" extract -i \"" + disc + L"\" -o \"" + WK + L"\\jp\" -p DATA -s snd/stream -q", L"") != 0) { rmtree(WK); return step_fail(T(L"No se pudo leer el disco japonés.")); }
    wstring src = WK + L"\\jp\\DATA\\files\\snd\\stream", dst = GO + L"\\bso_jp"; if (!exists(src + L"\\bgm.srt")) src = WK + L"\\jp\\files\\snd\\stream";
    if (!exists(src + L"\\bgm.srt")) { rmtree(WK); return step_fail(T(L"El disco japonés no tiene la música esperada.")); }
    bool had = bso_installed(); CreateDirectoryW(dst.c_str(), 0); bool ok = !!CopyFileW((src + L"\\bgm.srt").c_str(), (dst + L"\\bgm.srt").c_str(), FALSE);
    for (int k = 1; k <= 18 && ok; k++) { wchar_t nm[32]; swprintf(nm, 32, L"\\s_bgm_%02d.ssd", k); ok = !!CopyFileW((src + nm).c_str(), (dst + nm).c_str(), FALSE); }
    if (!ok) { rmtree(WK); return step_fail(T(L"No se pudo copiar la música japonesa.")); }
    if (!had) ini_set(GO + L"\\tvc.ini", "bso", "1");
    for (const wchar_t* d : {L"fpack/chr/hak", L"fpack/chr/gac", L"fpack/chrtex/hak", L"fpack/game", L"fpack/menu", L"fpack/story/cmn", L"fpack/story/hak", L"fpack/gallary/chr2d/hak", L"fpack/gallary/movie/hak", L"snd/se"})
        if (ok) ok = run0(L"\"" + HT + L"\\dolphin\\DolphinTool.exe\" extract -i \"" + disc + L"\" -o \"" + WK + L"\\jp\" -p DATA -s " + d + L" -q", L"") == 0;
    wstring fp = WK + L"\\jp\\DATA\\files\\fpack"; if (!exists(fp)) fp = WK + L"\\jp\\files\\fpack";
    set_status(T(L"Contenido japonés: creando a Hakushon Daimao…"), T(L"Unos 5 minutos."), -1);
    // -I: only the bundled Python, whatever the PC has installed
    if (ok) ok = run0(L"\"" + HT + L"\\toolchain\\python\\python.exe\" -I -B \"" + inst_dir + L"\\fuente\\tools\\hakmod\\build.py\" \"" + GO + L"\\juego\\DATA\\files\\fpack\" \"" + fp + L"\" \"" + GO + L"\\mods\"", L"") == 0;
    rmtree(WK); if (!ok) return step_fail(T(L"La música japonesa está instalada, pero no se pudo crear a Hakushon con este disco."));
    return true;
}
// character illustrations at 3x, made here with the bundled upscaler -> TvC_Stars\textures (tools/hdart.py). Optional: without it the
// game shows the original ones, so a PC where the upscaler cannot run (no Vulkan) is not an error. Existing ones are kept.
static void hd_art() {
    wstring HT = inst_dir + L"\\herramientas", GO = inst_dir + L"\\TvC_Stars";
    set_status(T(L"Mejorando las ilustraciones de los personajes…"), T(L"Alrededor de un minuto."), -1);
    if (run0(L"\"" + HT + L"\\toolchain\\python\\python.exe\" -I -B \"" + inst_dir + L"\\fuente\\tools\\hdart.py\" \"" + GO + L"\\juego\\DATA\\files\\fpack\" \"" + GO + L"\\mods\" \"" + HT + L"\\realesrgan\" \"" + GO + L"\\textures\\ilustraciones\"", L"") != 0) logw("(ilustraciones HD: no se pudieron crear todas; se usan las originales)\n");
}
static void finish_install() {
    // the stub (this exe without payload) stays as "TvC Stars Setup.exe" for update / uninstall
    wstring stub = dest + L"\\TvC Stars Setup.exe";
    if (pay_off && _wcsicmp(me.c_str(), stub.c_str())) { FILE* f = _wfopen(me.c_str(), L"rb"); FILE* o = 0; for (int i = 0; i < 50 && !(o = _wfopen(stub.c_str(), L"wb")); i++) Sleep(100); if (f && o) { static char b[1 << 16]; uint64_t left = pay_off; while (left) { size_t c = fread(b, 1, left > sizeof b ? sizeof b : (size_t)left, f); if (!c) break; fwrite(b, 1, c, o); left -= c; } } if (f) fclose(f); if (o) fclose(o); }
    inst_dir = dest; inst_ver = VER; if (_wgetenv(L"TVC_SETUP_TEST")) return;   // test runs: no registry / shortcuts
    HKEY k; if (RegCreateKeyExW(HKEY_CURRENT_USER, REG, 0, 0, 0, KEY_WRITE, 0, &k, 0) == ERROR_SUCCESS) { reg_set(k, L"InstallDir", dest); reg_set(k, L"Version", VER); DWORD na = !want_arp; RegSetValueExW(k, L"NoArp", 0, REG_DWORD, (BYTE*)&na, 4); RegCloseKey(k); }
    if (!want_arp) RegDeleteTreeW(HKEY_CURRENT_USER, REG_UN);
    else if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_UN, 0, 0, 0, KEY_WRITE, 0, &k, 0) == ERROR_SUCCESS) { reg_set(k, L"DisplayName", L"TvC Stars"); reg_set(k, L"DisplayVersion", VER); reg_set(k, L"Publisher", L"ilesraider");
        reg_set(k, L"InstallLocation", dest); reg_set(k, L"DisplayIcon", dest + L"\\TvC_Stars\\tvc.exe"); reg_set(k, L"UninstallString", L"\"" + stub + L"\" /uninstall"); reg_set(k, L"URLInfoAbout", URL_GH);
        DWORD one = 1; RegSetValueExW(k, L"NoModify", 0, REG_DWORD, (BYTE*)&one, 4); RegSetValueExW(k, L"NoRepair", 0, REG_DWORD, (BYTE*)&one, 4); RegCloseKey(k); }
    wstring desk = known(FOLDERID_Desktop), sm = known(FOLDERID_Programs) + L"\\TvC Stars", out = dest + L"\\TvC_Stars", ico = out + L"\\tvc.exe";
    for (const wchar_t* old : {L"TvC Stars - Preparar.lnk", L"TvC Stars - Jugar.lnk", L"TvC Stars - Online.lnk", L"TvC Stars Online.lnk"}) DeleteFileW((desk + L"\\" + old).c_str());
    CreateDirectoryW(sm.c_str(), 0); DeleteFileW((sm + L"\\TvC Stars Online.lnk").c_str());   // online is now a main-menu option
    shortcut(desk + L"\\TvC Stars.lnk", stub, dest, L"", ico);   // the launcher: Jugar / Actualizar / Desinstalar
    shortcut(sm + L"\\TvC Stars.lnk", stub, dest, L"", ico);
    shortcut(sm + L"\\TvC Stars (directo, sin launcher).lnk", out + L"\\Jugar.bat", out, L"", ico);
    DeleteFileW((sm + L"\\Actualizar o desinstalar TvC Stars.lnk").c_str());
    inst_dir = dest; inst_ver = VER;
}
static bool payload_signed();   // official copy check, below
static bool hak_old;             // Hakushon's files were made by an older version: they need the Japanese disc again
static void hak_check();
static const wchar_t* HAK_OLD = L"Hakushon tiene correcciones: pulsa «Actualizar contenido japonés» en el launcher.";
static DWORD WINAPI worker(LPVOID p) {
    bool update = p != 0; CoInitializeEx(0, COINIT_APARTMENTTHREADED);
    SHCreateDirectoryExW(0, dest.c_str(), 0); logpath = dest + L"\\instalacion.log"; glog = _wfopen(logpath.c_str(), L"w");
    set_status(T(L"Preparando…"), L"", -1);
    bool ok = !pay_off || payload_signed() || step_fail(T(L"⚠  Esta copia no coincide con la oficial. Descárgala solo de github.com/kensaiken/TvC-Stars"));
    ok = ok && (!pay_off || extract_payload()) && build(update); if (ok) finish_install();
    wstring bso_err; if (ok && want_bso && !jp_iso.empty() && !update && !install_bso(jp_iso)) bso_err = F(L"  (Contenido japonés no instalado: %ls)", fail_msg.c_str());
    if (ok) { hd_art(); hak_check(); if (hak_old) bso_err += L"  " + wstring(T(HAK_OLD)); }
    if (glog) { fclose(glog); glog = 0; }
    bool hd = ok && want_hd && !update; if (hd) ShellExecuteW(0, L"open", (inst_dir + L"\\Mejorar_videos.bat").c_str(), 0, inst_dir.c_str(), SW_SHOWMINNOACTIVE);
    if (ok) { set_status(update ? T(L"¡Actualizado!") : T(L"¡Listo para jugar!"), (hd ? T(L"Los vídeos HD se están generando en segundo plano (ventana minimizada). Ya puedes jugar.") : T(L"Accesos en el escritorio. Opcional: «Vídeos HD» reescala los vídeos con IA (30-90 min).")) + bso_err, 1); mode = DONE; }
    else { set_status(cancel ? T(L"Instalación cancelada") : T(L"No se pudo completar"), cancel ? L"" : fail_msg, -2); mode = FAIL; }
    InvalidateRect(hwnd, 0, FALSE); CoUninitialize(); return 0;
}
// launcher: add the Japanese soundtrack to an existing install
static DWORD WINAPI bso_worker(LPVOID) {
    CoInitializeEx(0, COINIT_APARTMENTTHREADED); logpath = inst_dir + L"\\instalacion_bso.log"; glog = _wfopen(logpath.c_str(), L"w");
    bool ok = install_bso(jp_iso); if (ok) { hd_art(); hak_check(); } if (glog) { fclose(glog); glog = 0; }
    if (ok) { set_status(T(L"¡Contenido japonés instalado!"), T(L"Hakushon Daimao ya se puede elegir. La música se cambia en el juego: F1 → Juego → Banda sonora."), 1); mode = DONE; }
    else { set_status(T(L"No se pudo instalar el contenido japonés"), fail_msg, -2); mode = FAIL; }
    InvalidateRect(hwnd, 0, FALSE); CoUninitialize(); return 0;
}
// "tvc.exe found damaged files" -> /repair <folder>: good copies first (instant); rebuild only when tvc.exe has none
static DWORD WINAPI repair_worker(LPVOID) {
    CoInitializeEx(0, COINIT_APARTMENTTHREADED); logpath = inst_dir + L"\\reparacion.log"; glog = _wfopen(logpath.c_str(), L"w"); wstring GO = inst_dir + L"\\TvC_Stars"; bool ok = true;
    std::vector<integ::Item> bad, left; integ::State s = integ::check(GO, bad); for (auto& it : bad) logw((integ::u8(it.rel) + "\n").c_str());
    if (s == integ::Damaged) {
        integ::restore(GO, bad, left); bool data = false; for (auto& it : left) data |= it.rel.compare(0, 6, L"juego\\") == 0;
        if (data) ok = step_fail(T(L"Hay datos del juego dañados: abre el instalador completo y pulsa REINSTALAR con tu disco."));
        else if (bad.empty() || !left.empty()) ok = build(true); }
    if (glog) { fclose(glog); glog = 0; }
    if (ok) { set_status(T(L"¡Reparado!"), T(L"Los archivos del juego están bien. Ya puedes jugar."), 1); mode = DONE; }
    else { set_status(cancel ? T(L"Instalación cancelada") : T(L"No se pudo completar"), cancel ? L"" : fail_msg, -2); mode = FAIL; }
    InvalidateRect(hwnd, 0, FALSE); CoUninitialize(); return 0;
}
static void start(bool update) { cancel = false; mode = WORK; t0 = GetTickCount(); set_status(T(L"Preparando…"), L"", -1); CloseHandle(CreateThread(0, 0, worker, update ? (LPVOID)1 : 0, 0, 0)); }

// ---------- uninstall ----------
static void uninstall() {
    if (inst_dir.empty()) { MessageBoxW(hwnd, T(L"TvC Stars no está instalado en este PC."), APP, MB_ICONINFORMATION); return; }
    if (MessageBoxW(hwnd, F(L"Se borrará TvC Stars de:\n%ls\n\nIncluye las partidas guardadas, capturas y la copia del juego que se montó. Tu archivo ISO/RVZ original no se toca.\n\n¿Desinstalar?", inst_dir.c_str()).c_str(), APP, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    wstring desk = known(FOLDERID_Desktop); DeleteFileW((desk + L"\\TvC Stars.lnk").c_str()); DeleteFileW((desk + L"\\TvC Stars Online.lnk").c_str()); rmtree(known(FOLDERID_Programs) + L"\\TvC Stars");
    RegDeleteTreeW(HKEY_CURRENT_USER, REG); RegDeleteTreeW(HKEY_CURRENT_USER, REG_UN);
    wstring d = inst_dir; inst_dir.clear(); inst_ver.clear();
    if (me.size() > d.size() && !_wcsnicmp(me.c_str(), d.c_str(), d.size())) {   // running from inside: finish after exit
        wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH); wstring c = L"\"" + wstring(sys) + L"\\cmd.exe\" /c timeout /t 2 /nobreak >nul & rmdir /s /q \"" + d + L"\"";
        STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
        if (CreateProcessW(0, &c[0], 0, 0, FALSE, CREATE_NO_WINDOW, 0, tmp, &si, &pi)) { CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
        MessageBoxW(hwnd, T(L"TvC Stars se ha desinstalado."), APP, MB_ICONINFORMATION); PostQuitMessage(0); return; }
    rmtree(d); MessageBoxW(hwnd, T(L"TvC Stars se ha desinstalado."), APP, MB_ICONINFORMATION); InvalidateRect(hwnd, 0, FALSE);
}

// ---------- update ----------
static std::string http_get(const wchar_t* host, const wstring& path, const wchar_t* file = 0, std::atomic<float>* pr = 0) {
    std::string r; HINTERNET s = WinHttpOpen(L"TvCStars-Setup", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, 0, 0, 0); if (!s) return r;
    HINTERNET c = WinHttpConnect(s, host, INTERNET_DEFAULT_HTTPS_PORT, 0), q = c ? WinHttpOpenRequest(c, L"GET", path.c_str(), 0, 0, 0, WINHTTP_FLAG_SECURE) : 0;
    DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS; if (q) WinHttpSetOption(q, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof redir);
    if (q && WinHttpSendRequest(q, L"Accept: application/vnd.github+json\r\n", (DWORD)-1, 0, 0, 0, 0) && WinHttpReceiveResponse(q, 0)) {
        DWORD code = 0, sz = 4; WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &code, &sz, 0);
        wchar_t cl[32]; DWORD cn = sizeof cl; double total = WinHttpQueryHeaders(q, WINHTTP_QUERY_CONTENT_LENGTH, 0, cl, &cn, 0) ? _wtof(cl) : 0, got = 0;
        FILE* f = (code == 200 && file) ? _wfopen(file, L"wb") : 0; char b[1 << 16]; DWORD n;
        while (code == 200 && !cancel && WinHttpReadData(q, b, sizeof b, &n) && n) { if (f) fwrite(b, 1, n, f); else r.append(b, n); got += n; if (pr && total > 0) *pr = (float)(got / total); }
        if (f) { fclose(f); r = got > 0 && (!total || got == total) ? "ok" : ""; } }
    if (q) WinHttpCloseHandle(q); if (c) WinHttpCloseHandle(c); WinHttpCloseHandle(s); return r;
}
static std::string json_str(const std::string& j, const char* key, size_t from = 0) { size_t p = j.find(std::string("\"") + key + "\"", from); if (p == std::string::npos) return ""; p = j.find('"', j.find(':', p) + 1); size_t e = j.find('"', p + 1); return p == std::string::npos || e == std::string::npos ? "" : j.substr(p + 1, e - p - 1); }
static std::string json_text(const std::string& j, const char* key) {   // JSON string value with escapes decoded (UTF-8)
    size_t p = j.find(std::string("\"") + key + "\""); if (p == std::string::npos) return ""; p = j.find(':', p); if (p == std::string::npos) return ""; p = j.find('"', p); if (p == std::string::npos) return "";
    std::string o; auto put = [&](unsigned c) { if (c < 0x80) o += (char)c; else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); } else if (c < 0x10000) { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); } else { o += (char)(0xF0 | c >> 18); o += (char)(0x80 | (c >> 12 & 63)); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); } };
    for (size_t i = p + 1; i < j.size(); i++) { char c = j[i]; if (c == '"') break; if (c != '\\') { o += c; continue; } if (++i >= j.size()) break; c = j[i];
        if (c == 'n') o += '\n'; else if (c == 't') o += ' '; else if (c == 'r') {} else if (c == 'u' && i + 4 < j.size()) { unsigned u = strtoul(j.substr(i + 1, 4).c_str(), 0, 16); i += 4;
            if (u >= 0xD800 && u < 0xDC00 && i + 6 < j.size() && j[i + 1] == '\\' && j[i + 2] == 'u') { unsigned lo = strtoul(j.substr(i + 3, 4).c_str(), 0, 16); u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00); i += 6; } put(u); } else o += c; }
    return o;
}
static wstring md_clean(const wstring& b) {   // release notes in Markdown -> plain lines with bullets
    wstring out, line; size_t i = 0;
    auto flush = [&]() { size_t a = line.find_first_not_of(L" "); wstring l = a == wstring::npos ? L"" : line.substr(a);
        size_t k; while ((k = l.find(L"**")) != wstring::npos) l.erase(k, 2); while ((k = l.find(L"`")) != wstring::npos) l.erase(k, 1);
        if (!l.empty() && l[0] == L'#') { l = l.substr(l.find_first_not_of(L"# ") == wstring::npos ? l.size() : l.find_first_not_of(L"# ")); if (!out.empty()) out += L"\n"; }
        else if (l.size() > 1 && (l[0] == L'-' || l[0] == L'*') && l[1] == L' ') l = L"•  " + l.substr(2);
        if (!(l.empty() && (out.empty() || out.back() == L'\n'))) out += l + L"\n"; line.clear(); };
    for (; i < b.size(); i++) { if (b[i] == L'\n') flush(); else line += b[i]; } flush();
    while (!out.empty() && (out.back() == L'\n' || out.back() == L' ')) out.pop_back(); return out;
}
// ---------- official copy check: SHA-256 of this exe / of a download vs SHA256SUMS.txt published with each GitHub release ----------
static std::string sha256_file(const wstring& p, uint64_t limit = ~0ull) {
    std::string out; BCRYPT_ALG_HANDLE a = 0; BCRYPT_HASH_HANDLE h = 0; FILE* f = _wfopen(p.c_str(), L"rb"); if (!f) return out;
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, 0, 0) == 0 && BCryptCreateHash(a, &h, 0, 0, 0, 0, 0) == 0) {
        static unsigned char b[1 << 16]; uint64_t left = limit; size_t n;
        while (left && (n = fread(b, 1, left > sizeof b ? sizeof b : (size_t)left, f)) > 0) { BCryptHashData(h, b, (ULONG)n, 0); left -= n; }
        unsigned char d[32]; if (BCryptFinishHash(h, d, 32, 0) == 0) { char x[65]; for (int i = 0; i < 32; i++) sprintf(x + 2 * i, "%02x", d[i]); out = x; } }
    if (h) BCryptDestroyHash(h); if (a) BCryptCloseAlgorithmProvider(a, 0); fclose(f); return out;
}
static std::string unhex(const std::string& h) { std::string o; for (size_t i = 0; i + 1 < h.size() && isxdigit((unsigned char)h[i]) && isxdigit((unsigned char)h[i + 1]); i += 2) o += (char)strtoul(h.substr(i, 2).c_str(), 0, 16); return o; }
// ECDSA P-256 signature (tools/firmar.py) of a SHA-256 given in hex, against the public key built into this exe
static bool signed_ok(const std::string& hash_hex, const std::string& sig) {
    std::string h = unhex(hash_hex), pub = unhex(FIRMA_PUB); if (h.size() != 32 || sig.size() != 64 || pub.size() != 64) return false;
    struct { ULONG magic, n; char xy[64]; } k = {BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32, {}}; memcpy(k.xy, pub.data(), 64); bool ok = false; BCRYPT_ALG_HANDLE a = 0; BCRYPT_KEY_HANDLE key = 0;
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_ECDSA_P256_ALGORITHM, 0, 0) == 0 && BCryptImportKeyPair(a, 0, BCRYPT_ECCPUBLIC_BLOB, &key, (PUCHAR)&k, sizeof k, 0) == 0)
        ok = BCryptVerifySignature(key, 0, (PUCHAR)h.data(), 32, (PUCHAR)sig.data(), 64, 0) == 0;
    if (key) BCryptDestroyKey(key); if (a) BCryptCloseAlgorithmProvider(a, 0); return ok;
}
static std::string sha256_str(const std::string& d) {
    unsigned char o[32]; std::string out; BCRYPT_ALG_HANDLE a = 0; if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, 0, 0)) return out;
    if (BCryptHash(a, 0, 0, (PUCHAR)d.data(), (ULONG)d.size(), o, 32) == 0) { char x[65]; for (int i = 0; i < 32; i++) sprintf(x + 2 * i, "%02x", o[i]); out = x; } BCryptCloseAlgorithmProvider(a, 0); return out;
}
// tag with or without the leading v. "" = could not be downloaded; "?" = downloaded, but not signed by us
static std::string sums_for(const wstring& tag) {
    wstring t = (!tag.empty() && (tag[0] == L'v' || tag[0] == L'V')) ? tag.substr(1) : tag, u = L"/kensaiken/TvC-Stars/releases/download/v" + t + L"/SHA256SUMS.txt";
    std::string r = http_get(L"github.com", u), g = r.size() >= 64 ? http_get(L"github.com", u + L".sig") : std::string(); if (r.size() < 64 || g.empty()) return "";
    if (!signed_ok(sha256_str(r), unhex(g))) return "?";
    for (auto& c : r) c = (char)tolower((unsigned char)c);
    return r;
}
// the full installer carries its own signature: checked offline, before anything is extracted
static bool payload_signed() {
    static std::mutex m; static int st = -1; std::lock_guard<std::mutex> l(m); if (st >= 0) return st == 1;
    FILE* f = _wfopen(me.c_str(), L"rb"); if (!f) return false; char g[64]; _fseeki64(f, -80, SEEK_END); int64_t n = _ftelli64(f); bool rd = fread(g, 1, 64, f) == 64; fclose(f);
    st = rd && n > (int64_t)pay_off && signed_ok(sha256_file(me, (uint64_t)n), std::string(g, 64)); return st == 1;
}
static void hak_check() {   // compares his files with the list that comes with the source
    hak_old = false; if (!hak_installed()) return;
    FILE* f = _wfopen((inst_dir + L"\\fuente\\tools\\hakmod\\expected.txt").c_str(), L"rb"); if (!f) return; std::string e; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) e.append(b, n); fclose(f);
    for (size_t p = 0, q; !hak_old && (q = e.find('\n', p)) != std::string::npos; p = q + 1) if (q - p > 66) {
        std::string nm = e.substr(p + 66, q - p - 66); if (!nm.empty() && nm.back() == '\r') nm.pop_back();
        hak_old = sha256_file(inst_dir + L"\\TvC_Stars\\mods\\" + u2w(nm)) != e.substr(p, 64); }
}
static std::atomic<int> official{-1};   // -1 unknown (offline / old release), 0 does not match, 1 verified
static DWORD WINAPI verify_self(LPVOID) {
    if (pay_off) official = payload_signed();
    else { hak_check(); std::string sums = sums_for(VER); if (sums.empty()) return 0; std::string a = sha256_file(me); official = !a.empty() && sums.find(a) != std::string::npos; }
    InvalidateRect(hwnd, 0, FALSE); return 0;
}
static std::atomic<float> dl_prog{0};
static DWORD WINAPI updater(LPVOID) {
    set_status(T(L"Buscando actualizaciones…"), URL_GH, -1);
    std::string j = http_get(L"api.github.com", L"/repos/kensaiken/TvC-Stars/releases/latest"); wstring tag = u2w(json_str(j, "tag_name")); if (!tag.empty() && (tag[0] == L'v' || tag[0] == L'V')) tag = tag.substr(1);
    std::string url; for (size_t p = 0; (p = j.find("\"browser_download_url\"", p)) != std::string::npos; p++) { std::string u = json_str(j, "browser_download_url", p); if (u.size() > 4 && !_stricmp(u.c_str() + u.size() - 4, ".exe")) { url = u; break; } }
    wstring have = inst_ver.empty() ? VER : inst_ver;
    if (!tag.empty() && vcmp(tag, have) > 0 && vcmp(tag, VER) > 0 && !url.empty()) {
        wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp); wstring file = wstring(tmp) + L"TvC_Stars_Instalador_" + tag + L".exe"; size_t h = url.find("://"), sl = url.find('/', h + 3);
        set_status(F(L"Descargando la versión %ls…", tag.c_str()), u2w(url), 0); dl_prog = 0;
        std::atomic<bool> fin{false}; HANDLE t = CreateThread(0, 0, [](LPVOID a) -> DWORD { auto* f = (std::atomic<bool>*)a; while (!*f) { set_prog(dl_prog * 0.99f); Sleep(100); } return 0; }, &fin, 0, 0);
        std::string ok = http_get(u2w(url.substr(h + 3, sl - h - 3)).c_str(), u2w(url.substr(sl)), file.c_str(), &dl_prog); fin = true; WaitForSingleObject(t, INFINITE); CloseHandle(t);
        if (ok == "ok") { std::string sums = sums_for(tag), hh = sha256_file(file);
            if (sums.empty()) { DeleteFileW(file.c_str()); ok = ""; }   // no signed list, no update
            else if (hh.empty() || sums.find(hh) == std::string::npos) { DeleteFileW(file.c_str());
                set_status(T(L"La descarga no coincide con la oficial"), T(L"Su huella SHA-256 no está en la lista publicada en GitHub. No se ha instalado nada."), -2); mode = FAIL; InvalidateRect(hwnd, 0, FALSE); return 0; } }
        if (ok == "ok") { ShellExecuteW(0, L"open", file.c_str(), (L"/update \"" + inst_dir + L"\"").c_str(), 0, SW_SHOWNORMAL); mode = DONE; PostMessageW(hwnd, WM_CLOSE, 0, 0); return 0; }   // not WORK, or WM_CLOSE asks "cancel?" and the window stays at 99%
        set_status(T(L"No se pudo descargar la actualización"), T(L"Comprueba tu conexión o descárgala desde GitHub."), -2); mode = FAIL; InvalidateRect(hwnd, 0, FALSE); return 0; }
    if (pay_off && vcmp(VER, have) > 0) { dest = inst_dir; return worker((LPVOID)1); }   // this installer is newer than the installed copy
    set_status(tag.empty() ? T(L"No se pudo consultar GitHub") : T(L"Ya tienes la última versión"), tag.empty() ? T(L"Comprueba tu conexión a internet.") : L"TvC Stars " + have, -2); mode = tag.empty() ? FAIL : DONE; InvalidateRect(hwnd, 0, FALSE); return 0;
}
static DWORD WINAPI check_new(LPVOID) {
    std::string j = http_get(L"api.github.com", L"/repos/kensaiken/TvC-Stars/releases/latest"); wstring tag = u2w(json_str(j, "tag_name")); if (!tag.empty() && (tag[0] == L'v' || tag[0] == L'V')) tag = tag.substr(1);
    { std::lock_guard<std::mutex> l(nv_mu); if (!tag.empty() && vcmp(tag, inst_ver.empty() ? VER : inst_ver) > 0) new_ver = tag;
      wstring b = md_clean(u2w(json_text(j, "body"))); if (!tag.empty() && !b.empty()) { notes = b; notes_ver = tag; notes_st = 1; } else notes_st = -1; }
    InvalidateRect(hwnd, 0, FALSE); return 0;
}
static void play() {
    wstring o = inst_dir + L"\\TvC_Stars";
    ShellExecuteW(0, L"open", (o + L"\\tvc.exe").c_str(), L"\"juego\\DATA\\sys\"", o.c_str(), SW_SHOWNORMAL); PostMessageW(hwnd, WM_CLOSE, 0, 0);
}
static void update() {
    if (inst_dir.empty()) { MessageBoxW(hwnd, T(L"Primero instala el juego."), APP, MB_ICONINFORMATION); return; }
    if (auto_update && pay_off) { dest = inst_dir; start(true); return; }
    cancel = false; mode = WORK; t0 = GetTickCount(); CloseHandle(CreateThread(0, 0, updater, 0, 0, 0));
}

// ---------- pickers ----------
static bool pick(bool folder, wstring& out, bool jp = false) {
    IFileOpenDialog* d = 0; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, 0, CLSCTX_INPROC_SERVER, IID_IFileOpenDialog, (void**)&d))) return false;
    DWORD o; d->GetOptions(&o); d->SetOptions(o | FOS_FORCEFILESYSTEM | (folder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
    if (folder) d->SetTitle(T(L"Elige dónde instalar (se creará la carpeta «TvC Stars»)"));
    else if (jp) { COMDLG_FILTERSPEC f[2] = {{T(L"Disco de Wii (ISO, RVZ, WBFS o ZIP)"), L"*.iso;*.rvz;*.wbfs;*.wia;*.gcz;*.zip"}, {T(L"Todos los archivos"), L"*.*"}}; d->SetFileTypes(2, f); d->SetTitle(T(L"Elige tu disco japonés: Tatsunoko vs. Capcom - Cross Generation of Heroes")); }
    else { COMDLG_FILTERSPEC f[2] = {{T(L"Disco de Wii (ISO, RVZ, WBFS)"), L"*.iso;*.rvz;*.wbfs;*.wia;*.gcz"}, {T(L"Todos los archivos"), L"*.*"}}; d->SetFileTypes(2, f); d->SetTitle(T(L"Elige tu copia de Tatsunoko vs. Capcom")); }
    bool ok = false; if (SUCCEEDED(d->Show(hwnd))) { IShellItem* it = 0; if (SUCCEEDED(d->GetResult(&it))) { wchar_t* p = 0; if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) { out = p; CoTaskMemFree(p); ok = true; } it->Release(); } }
    d->Release(); return ok;
}

// ---------- drawing ----------
static Color C(uint32_t rgb, int a = 255) { return Color((BYTE)a, (BYTE)(rgb >> 16), (BYTE)(rgb >> 8), (BYTE)rgb); }
static void rrect(GraphicsPath& p, RectF r, float rad) { float d = rad * 2; p.AddArc(r.X, r.Y, d, d, 180, 90); p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90); p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90); p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90); p.CloseFigure(); }
static void fill_rr(Graphics& g, RectF r, float rad, const Brush& b) { GraphicsPath p; rrect(p, r, rad); g.FillPath(&b, &p); }
static void line_rr(Graphics& g, RectF r, float rad, const Pen& pn) { GraphicsPath p; rrect(p, r, rad); g.DrawPath(&pn, &p); }
static Font *fTitle, *fSub, *fLabel, *fText, *fBtn, *fBig, *fSmall, *fStatus;
// the game's own letters once it is installed (runtime/gamefont.h), Windows' before that
extern "C" const char* rt_files_dir(void) { static char d[MAX_PATH * 2]; wstring p = inst_dir + L"\\TvC_Stars\\juego\\DATA\\files"; d[0] = 0; WideCharToMultiByte(CP_ACP, 0, p.c_str(), -1, d, sizeof d, 0, 0); return d; }
static bool game_font() { static wstring tried; if (gf::state_ < 0 && tried != inst_dir) gf::state_ = 0; if (!gf::state_) tried = inst_dir; return !inst_dir.empty() && gf::load(); }
static bool game_text(Graphics& g, const wstring& s, Font* f, Color c, RectF r, StringAlignment ha, StringAlignment va) {
    if (!gf::is_sign(s.c_str(), *f) && (!game_font() || !gf::usable(s.c_str()))) return false;
    std::vector<wstring> L(1); for (wchar_t ch : s) if (ch == L'\n') L.emplace_back(); else L.back() += ch;
    FontFamily ff; f->GetFamily(&ff); float z = f->GetSize(), mw = 0; { Font q(&ff, z * S, f->GetStyle(), UnitPixel); for (auto& l : L) mw = std::max(mw, gf::text_width(g, l.c_str(), q) / S); }
    if (mw > r.Width) { z *= r.Width / mw; if (z < f->GetSize() * .8f) return false; }   // too long: Windows' narrower letters, with an ellipsis
    Font q(&ff, z * S, f->GetStyle(), UnitPixel); const float lh = z * 1.38f, hh = lh * L.size(); float y = (va == StringAlignmentCenter ? r.Y + (r.Height - hh) / 2 : r.Y) + lh / 2;
    Matrix m; g.GetTransform(&m); g.ResetTransform();
    for (auto& l : L) { gf::line(g, l.c_str(), q, c, (ha == StringAlignmentNear ? r.X : ha == StringAlignmentCenter ? r.X + r.Width / 2 : r.GetRight()) * S, y * S, ha == StringAlignmentNear ? 0 : ha == StringAlignmentCenter ? 1 : 2); y += lh; }
    g.SetTransform(&m); return true;
}
static void text(Graphics& g, const wstring& s, Font* f, Color c, RectF r, StringAlignment ha = StringAlignmentNear, StringAlignment va = StringAlignmentCenter) {
    if (game_text(g, s, f, c, r, ha, va)) return;
    StringFormat sf; sf.SetAlignment(ha); sf.SetLineAlignment(va); sf.SetTrimming(StringTrimmingEllipsisPath); sf.SetFormatFlags(StringFormatFlagsNoWrap); SolidBrush b(c); g.DrawString(s.c_str(), -1, f, r, &sf, &b); }

static void text_wrap(Graphics& g, const wstring& s, Font* f, Color c, RectF r) {   // several lines, cut only if they do not fit
    StringFormat sf; sf.SetTrimming(StringTrimmingEllipsisWord); sf.SetFormatFlags(StringFormatFlagsLineLimit); SolidBrush b(c); g.DrawString(s.c_str(), -1, f, r, &sf, &b); }

enum { B_MIN, B_CLOSE, B_ISO, B_DIR, B_INSTALL, B_UPDATE, B_UNINST, B_GH, B_TW, B_PT, B_LOG, B_FOLDER, B_BACK, B_VIDEO, B_HD, B_BSO, B_ARP, B_N };
static bool bso_job;   // the WORK/DONE/FAIL screen belongs to a launcher soundtrack install
struct Btn { RectF r; bool on; };
static Btn bt[B_N];
static void layout() {
    for (auto& b : bt) b.on = false;
    bt[B_MIN] = {RectF(W - 84, 10, 34, 28), true}; bt[B_CLOSE] = {RectF(W - 46, 10, 34, 28), true};
    bool idle = mode == IDLE;
    bt[B_ISO] = {RectF(W - 48 - 18 - 120, 268, 120, 40), idle}; bt[B_DIR] = {RectF(W - 48 - 18 - 120, 360, 120, 40), idle};   // centred in their cards
    bt[B_INSTALL] = {RectF(48, 440, 300, 58), mode != WORK}; bt[B_UPDATE] = {RectF(364, 440, 246, 58), idle}; bt[B_UNINST] = {RectF(626, 440, 246, 58), idle};
    const bool dn = mode == DONE && !inst_dir.empty(); const float cw = dn ? (508 - 32) / 3.f : 246;   // the buttons right of the main one always end at the margin
    bt[B_LOG] = {RectF(364, 440, cw, 58), mode == FAIL && !logpath.empty()}; bt[B_FOLDER] = {RectF(364, 440, cw, 58), dn};
    bt[B_BACK] = {RectF(364 + cw + 16, 440, cw, 58), mode == DONE || mode == FAIL}; bt[B_VIDEO] = {RectF(872 - cw, 440, cw, 58), dn}; bt[B_HD] = {RectF(48, 508, 400, 26), idle && pay_off}; bt[B_BSO] = {RectF(464, 508, 408, 26), idle && pay_off}; bt[B_ARP] = {RectF(48, 536, 824, 26), idle && pay_off};
    if (launcher() && idle) {
        bt[B_INSTALL] = {RectF(48, 342, 264, 78), true}; bt[B_UPDATE] = {RectF(328, 342, 264, 78), true}; bt[B_UNINST] = {RectF(608, 342, 264, 78), true};   // 3 equal columns
        bt[B_FOLDER] = {RectF(48, 436, 264, 42), true}; bt[B_VIDEO] = {RectF(328, 436, 264, 42), true}; bt[B_BSO] = {RectF(608, 436, 264, 42), true};
    }
    bt[B_GH] = {RectF(W - 48 - 3 * 118 - 2 * 10, H - 52, 118, 34), true}; bt[B_TW] = {RectF(W - 48 - 2 * 118 - 10, H - 52, 118, 34), true}; bt[B_PT] = {RectF(W - 48 - 118, H - 52, 118, 34), true};
}
static bool can_install() { return pay_off && official != 0 && iso_ok == 1 && !dest.empty(); }
static void draw_btn(Graphics& g, int id, const wstring& label, int kind, bool enabled = true) {   // kind 0 primary, 1 secondary, 2 ghost
    RectF r = bt[id].r; bool h = hot == id && enabled, d = down == id && enabled; if (d) r.Offset(0, 1);
    const float k = kind == 2 ? 7.f : 12.f; const PointF q[4] = {{r.X + k, r.Y}, {r.GetRight(), r.Y}, {r.GetRight() - k, r.GetBottom()}, {r.X, r.GetBottom()}};
    LinearGradientBrush lb(PointF(0, r.Y - 1), PointF(0, r.GetBottom() + 1), !enabled ? C(0x2A3340) : kind == 0 ? C(h ? 0xFF8A2C : 0xEC5C10) : C(h ? 0x2C6A1C : 0x16283C), !enabled ? C(0x1C2430) : kind == 0 ? C(h ? 0xD04808 : 0xA83404) : C(h ? 0x0E3008 : 0x0A1524));
    g.FillPolygon(&lb, q, 4); Pen pn(!enabled ? C(0x48525F) : h ? C(0xB2FF60) : kind == 0 ? C(0xFFB45A) : C(0xAAB0BA, kind == 1 ? 210 : 120), kind == 2 ? 1.f : 1.6f); g.DrawPolygon(&pn, q, 4);
    text(g, label, kind == 0 ? fBig : fBtn, enabled ? C(0xFFFFFF) : C(0x8288A8), r, StringAlignmentCenter);
}
static void draw_link(Graphics& g, int id, const wchar_t* label, uint32_t col) {
    RectF r = bt[id].r; bool h = hot == id; SolidBrush sb(h ? C(col) : C(col, 40)); fill_rr(g, r, 17, sb); Pen pn(C(col, h ? 255 : 140), 1.2f); line_rr(g, r, 17, pn);
    SolidBrush dot(C(h ? 0xFFFFFF : col)); g.FillEllipse(&dot, r.X + 14, r.Y + r.Height / 2 - 4, 8.f, 8.f); text(g, label, fBtn, C(0xFFFFFF), RectF(r.X + 26, r.Y, r.Width - 32, r.Height), StringAlignmentCenter);
}
static void card(Graphics& g, float y, const wchar_t* label, const wstring& value, const wstring& sub, uint32_t subcol) {
    RectF r(48, y, W - 96, 76); SolidBrush sb(C(0x030A16, 190)); fill_rr(g, r, 5, sb); Pen pn(C(0x9AA2AE, 150), 1.4f); line_rr(g, r, 5, pn);
    text(g, label, fLabel, C(0x9FB0C6), RectF(68, y + 10, 600, 18), StringAlignmentNear, StringAlignmentNear);
    text(g, value, fText, C(0xF2F3FA), RectF(68, y + 28, W - 96 - 190, 24), StringAlignmentNear, StringAlignmentNear);
    text(g, sub, fSmall, C(subcol), RectF(68, y + 52, W - 96 - 190, 18), StringAlignmentNear, StringAlignmentNear);
}
static void paint(HDC dc) {
    RECT cr; GetClientRect(hwnd, &cr); Bitmap bmp(cr.right, cr.bottom, PixelFormat32bppPARGB); Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit); g.SetPixelOffsetMode(PixelOffsetModeHalf); g.ScaleTransform(S, S);
    layout(); float t = (GetTickCount() - t0) / 1000.f;
    // background and heading of the game's gallery screen
    { LinearGradientBrush bg(PointF(0, 0), PointF(0, H), C(0x061A32), C(0x020812)); g.FillRectangle(&bg, 0.f, 0.f, W, H);
      GraphicsPath e; e.AddEllipse(W * .35f, -60.f, W * .95f, H * .95f); PathGradientBrush pb(&e); pb.SetCenterColor(C(0x00808E, 120)); Color z = C(0x005A6E, 0); int n = 1; pb.SetSurroundColors(&z, &n); g.FillPath(&pb, &e);
      for (int i = 1; i < 6; i++) { float q = i * 150 + fmodf(t * (mode == WORK ? 40 : 10), 150); Pen rp(C(0x78DCEB, std::max(0, 26 - (int)(q / 40))), 3); g.DrawEllipse(&rp, W * .78f - q * .7f, 210 - q * .5f, q * 1.4f, q); } }
    { LinearGradientBrush sv(PointF(0, -1), PointF(0, 47), C(0xFFFFFF), C(0x808690)); const Color cs[4] = {C(0xFAFAFC), C(0xB0B4BA), C(0xDEE1E5), C(0x787D84)}; const REAL ps[4] = {0, .45f, .6f, 1}; sv.SetInterpolationColors(cs, ps, 4); g.FillRectangle(&sv, 0.f, 0.f, W, 46.f); }
    { SolidBrush k(C(0x040508)); const PointF q[4] = {{0, 46}, {640, 46}, {560, 172}, {0, 172}}; g.FillPolygon(&k, q, 4); Pen e(C(0xD6DAE0), 5); const PointF l[4] = {{0, 172}, {560, 172}, {640, 46}, {W, 46}}; g.DrawLines(&e, l, 4);
      Pen gr(C(0x84E828), 5); g.DrawLine(&gr, 604.f, 170.f, 678.f, 54.f); g.DrawLine(&gr, 634.f, 170.f, 708.f, 54.f); }
    text(g, L"TATSUNOKO VS. CAPCOM · ULTIMATE ALL-STARS", fLabel, C(0x202630), RectF(48, 0, 600, 46));
    { game_font(); g.SetTextRenderingHint(TextRenderingHintAntiAlias); gf::title(g, L"TvC STARS", *fTitle, 48, 109); g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit); }
    text(g, launcher() ? T(L"Port nativo para PC  ·  por ilesraider  ·  launcher") : T(L"Port nativo para PC  ·  por ilesraider  ·  instalador"), fSub, C(0xFFFFFF, 230), RectF(48, 182, W - 96, 26));
    { int o = official; if (o == 0) { StringFormat sf; sf.SetFormatFlags(StringFormatFlagsNoWrap); RectF u; g.MeasureString(T(L"⚠  Esta copia no coincide con la oficial. Descárgala solo de github.com/kensaiken/TvC-Stars"), -1, fSmall, RectF(0, 0, 2000, 40), &sf, &u); SolidBrush pb(C(0x10121F, 215)); fill_rr(g, RectF(40, 211, std::min(u.Width + 16, W - 92), 26), 13, pb); }
      if (o >= 0) text(g, o ? T(L"✓  Copia oficial verificada (SHA-256)") : T(L"⚠  Esta copia no coincide con la oficial. Descárgala solo de github.com/kensaiken/TvC-Stars"), fSmall, C(o ? 0x6EE7A0 : 0xFFC14D), RectF(48, 214, W - 96, 20)); }
    { RectF v(W - 160, 78, 112, 28); SolidBrush vb(C(0x000000, 90)); fill_rr(g, v, 13, vb); text(g, wstring(T(L"versión ")) + (launcher() && !inst_ver.empty() ? inst_ver : wstring(VER)), fSmall, C(0xFFFFFF), v, StringAlignmentCenter); }
    for (int id : {B_MIN, B_CLOSE}) { RectF r = bt[id].r; if (hot == id) { SolidBrush hb(id == B_CLOSE ? C(0xE81123) : C(0x000000, 40)); fill_rr(g, r, 6, hb); }
        Pen pn(id == B_CLOSE && hot == id ? C(0xFFFFFF) : C(0x202630), 1.8f); float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2; if (id == B_MIN) g.DrawLine(&pn, cx - 6, cy, cx + 6, cy); else { g.DrawLine(&pn, cx - 5, cy - 5, cx + 5, cy + 5); g.DrawLine(&pn, cx - 5, cy + 5, cx + 5, cy - 5); } }
    if (mode == IDLE && launcher()) {
        wstring nv; { std::lock_guard<std::mutex> l(nv_mu); nv = new_ver; }
        card(g, 250, T(L"INSTALADO"), L"TvC Stars " + (inst_ver.empty() ? wstring(VER) : inst_ver) + L"   ·   " + inst_dir,
             nv.empty() ? T(L"Jugar online: en el menú del juego, ONLINE ROLLBACK.") : F(L"¡Hay una versión nueva (%ls)! Pulsa Actualizar para instalarla.", nv.c_str()), nv.empty() ? 0x9FB0C6 : 0x4ADE80);
        draw_btn(g, B_INSTALL, T(L"JUGAR"), 0);
        draw_btn(g, B_UPDATE, nv.empty() ? T(L"Actualizar") : F(L"Actualizar a %ls", nv.c_str()), nv.empty() ? 1 : 0); draw_btn(g, B_UNINST, T(L"Desinstalar"), 1);
        draw_btn(g, B_FOLDER, T(L"Abrir carpeta"), 2); draw_btn(g, B_VIDEO, T(L"Vídeos HD (IA)"), 2); draw_btn(g, B_BSO, hak_old ? T(L"Actualizar contenido japonés") : bso_installed() && hak_installed() ? T(L"Contenido japonés ✓") : T(L"Añadir contenido japonés"), 2);
    } else if (mode == IDLE) {
        card(g, 250, T(L"TU JUEGO"), iso.empty() ? T(L"Elige tu copia o arrástrala a esta ventana") : iso, iso.empty() ? T(L"ISO, RVZ o WBFS de la versión europea (STKP08). No se incluye el juego.") : (iso_ok == 1 ? L"✓  " : L"✕  ") + iso_info,
             iso.empty() ? 0x9FB0C6 : iso_ok == 1 ? 0x4ADE80 : 0xFF6B6B);
        wstring dsub = inst_dir.empty() ? T(L"Hacen falta unos 4 GB libres.") : F(L"Instalado: versión %ls en %ls", inst_ver.c_str(), inst_dir.c_str());
        card(g, 342, T(L"CARPETA DE INSTALACIÓN"), dest, dsub, 0x9FB0C6);
        draw_btn(g, B_ISO, T(L"Elegir…"), 1); draw_btn(g, B_DIR, T(L"Cambiar…"), 1);
        draw_btn(g, B_INSTALL, !pay_off ? T(L"INSTALAR") : (!inst_dir.empty() && !_wcsicmp(inst_dir.c_str(), dest.c_str())) ? T(L"REINSTALAR") : T(L"INSTALAR"), 0, can_install());
        draw_btn(g, B_UPDATE, T(L"Actualizar"), 1, !inst_dir.empty()); draw_btn(g, B_UNINST, T(L"Desinstalar"), 1, !inst_dir.empty());
        if (pay_off) {
            auto check = [&](int id, bool on, const wstring& label) { float x = bt[id].r.X + 2, y = bt[id].r.Y + 4; RectF b(x, y, 18, 18); SolidBrush bb(C(on ? 0xF2542D : 0x1A1D30)); fill_rr(g, b, 4, bb); Pen bp(C(hot == id ? 0xFFFFFF : 0x6B7199), 1.2f); line_rr(g, b, 4, bp);
                if (on) { Pen ck(C(0xFFFFFF), 2.2f); g.DrawLine(&ck, x + 4, y + 9, x + 8, y + 13); g.DrawLine(&ck, x + 8, y + 13, x + 14, y + 4); }
                text(g, label, fSmall, C(0xC9CDE6), RectF(x + 28, y - 2, bt[id].r.Width - 30, 22), StringAlignmentNear); };
            check(B_HD, want_hd, T(L"Vídeos HD con IA al terminar (30-90 min, puedes jugar)"));
            check(B_BSO, want_bso, want_bso ? F(L"Hakushon y BSO japonesa: %ls", jp_iso.substr(jp_iso.find_last_of(L'\\') + 1).c_str()) : T(L"Hakushon y BSO japonesa (opcional, tu disco japonés)"));
            check(B_ARP, want_arp, T(L"Mostrar en «Agregar o quitar programas» de Windows")); }
        if (!pay_off) text(g, T(L"Para instalar, descarga el instalador completo desde GitHub."), fSmall, C(0x9FB0C6), RectF(48, 522, W - 96, 22), StringAlignmentNear);
    } else {
        wstring ti, de; float p; { std::lock_guard<std::mutex> l(mu); ti = st_title; de = st_detail; p = prog; }
        RectF r(48, 250, W - 96, 168); SolidBrush sb(C(0x030A16, 190)); fill_rr(g, r, 5, sb); Pen pn(C(0x9AA2AE, 150), 1.4f); line_rr(g, r, 5, pn);
        text(g, ti, fStatus, C(mode == FAIL ? 0xFF8A8A : mode == DONE ? 0x6EE7A0 : 0xF2F3FA), RectF(72, 270, W - 300, 34), StringAlignmentNear);
        if (p > -2) { RectF tr(72, 322, W - 144, 12); SolidBrush tb(C(0x2A2E48)); fill_rr(g, tr, 6, tb);
            if (p >= 0) { RectF fr(72, 322, std::max(12.f, (W - 144) * std::min(1.f, p)), 12); LinearGradientBrush lb(PointF(72, 0), PointF(W - 72, 0), C(0xD84608), C(0xFFAA3C)); fill_rr(g, fr, 6, lb);
                wchar_t pc[16]; swprintf(pc, 16, L"%d %%", (int)(std::min(1.f, p) * 100 + .5f)); text(g, pc, fStatus, C(0xF2F3FA), RectF(W - 220, 270, 148, 34), StringAlignmentFar); }
            else { float x = fmodf(t * 260, W - 144 + 180) - 180, a = std::max(0.f, x), b = std::min(W - 144, x + 180); if (b > a) { RectF fr(72 + a, 322, b - a, 12); LinearGradientBrush lb(PointF(72 + x, 0), PointF(72 + x + 180, 0), C(0xD84608), C(0xFFAA3C)); fill_rr(g, fr, 6, lb); } } }
        text_wrap(g, de, fSmall, C(0xB4C0D0), p > -2 ? RectF(72, 348, W - 144, mode == WORK ? 38.f : 62.f) : RectF(72, 316, W - 144, 92));
        if (mode == WORK) text(g, T(L"Puedes seguir usando el PC. No cierres esta ventana."), fSmall, C(0x8C9BB0), RectF(72, 386, W - 144, 20), StringAlignmentNear);
        if (mode == DONE) draw_btn(g, B_INSTALL, T(L"¡JUGAR!"), 0); if (mode == FAIL) draw_btn(g, B_INSTALL, T(L"Reintentar"), 0, can_install() || !inst_dir.empty());
        if (bt[B_LOG].on) draw_btn(g, B_LOG, T(L"Ver registro"), 1); if (bt[B_FOLDER].on) draw_btn(g, B_FOLDER, T(L"Abrir carpeta"), 1); if (bt[B_BACK].on) draw_btn(g, B_BACK, T(L"Volver"), 1); if (bt[B_VIDEO].on) draw_btn(g, B_VIDEO, T(L"Vídeos HD"), 1);
    }
    if (launcher()) {   // release notes of the latest version on GitHub
            wstring nv; { std::lock_guard<std::mutex> l(nv_mu); nv = new_ver; }
            wstring nt, nver; int st; { std::lock_guard<std::mutex> l(nv_mu); nt = notes; nver = notes_ver; st = notes_st; }
            const float ny = mode == IDLE ? 494 : 514; RectF r(48, ny, W - 96, H - 70 - ny - 16); SolidBrush sb(C(0x030A16, 190)); fill_rr(g, r, 5, sb); Pen pn(C(0x9AA2AE, 150), 1.4f); line_rr(g, r, 5, pn);
            bool newer = !nv.empty() && nv == nver;
            text(g, st == 1 ? (newer ? F(L"NOVEDADES DE LA VERSIÓN %ls (DISPONIBLE: pulsa Actualizar)", nver.c_str()) : F(L"NOVEDADES DE LA VERSIÓN %ls", nver.c_str())) : T(L"NOVEDADES"),
                 fLabel, C(newer ? 0x4ADE80 : 0x9FB0C6), RectF(68, r.Y + 10, W - 136, 18), StringAlignmentNear, StringAlignmentNear);
            RectF body(68, r.Y + 34, W - 136 - 14, r.Height - 44);
            if (st != 1) text(g, st == 0 ? T(L"Cargando la lista de cambios…") : T(L"No se pudo cargar la lista de cambios (sin conexión)."), fSmall, C(0x9FB0C6), body, StringAlignmentNear, StringAlignmentNear);
            else { StringFormat sf; sf.SetAlignment(StringAlignmentNear); SolidBrush tb(C(0xD9DCF0));
                RectF big(0, 0, body.Width, 100000), used; g.MeasureString(nt.c_str(), -1, fSmall, big, &sf, &used); notes_max = std::max(0.f, used.Height - body.Height);
                notes_scroll = std::min(std::max(notes_scroll, 0.f), notes_max);
                g.SetClip(body); g.DrawString(nt.c_str(), -1, fSmall, RectF(body.X, body.Y - notes_scroll, body.Width, used.Height + 4), &sf, &tb); g.ResetClip();
                if (notes_max > 0) { float th = body.Height * body.Height / (body.Height + notes_max), ty = body.Y + (body.Height - th) * (notes_scroll / notes_max);
                    SolidBrush trk(C(0x2A2E48)); fill_rr(g, RectF(body.GetRight() + 6, body.Y, 5, body.Height), 2.5f, trk); SolidBrush th_(C(0xD21414)); fill_rr(g, RectF(body.GetRight() + 6, ty, 5, th), 2.5f, th_); } }
        }
    { Pen sep(C(0x9AA2AE, 150), 1.4f); g.DrawLine(&sep, 48.f, H - 70, W - 48, H - 70); }
    text(g, (wstring(T(TVC_CREDIT)) + T(L"  ·  descarga oficial solo en GitHub\nProyecto de fans sin ánimo de lucro. No incluye archivos del juego.")).c_str(), fSmall, C(0x8C9BB0), RectF(48, H - 58, 440, 44), StringAlignmentNear);
    draw_link(g, B_GH, L"GitHub", 0x8B949E); draw_link(g, B_TW, L"Twitch", 0x9146FF); draw_link(g, B_PT, L"Patreon", 0xFF424D);
    Graphics out(dc); out.DrawImage(&bmp, 0, 0);
}

// ---------- input ----------
static int hit(float x, float y) { layout(); for (int i = B_N - 1; i >= 0; i--) if (bt[i].on && bt[i].r.Contains(x, y)) {
    if (i == B_INSTALL && mode == IDLE && !can_install() && !launcher()) return -1; if (i == B_INSTALL && mode == FAIL && !(can_install() || !inst_dir.empty())) return -1;
    if ((i == B_UPDATE || i == B_UNINST) && inst_dir.empty()) return -1; return i; } return -1; }
static void set_iso(const wstring& p) { iso = p; probe_iso(); InvalidateRect(hwnd, 0, FALSE); }
static void click(int id) {
    switch (id) {
    case B_MIN: ShowWindow(hwnd, SW_MINIMIZE); break;
    case B_CLOSE: PostMessageW(hwnd, WM_CLOSE, 0, 0); break;
    case B_ISO: { wstring p; if (pick(false, p)) set_iso(p); break; }
    case B_DIR: { wstring p; if (pick(true, p)) { dest = p; size_t n = dest.size(); if (n < 10 || _wcsicmp(dest.c_str() + n - 9, L"TvC Stars")) dest += (dest.back() == L'\\' ? L"" : L"\\") + wstring(L"TvC Stars"); } break; }
    case B_INSTALL:
        if (mode == DONE || (mode == IDLE && launcher())) play();
        else if (mode == FAIL && bso_job) { mode = IDLE; bso_job = false; }
        else if (mode == FAIL && !can_install()) update(); else start(false); break;
    case B_BSO:
        if (mode == IDLE && launcher()) {   // add the Japanese soundtrack to the installed game
            if (!hak_old && bso_installed() && hak_installed() && MessageBoxW(hwnd, T(L"Hakushon y la BSO japonesa ya están instalados.\n\n¿Volver a instalarlos desde otro disco?"), APP, MB_YESNO | MB_ICONINFORMATION) != IDYES) break;
            wstring p; if (!pick(false, p, true)) break; jp_iso = p; bso_job = true; cancel = false; mode = WORK; t0 = GetTickCount(); set_status(T(L"Contenido japonés…"), L"", -1); CloseHandle(CreateThread(0, 0, bso_worker, 0, 0, 0));
        } else if (mode == IDLE) {          // installer: optional, chosen before INSTALAR
            if (want_bso) { want_bso = false; jp_iso.clear(); break; }
            wstring p; if (!pick(false, p, true)) break; size_t n = p.size(); std::string id = n > 4 && !_wcsicmp(p.c_str() + n - 4, L".zip") ? "RF7J08" : disc_id(p);
            if (id.compare(0, 4, "RF7J")) { MessageBoxW(hwnd, (T(L"Ese archivo no es Tatsunoko vs. Capcom: Cross Generation of Heroes (Japón, RF7J08).") + (id.empty() ? wstring() : T(L"\nDisco: ") + u2w(id))).c_str(), APP, MB_ICONWARNING); break; }
            jp_iso = p; want_bso = true; }
        break;
    case B_UPDATE: update(); break;
    case B_UNINST: uninstall(); break;
    case B_LOG: ShellExecuteW(0, L"open", logpath.c_str(), 0, 0, SW_SHOWNORMAL); break;
    case B_FOLDER: ShellExecuteW(0, L"open", inst_dir.c_str(), 0, 0, SW_SHOWNORMAL); break;
    case B_BACK: mode = IDLE; bso_job = false; break;
    case B_HD: want_hd = !want_hd; break;
    case B_ARP: want_arp = !want_arp; break;
    case B_VIDEO: ShellExecuteW(0, L"open", (inst_dir + L"\\Mejorar_videos.bat").c_str(), 0, inst_dir.c_str(), SW_SHOWNORMAL); break;
    case B_GH: ShellExecuteW(0, L"open", URL_GH, 0, 0, SW_SHOWNORMAL); break;
    case B_TW: ShellExecuteW(0, L"open", URL_TW, 0, 0, SW_SHOWNORMAL); break;
    case B_PT: ShellExecuteW(0, L"open", URL_PT, 0, 0, SW_SHOWNORMAL); break;
    }
    InvalidateRect(hwnd, 0, FALSE);
}
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_NCHITTEST: { POINT p = {GET_X_LPARAM(l), GET_Y_LPARAM(l)}; ScreenToClient(h, &p); float x = p.x / S, y = p.y / S; if (y < 230 && hit(x, y) < 0) return HTCAPTION; return HTCLIENT; }
    case WM_MOUSEMOVE: { mx = GET_X_LPARAM(l) / S; my = GET_Y_LPARAM(l) / S; int n = hit(mx, my); if (n != hot) { hot = n; InvalidateRect(h, 0, FALSE); } TRACKMOUSEEVENT te = {sizeof te, TME_LEAVE, h, 0}; TrackMouseEvent(&te); return 0; }
    case WM_MOUSEWHEEL: if (launcher()) { notes_scroll -= GET_WHEEL_DELTA_WPARAM(w) / 120.f * 40.f; notes_scroll = std::min(std::max(notes_scroll, 0.f), notes_max); InvalidateRect(h, 0, FALSE); } return 0;
    case WM_MOUSELEAVE: hot = -1; InvalidateRect(h, 0, FALSE); return 0;
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { SetCursor(LoadCursor(0, hot >= 0 ? IDC_HAND : IDC_ARROW)); return TRUE; } break;
    case WM_LBUTTONDOWN: down = hit(GET_X_LPARAM(l) / S, GET_Y_LPARAM(l) / S); SetCapture(h); InvalidateRect(h, 0, FALSE); return 0;
    case WM_LBUTTONUP: { ReleaseCapture(); int u = hit(GET_X_LPARAM(l) / S, GET_Y_LPARAM(l) / S), d = down; down = -1; if (u >= 0 && u == d) click(u); InvalidateRect(h, 0, FALSE); return 0; }
    case WM_DROPFILES: { wchar_t p[MAX_PATH * 2]; if (mode == IDLE && DragQueryFileW((HDROP)w, 0, p, MAX_PATH * 2)) set_iso(p); DragFinish((HDROP)w); return 0; }
    case WM_TIMER: if (mode == WORK || mode == IDLE) InvalidateRect(h, 0, FALSE); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); paint(dc); EndPaint(h, &ps); return 0; }
    case WM_CLOSE:
        if (mode == WORK) { if (MessageBoxW(h, T(L"La instalación está en marcha. ¿Cancelarla y salir?"), APP, MB_YESNO | MB_ICONWARNING) != IDYES) return 0; cancel = true; HANDLE c = child; if (c) TerminateProcess(c, 1); }
        DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); CoInitializeEx(0, COINIT_APARTMENTTHREADED);
    wchar_t mp[MAX_PATH * 2]; GetModuleFileNameW(0, mp, MAX_PATH * 2); me = mp;
    { FILE* f = _wfopen(me.c_str(), L"rb"); if (f) { struct { uint64_t off; uint32_t n, magic; } tr = {}; _fseeki64(f, -16, SEEK_END); if (fread(&tr, 16, 1, f) == 1 && tr.magic == 0x53435654u) { pay_off = tr.off; pay_files = tr.n; } fclose(f); } }
    load_install(); dest = !inst_dir.empty() ? inst_dir : known(FOLDERID_Profile) + L"\\Juegos\\TvC Stars";
    int argc; wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc); bool want_un = false;
    bool want_rep = false, want_bso_now = false; for (int i = 1; i < argc; i++) { if (!_wcsicmp(argv[i], L"/uninstall")) want_un = true; else if (!_wcsicmp(argv[i], L"/bso") && i + 1 < argc) { jp_iso = argv[++i]; want_bso_now = want_bso = true; } else if (!_wcsicmp(argv[i], L"/install") && i + 2 < argc) { iso = argv[++i]; dest = argv[++i]; probe_iso(); auto_install = true; } else if (!_wcsicmp(argv[i], L"/repair") && i + 1 < argc) { dest = inst_dir = argv[++i]; want_rep = true; } else if (!_wcsicmp(argv[i], L"/update") && i + 1 < argc) { dest = inst_dir = argv[++i]; auto_update = true; } }
    if (_wgetenv(L"TVC_SETUP_TEST")) want_hd = false;
    { DWORD na = 0, sz = 4; if (RegGetValueW(HKEY_CURRENT_USER, REG, L"NoArp", RRF_RT_REG_DWORD, 0, &na, &sz) == ERROR_SUCCESS) want_arp = !na; }   // keep the choice on update / reinstall
    GdiplusStartupInput gi; ULONG_PTR tok; GdiplusStartup(&tok, &gi, 0);
    { FontFamily ff(L"Bahnschrift"); bool bahn = ff.IsAvailable(); fTitle = new Font(bahn ? L"Bahnschrift" : L"Segoe UI", 84, FontStyleBoldItalic, UnitPixel); }
    fSub = new Font(ui_font(L"Segoe UI", UL()), 18, FontStyleRegular, UnitPixel); fLabel = new Font(ui_font(L"Segoe UI Semibold", UL()), 13, FontStyleBoldItalic, UnitPixel); fText = new Font(ui_font(L"Segoe UI", UL()), 16, FontStyleRegular, UnitPixel);
    fBtn = new Font(ui_font(L"Segoe UI Semibold", UL()), 15, FontStyleBoldItalic, UnitPixel); fBig = new Font(ui_font(L"Segoe UI Semibold", UL()), 25, FontStyleBoldItalic, UnitPixel); fSmall = new Font(ui_font(L"Segoe UI", UL()), 13, FontStyleRegular, UnitPixel);
    fStatus = new Font(ui_font(L"Segoe UI Semibold", UL()), 23, FontStyleBoldItalic, UnitPixel);
    WNDCLASSW wc = {CS_DROPSHADOW, wp, 0, 0, hi, LoadIconW(hi, MAKEINTRESOURCEW(1)), LoadCursor(0, IDC_ARROW), 0, 0, L"TvCSetup"}; RegisterClassW(&wc);
    POINT pt = {GetSystemMetrics(SM_CXSCREEN) / 2, GetSystemMetrics(SM_CYSCREEN) / 2}; HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY); UINT dx = 96, dy = 96;
    { typedef HRESULT(WINAPI * GDFM)(HMONITOR, int, UINT*, UINT*); HMODULE sh = LoadLibraryW(L"shcore.dll"); GDFM g = sh ? (GDFM)(void*)GetProcAddress(sh, "GetDpiForMonitor") : 0; if (g) g(mon, 0, &dx, &dy); } S = dx / 96.f;
    if (launcher()) H = 760; MONITORINFO mi = {sizeof mi}; GetMonitorInfoW(mon, &mi); S = std::min(S, std::min((mi.rcWork.right - mi.rcWork.left) / W, (mi.rcWork.bottom - mi.rcWork.top) / H));   /* 640x480 screens */ int ww = (int)(W * S), hh = (int)(H * S);
    hwnd = CreateWindowExW(WS_EX_APPWINDOW | WS_EX_ACCEPTFILES, L"TvCSetup", launcher() ? L"TvC Stars" : T(L"TvC Stars - Instalador"), WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU, (mi.rcWork.left + mi.rcWork.right - ww) / 2, (mi.rcWork.top + mi.rcWork.bottom - hh) / 2, ww, hh, 0, 0, hi, 0);
    DWORD corner = 2; DwmSetWindowAttribute(hwnd, 33, &corner, sizeof corner); BOOL dark = TRUE; DwmSetWindowAttribute(hwnd, 20, &dark, sizeof dark);
    ShowWindow(hwnd, SW_SHOW); SetTimer(hwnd, 1, 33, 0); t0 = GetTickCount();
    if (launcher() && !want_un && !auto_update) CloseHandle(CreateThread(0, 0, check_new, 0, 0, 0));
    if (!want_un && !auto_update) CloseHandle(CreateThread(0, 0, verify_self, 0, 0, 0));
    if (want_un) uninstall(); else if (want_rep) { mode = WORK; t0 = GetTickCount(); set_status(T(L"Comprobando los archivos…"), L"", -1); CloseHandle(CreateThread(0, 0, repair_worker, 0, 0, 0)); } else if (want_bso_now && launcher()) { bso_job = true; mode = WORK; t0 = GetTickCount(); set_status(T(L"Contenido japonés…"), L"", -1); CloseHandle(CreateThread(0, 0, bso_worker, 0, 0, 0)); } else if (auto_update) update(); else if (auto_install && can_install()) start(false);
    MSG msg; while (GetMessageW(&msg, 0, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    GdiplusShutdown(tok); return 0;
}
