// Uçtan uca otomatik test: FareGecis.exe'yi --log --yapay ile başlatır, SendInput ile
// geçiş yaptırır. Fareyi birkaç saniye kendisi oynatır. Gerçek fare testinin yerini tutmaz.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <initializer_list>
#include "../src/esleme.h"
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
using namespace esleme;

static int g_hata, g_kontrol;
static void Kontrol(bool tamam, const char* ad) {
    ++g_kontrol; if (!tamam) ++g_hata;
    printf("  %-6s %s\n", tamam ? "tamam" : "HATA", ad);
}
static Duzen g_d;
static BOOL CALLBACK Ekle(HMONITOR h, HDC, LPRECT, LPARAM) {
    MONITORINFO mi = { sizeof mi }; GetMonitorInfoW(h, &mi);
    if (g_d.adet < EN_COK_EKRAN) g_d.ekran[g_d.adet++] = { mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right, mi.rcMonitor.bottom };
    return TRUE;
}
static void Pompala(DWORD ms) {
    const ULONGLONG son = GetTickCount64() + ms; MSG m;
    do { while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(2); } while (GetTickCount64() < son);
}
static void Oynat(int dx, int dy) {
    INPUT i = {}; i.type = INPUT_MOUSE; i.mi.dx = dx; i.mi.dy = dy; i.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &i, sizeof i);
}
static void Tus(WORD vk, bool birak) {
    INPUT i = {}; i.type = INPUT_KEYBOARD; i.ki.wVk = vk; i.ki.dwFlags = birak ? KEYEVENTF_KEYUP : 0;
    SendInput(1, &i, sizeof i);
}
static POINT Yer() { POINT p; GetCursorPos(&p); return p; }

// Kenarın yanından bir geçiş yaptırır; sonuç doğru satırda mı?
static bool GecisDene(int k, int y, POINT* sonuc) {
    const Alan& a = g_d.ekran[k];
    const bool sola = g_d.solKomsu[k] >= 0;
    const Alan& b = g_d.ekran[sola ? g_d.solKomsu[k] : g_d.sagKomsu[k]];
    SetCursorPos(sola ? a.sol + 2 : a.sag - 3, y); Pompala(12);
    Oynat(sola ? -12 : 12, 0); Pompala(15);
    *sonuc = Yer();
    return b.icerir({ sonuc->x, sonuc->y }) && sonuc->y == SatirEsle(y, a, b);
}

