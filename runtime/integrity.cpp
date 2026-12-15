// Start-up check of the installed files (see integrity.h): on a mismatch, say so and offer the launcher's repair; never alter the game.
#include "integrity.h"
#include "i18n.h"
extern "C" int cfg_ui_lang;
// no main.dol: say so instead of closing without a word
extern "C" void rt_no_data(const char* dol) {
    const int ul = ui_lang_resolve(cfg_ui_lang); fprintf(stderr, "FATAL: cannot open %s\n", dol);
    std::wstring p; wchar_t full[1024]; p.resize(1024); p.resize(MultiByteToWideChar(CP_ACP, 0, dol, -1, &p[0], 1024) ? wcslen(p.c_str()) : 0); DWORD n = GetFullPathNameW(p.c_str(), 1024, full, 0);
    std::wstring m = std::wstring(i18n_tr(L"No se encuentran los datos del juego:", ul)) + L"\n\n  " + (n && n < 1024 ? full : p.c_str()) + L"\n\n" + i18n_tr(L"Vuelve a instalar TvC Stars para repararlos.", ul);
    MessageBoxW(0, m.c_str(), L"TvC Stars", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND); ExitProcess(4);
}
extern "C" void rt_integrity(void) {
    wchar_t e[MAX_PATH]; DWORD n = GetModuleFileNameW(0, e, MAX_PATH); if (!n || n >= MAX_PATH) return; std::wstring go = e; go.resize(go.find_last_of(L'\\'));
    std::vector<integ::Item> bad; DWORD t = GetTickCount(); integ::State st = integ::check(go, bad);
    fprintf(stderr, "[integridad] %s, %lu ms\n", st == integ::NoList ? "sin lista" : st == integ::Ok ? "ok" : "archivos modificados o incompletos", GetTickCount() - t);
    if (st != integ::Damaged) return;
    const int ul = ui_lang_resolve(cfg_ui_lang); std::wstring names; for (size_t i = 0; i < bad.size() && i < 6; i++) { names += L"\n  " + bad[i].rel; fprintf(stderr, "[integridad] %s\n", integ::u8(bad[i].rel).c_str()); }
    if (bad.empty()) names = L"\n  integridad.txt"; else if (bad.size() > 6) names += L"\n  …";
    std::wstring setup = go + L"\\..\\TvC Stars Setup.exe"; bool can = GetFileAttributesW(setup.c_str()) != INVALID_FILE_ATTRIBUTES;
    std::wstring m = std::wstring(i18n_tr(L"Hay archivos del juego modificados o dañados:", ul)) + L"\n" + names + L"\n\n" +
        i18n_tr(can ? L"¿Repararlos ahora? Tus partidas guardadas no se tocan." : L"Vuelve a instalar TvC Stars para repararlos.", ul);
    if (MessageBoxW(0, m.c_str(), L"TvC Stars", (can ? MB_YESNO : MB_OK) | MB_ICONWARNING | MB_SETFOREGROUND) == IDYES) {
        wchar_t full[MAX_PATH]; GetFullPathNameW((go + L"\\..").c_str(), MAX_PATH, full, 0);
        std::wstring c = L"\"" + setup + L"\" /repair \"" + full + L"\""; STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi;
        if (CreateProcessW(setup.c_str(), &c[0], 0, 0, FALSE, 0, 0, full, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); } }
    ExitProcess(4);
}
