// Geliştirme aracı: Windows'un bu makinedeki imleç davranışını ölçer.
// Fareyi birkaç saniye kendisi oynatır, sonra eski yerine koyar.
#include <windows.h>
#include <stdio.h>
#pragma comment(lib, "user32.lib")

struct Olay { POINT onerilen, simdi; DWORD bayrak; bool icBaslatti; };
static Olay  g_olay[4096];
static int   g_adet;
static bool  g_setIcinde;
static int   g_kancaHedefli;       // 1: kanca içinde SetCursorPos dene
static POINT g_hedef, g_sonuc;
static volatile bool g_yuk;
static int   g_yukDeneme, g_yukYanlis, g_yukBasarisiz, g_yukSapan;

static LRESULT CALLBACK Kanca(int kod, WPARAM w, LPARAM l) {
    if (kod == HC_ACTION && w == WM_MOUSEMOVE) {
        auto* m = (MSLLHOOKSTRUCT*)l;
        POINT s; GetCursorPos(&s);
        if (g_yuk) {
            static POINT beklenen; static int n;
            if (g_yukDeneme && (s.x != beklenen.x || s.y != beklenen.y)) ++g_yukSapan;
            ++n;
            beklenen = (n & 1) ? POINT{ -1 - (n * 37) % 1900, 174 + (n * 131) % 1080 } : POINT{ (n * 41) % 2560, (n * 577) % 1440 };
            if (!SetCursorPos(beklenen.x, beklenen.y)) ++g_yukBasarisiz;
            POINT g; GetCursorPos(&g);
            ++g_yukDeneme;
            g_yukYanlis += g.x != beklenen.x || g.y != beklenen.y;
            return 1;
        }
        if (g_adet < 4096) g_olay[g_adet++] = { m->pt, s, m->flags, g_setIcinde };
        if (g_kancaHedefli && !g_setIcinde) {
            g_kancaHedefli = 0;
            g_setIcinde = true;
            SetCursorPos(g_hedef.x, g_hedef.y);
            GetCursorPos(&g_sonuc);
            g_setIcinde = false;
            return 1;
        }
    }
    return CallNextHookEx(nullptr, kod, w, l);
}
static void Pompala(DWORD ms) {
    const ULONGLONG son = GetTickCount64() + ms;
    MSG msg;
    do {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 5, QS_ALLINPUT);
    } while (GetTickCount64() < son);
}
static void Oynat(int dx, int dy) {
    INPUT i = {}; i.type = INPUT_MOUSE; i.mi.dx = dx; i.mi.dy = dy; i.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &i, sizeof i);
}

