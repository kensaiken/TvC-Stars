// Installed-files check, shared by the launcher (writes the list, repairs) and the game (checks at start).
// tvc.exe is compiled on each player's PC, so there is no single official hash: the launcher records the files it
// has just installed in TvC_Stars\integridad.txt and keeps a copy of the small ones in ..\respaldo.
// It finds damaged or replaced files; it is not a lock (the list itself can be rewritten, and the source is public).
// Lines: "<sha256 or -> <size> <path>"; "-" = size only (disc files, ~2 GB). Last line: "fin <sha256 of the lines above>".
// No list and no ..\respaldo\tvc.exe (built from source, older installs) = no check; a list that was deleted counts as damaged. Never listed: tvc.ini, saves, textures, caches, mods, videos.
#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace integ {
using std::wstring; using std::string;
struct Item { string sha; uint64_t size; wstring rel; };
enum State { NoList, Ok, Damaged };

struct Sha {
    BCRYPT_ALG_HANDLE a = 0; BCRYPT_HASH_HANDLE h = 0;
    Sha() { if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, 0, 0) == 0) BCryptCreateHash(a, &h, 0, 0, 0, 0, 0); }
    ~Sha() { if (h) BCryptDestroyHash(h); if (a) BCryptCloseAlgorithmProvider(a, 0); }
    void add(const void* p, size_t n) { if (h) BCryptHashData(h, (PUCHAR)p, (ULONG)n, 0); }
    string hex() { unsigned char d[32]; char x[65]; if (!h || BCryptFinishHash(h, d, 32, 0)) return ""; for (int i = 0; i < 32; i++) snprintf(x + 2 * i, 3, "%02x", d[i]); return x; }
};
inline string sha_file(const wstring& p) {
    FILE* f = _wfopen(p.c_str(), L"rb"); if (!f) return ""; Sha s; std::vector<unsigned char> b(1 << 20); size_t n;
    while ((n = fread(b.data(), 1, b.size(), f)) > 0) s.add(b.data(), n); bool bad = ferror(f); fclose(f); return bad ? "" : s.hex();
}
inline bool fsize(const wstring& p, uint64_t* o) { WIN32_FILE_ATTRIBUTE_DATA d; if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d) || (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return false; *o = (uint64_t)d.nFileSizeHigh << 32 | d.nFileSizeLow; return true; }
inline string u8(const wstring& s) { int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, 0, 0, 0, 0); string o(n ? n - 1 : 0, 0); if (n > 1) WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, &o[0], n, 0, 0); return o; }
inline wstring u16(const string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, 0, 0); wstring o(n ? n - 1 : 0, 0); if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &o[0], n); return o; }
inline wstring list_path(const wstring& go) { return go + L"\\integridad.txt"; }
inline wstring backup_dir(const wstring& go) { return go + L"\\..\\respaldo"; }
inline void walk(const wstring& go, const wstring& rel, std::vector<wstring>& out) {
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((go + L"\\" + rel + L"\\*").c_str(), &fd); if (h == INVALID_HANDLE_VALUE) return;
    do { wstring n = fd.cFileName; if (n == L"." || n == L"..") continue; if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) walk(go, rel + L"\\" + n, out); else out.push_back(rel + L"\\" + n); } while (FindNextFileW(h, &fd));
    FindClose(h);
}
inline wstring mark_path(const wstring& go) { return backup_dir(go) + L"\\tvc.exe"; }   // present = this install had a list
inline bool write_list_(const wstring& go) {
    DeleteFileW(list_path(go).c_str()); CreateDirectoryW(backup_dir(go).c_str(), 0);
    std::vector<wstring> full = {L"tvc.exe"}, big; walk(go, L"juego\\DATA\\sys", full); walk(go, L"juego\\DATA\\files", big);
    if (full.size() < 2 || big.empty()) return false;
    string body; char t[160]; uint64_t sz;
    for (auto& r : full) {
        string h = sha_file(go + L"\\" + r); if (h.empty() || !fsize(go + L"\\" + r, &sz)) return false;
        wstring b = backup_dir(go) + L"\\" + r.substr(r.find_last_of(L'\\') + 1);
        if (!CopyFileW((go + L"\\" + r).c_str(), b.c_str(), FALSE) || sha_file(b) != h) return false;
        snprintf(t, sizeof t, "%s %llu ", h.c_str(), (unsigned long long)sz); body += t + u8(r) + "\n"; }
    for (auto& r : big) { if (!fsize(go + L"\\" + r, &sz)) return false; snprintf(t, sizeof t, "- %llu ", (unsigned long long)sz); body += t + u8(r) + "\n"; }
    Sha s; s.add(body.data(), body.size()); body += "fin " + s.hex() + "\n";
    FILE* f = _wfopen(list_path(go).c_str(), L"wb"); if (!f) return false; bool ok = fwrite(body.data(), 1, body.size(), f) == body.size(); ok &= !fclose(f);
    if (!ok) DeleteFileW(list_path(go).c_str()); return ok;
}
// launcher, after installing: list + copies. Returns false (and leaves neither list nor mark, so the game still starts) if something fails.
inline bool write_list(const wstring& go) { DeleteFileW(mark_path(go).c_str()); bool ok = write_list_(go); if (!ok) DeleteFileW(mark_path(go).c_str()); return ok; }
// bad = files that are missing or do not match (empty with Damaged = the list itself is damaged)
inline State check(const wstring& go, std::vector<Item>& bad) {
    bad.clear(); FILE* f = _wfopen(list_path(go).c_str(), L"rb"); if (!f) return GetFileAttributesW(list_path(go).c_str()) == INVALID_FILE_ATTRIBUTES && GetFileAttributesW(mark_path(go).c_str()) == INVALID_FILE_ATTRIBUTES ? NoList : Damaged;
    string s; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n); fclose(f);
    size_t e = s.rfind("fin "); if (e == string::npos || (e && s[e - 1] != '\n')) return Damaged;
    { Sha h; h.add(s.data(), e); if (s.compare(e + 4, 64, h.hex()) || s.size() < e + 68) return Damaged; }
    for (size_t p = 0; p < e;) {
        size_t q = s.find('\n', p); string l = s.substr(p, q - p); p = q + 1; size_t a = l.find(' '), c = a == string::npos ? a : l.find(' ', a + 1); if (c == string::npos) return Damaged;
        Item it{l.substr(0, a), strtoull(l.c_str() + a + 1, 0, 10), u16(l.substr(c + 1))}; uint64_t sz; wstring full = go + L"\\" + it.rel;
        if (!fsize(full, &sz) || sz != it.size || (it.sha != "-" && sha_file(full) != it.sha)) bad.push_back(it); }
    return bad.empty() ? Ok : Damaged;
}
// puts back the files that have a good copy; left = the ones that could not be repaired
inline void restore(const wstring& go, const std::vector<Item>& bad, std::vector<Item>& left) {
    left.clear();
    for (auto& it : bad) { wstring b = backup_dir(go) + L"\\" + it.rel.substr(it.rel.find_last_of(L'\\') + 1), d = go + L"\\" + it.rel;
        bool ok = it.sha != "-" && sha_file(b) == it.sha;
        if (ok) { ok = false; for (int i = 0; i < 30 && !(ok = !!CopyFileW(b.c_str(), d.c_str(), FALSE)); i++) Sleep(100); ok = ok && sha_file(d) == it.sha; }
        if (!ok) left.push_back(it); }
}
}