int wmain(int, wchar_t** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    EnumDisplayMonitors(nullptr, nullptr, Ekle, 0); KomsulariBul(g_d);
    if (FindWindowW(L"FareGecisPencere", nullptr)) { puts("FareGecis zaten calisiyor, once kapatin."); return 2; }
    int k = -1;
    for (int i = 0; i < g_d.adet; ++i) if (g_d.solKomsu[i] >= 0) k = i;
    if (k < 0) { puts("Yan yana iki ekran yok."); return 2; }
    const int h = g_d.solKomsu[k];
    const POINT eski = Yer();

    wchar_t yol[MAX_PATH]; GetFullPathNameW(argv[0], MAX_PATH, yol, nullptr);
    *(wcsrchr(yol, L'\\') + 1) = 0; wcscat_s(yol, L"FareGecis.exe");
    wchar_t komut[MAX_PATH + 32]; swprintf_s(komut, L"\"%s\" --log --yapay", yol);
    STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi;
    if (!CreateProcessW(yol, komut, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { puts("baslatilamadi"); return 2; }
    Pompala(1200);
    Kontrol(FindWindowW(L"FareGecisPencere", nullptr) != nullptr, "program acildi");

    POINT r; int yanlis = 0, adet = 0, enFark = 0;
    for (int yon : { 0, 1 }) {
        const int kk = yon ? h : k; const Alan& a = g_d.ekran[kk];
        for (int i = 0; i <= 60; ++i) {
            const int y = a.ust + (a.yukseklik() - 1) * i / 60; ++adet;
            if (!GecisDene(kk, y, &r)) { ++yanlis; printf("    ekran %d y=%d -> %ld,%ld\n", kk, y, r.x, r.y); continue; }
            Oynat(yon ? -40 : 40, 0); Pompala(15);
            const POINT g = Yer();
            if (!a.icerir({ g.x, g.y })) { ++yanlis; continue; }
            if (abs(g.y - y) > enFark) enFark = abs(g.y - y);
        }
    }
    printf("    %d gidis-donus, en buyuk dikey fark %d px\n", adet, enFark);
    Kontrol(!yanlis, "kenar boyunca iki yonde gecis");
    Kontrol(enFark <= 1, "donus farki en cok 1 px");

    // Tam ekran pencere öne gelince kanca kalkmalı; bizim eşlememiz uygulanmamalı.
    WNDCLASSW wc = {}; wc.lpfnWndProc = DefWindowProcW; wc.lpszClassName = L"FGTest"; wc.hbrBackground = (HBRUSH)GetStockObject(DKGRAY_BRUSH);
    RegisterClassW(&wc);
    const Alan& hb = g_d.ekran[h]; const Alan& kb = g_d.ekran[k];
    const int yT = kb.ust + 50;
    HWND w = CreateWindowExW(WS_EX_TOPMOST, L"FGTest", L"FG test", WS_POPUP | WS_VISIBLE, hb.sol, hb.ust, hb.sag - hb.sol, hb.yukseklik(), nullptr, nullptr, nullptr, nullptr);
    SetForegroundWindow(w); Pompala(900);
    if (GetForegroundWindow() == w) Kontrol(!GecisDene(k, yT, &r), "tam ekran ondeyken kanca kapali");
    else puts("  atlandi: test penceresi one gelemedi (tam ekran)");
    DestroyWindow(w); Pompala(900);
    Kontrol(GecisDene(k, yT, &r), "tam ekran kapaninca kanca geri geldi");

    w = CreateWindowExW(0, L"FGTest", L"FG test", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_MAXIMIZE, hb.sol + 50, hb.ust + 50, 800, 600, nullptr, nullptr, nullptr, nullptr);
    ShowWindow(w, SW_MAXIMIZE); SetForegroundWindow(w); Pompala(900);
    if (GetForegroundWindow() == w) Kontrol(GecisDene(k, yT, &r), "buyutulmus pencere tam ekran sayilmiyor");
    else puts("  atlandi: test penceresi one gelemedi (buyutulmus)");
    DestroyWindow(w); Pompala(300);

    // Duraklat ve devam (menü komutu).
    const HWND p = FindWindowW(L"FareGecisPencere", nullptr);
    PostMessageW(p, WM_COMMAND, 1, 0); Pompala(300);
    Kontrol(!GecisDene(k, yT, &r), "duraklatinca kanca kapali");
    PostMessageW(p, WM_COMMAND, 1, 0); Pompala(800);
    Kontrol(GecisDene(k, yT, &r), "devam edince kanca acik");

    // İkinci kopya: uyarı verip çıkmalı.
    STARTUPINFOW s2 = { sizeof s2 }; PROCESS_INFORMATION p2; DWORD kod = 0;
    CreateProcessW(yol, nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s2, &p2);
    HWND kutu = nullptr;
    for (int i = 0; i < 50 && !kutu; ++i) {
        Pompala(50);
        for (HWND x = nullptr; (x = FindWindowExW(nullptr, x, L"#32770", L"FareGecis")) != nullptr;) {
            DWORD no; GetWindowThreadProcessId(x, &no); if (no == p2.dwProcessId) kutu = x;
        }
    }
    if (kutu) PostMessageW(kutu, WM_CLOSE, 0, 0);
    WaitForSingleObject(p2.hProcess, 3000); GetExitCodeProcess(p2.hProcess, &kod);
    Kontrol(kutu && kod == 1, "ikinci kopya uyarip cikti");

    // Acil kısayol.
    for (int v : { VK_CONTROL, VK_MENU, VK_SHIFT, VK_F12 }) Tus((WORD)v, false);
    for (int v : { VK_F12, VK_SHIFT, VK_MENU, VK_CONTROL }) Tus((WORD)v, true);
    const bool cikti = WaitForSingleObject(pi.hProcess, 3000) == WAIT_OBJECT_0;
    Kontrol(cikti, "Ctrl+Alt+Shift+F12 programi kapatti");
    if (!cikti) PostMessageW(p, WM_CLOSE, 0, 0);

    SetCursorPos(eski.x, eski.y);
    printf("\n%d kontrol, %d hata\n", g_kontrol, g_hata);
    return g_hata ? 1 : 0;
}