int main() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    POINT eski; GetCursorPos(&eski);
    const RECT L = { 0, 0, 2560, 1440 }, H = { -1920, 174, 0, 1254 };   // yalnızca bu ölçüm için

    // 1) Farklı DPI'lı ekranlar arasında SetCursorPos tek çağrıda doğru yere düşüyor mu?
    int deneme = 0, yanlis = 0;
    for (int i = 0; i < 400; ++i) {
        const RECT& r = (i & 1) ? H : L;
        const POINT p = { r.left + (i * 7919) % (r.right - r.left), r.top + (i * 104729) % (r.bottom - r.top) };
        SetLastError(0);
        const BOOL tamam = SetCursorPos(p.x, p.y);
        const DWORD hata = GetLastError();
        POINT g; GetCursorPos(&g); ++deneme;
        if (g.x != p.x || g.y != p.y) {
            POINT g2, g3; GetCursorPos(&g2); Sleep(20); GetCursorPos(&g3);
            printf("  i=%d donus=%d hata=%lu hemen=%ld,%ld tekrar=%ld,%ld 20ms=%ld,%ld istenen=%ld,%ld\n", i, tamam, hata, g.x, g.y, g2.x, g2.y, g3.x, g3.y, p.x, p.y);
        }
        if (g.x != p.x || g.y != p.y) { if (yanlis++ < 5) printf("  yanlis: istenen %ld,%ld gelen %ld,%ld\n", p.x, p.y, g.x, g.y); }
    }
    printf("1) SetCursorPos ekranlar arasi: %d deneme, %d yanlis\n", deneme, yanlis);

    HHOOK k = SetWindowsHookExW(WH_MOUSE_LL, Kanca, GetModuleHandleW(nullptr), 0);
    if (!k) { printf("kanca kurulamadi %lu\n", GetLastError()); return 1; }

    // 2) SetCursorPos kancayı tetikliyor mu?
    Pompala(50); g_adet = 0;
    SetCursorPos(500, 500); Pompala(100); SetCursorPos(-500, 500); Pompala(100);
    printf("2) SetCursorPos sonrasi kanca olayi: %d\n", g_adet);

    // 3) Olü bölgede kancaya gelen önerilen nokta ve Windows'un bıraktığı yer.
    puts("3) Goreli hareket, kancanin gordugu (bas -> onerilen -> Windows'un sonucu):");
    struct { int x, y, dx, dy; } d[] = {
        { 3, 20, -12, 0 }, { 3, 100, -12, 0 }, { 3, 700, -12, 0 }, { 3, 1300, -12, 0 }, { 3, 1435, -12, 0 },
        { 0, 50, -1, 0 }, { 3, 50, -200, -20 }, { -3, 180, 12, 0 }, { -3, 700, 12, 0 }, { -3, 1250, 12, 0 },
        { -10, 176, 4, -40 }, { -10, 1250, 4, 60 }, { -10, 174, 0, -10 } };
    for (auto& t : d) {
        SetCursorPos(t.x, t.y); Pompala(30); g_adet = 0;
        Oynat(t.dx, t.dy); Pompala(40);
        POINT g; GetCursorPos(&g);
        printf("  %5d,%4d  d=%4d,%3d ", t.x, t.y, t.dx, t.dy);
        for (int i = 0; i < g_adet; ++i) printf(" [%ld,%ld simdi %ld,%ld bayrak %lu]", g_olay[i].onerilen.x, g_olay[i].onerilen.y, g_olay[i].simdi.x, g_olay[i].simdi.y, g_olay[i].bayrak);
        printf("  -> %ld,%ld\n", g.x, g.y);
    }

    // 4) Kanca içinde tek SetCursorPos + olayı yutma.
    deneme = yanlis = 0; int icOlay = 0, sonraSapan = 0;
    for (int i = 0; i < 100; ++i) {
        const bool sola = !(i & 1);
        const RECT &a = sola ? L : H, &b = sola ? H : L;
        SetCursorPos(sola ? a.left + 2 : a.right - 3, a.top + (i * 131) % (a.bottom - a.top)); Pompala(5);
        g_hedef = { sola ? b.right - 9 : b.left + 8, b.top + (i * 577) % (b.bottom - b.top) };
        g_adet = 0; g_kancaHedefli = 1;
        Oynat(sola ? -10 : 10, 0); Pompala(20);
        for (int j = 0; j < g_adet; ++j) icOlay += g_olay[j].icBaslatti;
        POINT g; GetCursorPos(&g); ++deneme;
        yanlis += g_sonuc.x != g_hedef.x || g_sonuc.y != g_hedef.y;
        sonraSapan += g.x != g_hedef.x || g.y != g_hedef.y;
    }
    printf("4) Kanca icinde SetCursorPos: %d deneme, hemen sonra yanlis %d, 20 ms sonra sapan %d, ic ice olay %d\n", deneme, yanlis, sonraSapan, icOlay);

    // 5) Yuk altinda: ayri is parcacigi araliksiz hareket gonderirken kanca her olayda karsi ekrana tasir.
    g_yuk = true;
    HANDLE t = CreateThread(nullptr, 0, [](void*) -> DWORD {
        for (int i = 0; i < 6000; ++i) { Oynat((i & 1) ? 7 : -7, (i % 5) - 2); if (!(i % 4)) Sleep(1); }
        return 0; }, nullptr, 0, nullptr);
    while (WaitForSingleObject(t, 0) == WAIT_TIMEOUT) Pompala(20);
    g_yuk = false;
    printf("5) Yuk altinda kanca ici tasima: %d deneme, hemen yanlis %d, SetCursorPos basarisiz %d, sonraki olayda sapan %d\n", g_yukDeneme, g_yukYanlis, g_yukBasarisiz, g_yukSapan);
    UnhookWindowsHookEx(k);
    SetCursorPos(eski.x, eski.y);
    return 0;
}
