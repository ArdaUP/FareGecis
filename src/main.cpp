// FareGecis: farklı yükseklikteki ekranlar arasında fareyi orantılı geçirir.
//
// İki iş parçacığı vardır:
//  - Kanca: yalnızca WH_MOUSE_LL. Dosya, bellek ayırma, bekleme yok. Ekran düzeni ona aittir.
//  - Ana  : tepsi, kısayol, oyun/tam ekran izleme, kancanın sağlığı, çıkışta günlük yazma.
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <strsafe.h>
#include <initializer_list>
#include "esleme.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")

using namespace esleme;

static const wchar_t* const AD = L"FareGecis";

// ---------------------------------------------------------------- günlük (yalnızca --log)

enum Tur : BYTE { T_GECIS, T_KOSE, T_IZ, T_ATLAMA, T_SAPMA, T_KIRPILI, T_KUR, T_KALDIR, T_DUZEN };
static const char* const TUR_ADI[] = { "GECIS", "KOSE", "IZ", "ATLAMA", "SAPMA", "KIRPILI", "KUR", "KALDIR", "DUZEN" };

struct Kayit {
    LONGLONG zaman;
    Tur      tur;
    BYTE     dugme, yapay;
    int      sureUs;
    POINT    simdi, onerilen, hedef;
};
constexpr LONG KAYIT_SINIRI = 200000;
constexpr int  IZ_BOYU = 12;           // her geçişten sonra kaydedilecek olay sayısı

static Kayit*        g_kayit;          // --log yoksa nullptr
static volatile LONG g_kayitAdet;
static LONGLONG      g_frekans, g_baslangic;
static LONGLONG      g_toplamSure, g_enUzunSure, g_hareketAdet;

static LONGLONG Simdi() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }

static void Kaydet(Tur tur, POINT s, POINT o, POINT h, BYTE dugme, BYTE yapay, LONGLONG bas) {
    if (!g_kayit) return;
    const LONG i = InterlockedIncrement(&g_kayitAdet) - 1;
    if (i >= KAYIT_SINIRI) return;
    const LONGLONG t = Simdi();
    g_kayit[i] = { t, tur, dugme, yapay, bas ? (int)((t - bas) * 1000000 / g_frekans) : 0, s, o, h };
}

// ---------------------------------------------------------------- kanca iş parçacığı

enum { M_KUR = WM_APP + 1, M_KALDIR, M_YENIDEN, M_DUZEN };

static DWORD         g_kancaIsNo;
static HANDLE        g_kancaHazir;
static volatile LONG g_kancaVar;       // kanca kurulu mu (ana iş parçacığı okur)
static volatile LONG g_olaySayaci;     // kancaya gelen olay sayısı (sağlık denetimi)
static bool          g_yapayKabul;     // yalnızca otomatik test

static HHOOK g_kanca;
static Duzen g_duzen;
static BYTE  g_dugme;
static int   g_iz;                     // kalan iz kaydı
static int   g_sonEkran = -1;
static bool  g_dogrulaBekliyor;        // son olayda SetCursorPos çağrıldı
static POINT g_dogrulaEski, g_dogrulaHedef;

static LONGLONG Mesafe2(POINT a, POINT b) {
    const LONGLONG dx = (LONGLONG)a.x - b.x, dy = (LONGLONG)a.y - b.y;
    return dx * dx + dy * dy;
}

static bool HareketiIsle(const MSLLHOOKSTRUCT& m, LONGLONG bas) {
    const BYTE yapay = (m.flags & LLMHF_INJECTED) ? 1 : 0;
    POINT s;
    if (!GetCursorPos(&s)) return false;

    // SetCursorPos'un sonucu ancak bir sonraki olayda güvenle okunur; hemen ardından
    // GetCursorPos nadiren eski yeri verir. Eski yer hâlâ görünüyorsa hedefi esas al.
    if (g_dogrulaBekliyor) {
        g_dogrulaBekliyor = false;
        if (s.x != g_dogrulaHedef.x || s.y != g_dogrulaHedef.y) {
            Kaydet(T_SAPMA, s, m.pt, g_dogrulaHedef, g_dugme, yapay, bas);
            if (s.x == g_dogrulaEski.x && s.y == g_dogrulaEski.y &&
                Mesafe2(m.pt, g_dogrulaHedef) < Mesafe2(m.pt, s)) s = g_dogrulaHedef;
        }
    }

    const Sonuc r = GecisHesapla(g_duzen, { s.x, s.y }, { m.pt.x, m.pt.y });
    if (r.kaynak >= 0) {
        if (g_sonEkran >= 0 && g_sonEkran != r.kaynak)     // bizim taşımadığımız ekran değişimi
            Kaydet(T_ATLAMA, s, m.pt, s, g_dugme, yapay, bas);
        g_sonEkran = r.kaynak;
    }
    if (r.karar == Karar::Birak) {
        if (g_iz > 0) { --g_iz; Kaydet(T_IZ, s, m.pt, m.pt, g_dugme, yapay, bas); }
        return false;
    }

    const POINT hedef = { r.nokta.x, r.nokta.y };
    RECT kirpma;                                            // başka program fareyi hapsetmişse karışma
    if (GetClipCursor(&kirpma) && !PtInRect(&kirpma, hedef)) {
        Kaydet(T_KIRPILI, s, m.pt, hedef, g_dugme, yapay, bas);
        return false;
    }
    if (!SetCursorPos(hedef.x, hedef.y)) return false;

    g_dogrulaBekliyor = true;
    g_dogrulaEski = s;
    g_dogrulaHedef = hedef;
    g_sonEkran = r.hedef;
    if (r.karar == Karar::Gecis) g_iz = IZ_BOYU;
    Kaydet(r.karar == Karar::Gecis ? T_GECIS : T_KOSE, s, m.pt, hedef, g_dugme, yapay, bas);
    return true;
}

static LRESULT CALLBACK FareKancasi(int kod, WPARAM w, LPARAM l) {
    if (kod == HC_ACTION) {
        g_olaySayaci = g_olaySayaci + 1;                    // tek yazar: bu iş parçacığı
        const MSLLHOOKSTRUCT& m = *(const MSLLHOOKSTRUCT*)l;
        switch (w) {
        case WM_MOUSEMOVE: {
            // Dokunmatik ekran/kalem noktaları mutlak konumdur, orantılanmaz.
            const bool dokunma = (m.dwExtraInfo & 0xFFFFFF00) == 0xFF515700;
            if (dokunma || ((m.flags & LLMHF_INJECTED) && !g_yapayKabul)) break;
            const LONGLONG bas = g_kayit ? Simdi() : 0;
            const bool yut = HareketiIsle(m, bas);
            if (g_kayit) {
                const LONGLONG sure = Simdi() - bas;
                g_toplamSure += sure; ++g_hareketAdet;
                if (sure > g_enUzunSure) g_enUzunSure = sure;
            }
            if (yut) return 1;
            break;
        }
        case WM_LBUTTONDOWN: g_dugme |= 1; break;
        case WM_LBUTTONUP:   g_dugme &= ~1; break;
        case WM_RBUTTONDOWN: g_dugme |= 2; break;
        case WM_RBUTTONUP:   g_dugme &= ~2; break;
        }
    }
    return CallNextHookEx(nullptr, kod, w, l);
}

static BOOL CALLBACK EkranEkle(HMONITOR h, HDC, LPRECT, LPARAM l) {
    Duzen& d = *(Duzen*)l;
    MONITORINFO mi = { sizeof mi };
    if (d.adet < EN_COK_EKRAN && GetMonitorInfoW(h, &mi)) {
        const RECT& r = mi.rcMonitor;
        if (r.right > r.left && r.bottom > r.top)
            d.ekran[d.adet++] = { r.left, r.top, r.right, r.bottom };
    }
    return TRUE;
}

static void DuzeniOku() {
    Duzen d;
    EnumDisplayMonitors(nullptr, nullptr, EkranEkle, (LPARAM)&d);
    KomsulariBul(d);
    g_duzen = d;
    g_sonEkran = -1;
    g_dogrulaBekliyor = false;
    for (int i = 0; i < d.adet; ++i)
        Kaydet(T_DUZEN, { d.ekran[i].sol, d.ekran[i].ust }, { d.ekran[i].sag, d.ekran[i].alt },
               { d.solKomsu[i], d.sagKomsu[i] }, 0, 0, 0);
}

static void KancaKaldir() {
    if (!g_kanca) return;
    UnhookWindowsHookEx(g_kanca);
    g_kanca = nullptr;
    InterlockedExchange(&g_kancaVar, 0);
    Kaydet(T_KALDIR, {}, {}, {}, 0, 0, 0);
}

static void KancaKur() {
    if (g_kanca) return;
    g_dugme = 0; g_iz = 0; g_sonEkran = -1; g_dogrulaBekliyor = false;
    g_kanca = SetWindowsHookExW(WH_MOUSE_LL, FareKancasi, GetModuleHandleW(nullptr), 0);
    if (!g_kanca) return;
    InterlockedExchange(&g_kancaVar, 1);
    Kaydet(T_KUR, {}, {}, {}, 0, 0, 0);
}

static DWORD WINAPI KancaIsi(void*) {
    MSG msg;
    PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);         // ileti kuyruğunu oluştur
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    DuzeniOku();
    SetEvent(g_kancaHazir);
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        switch (msg.message) {
        case M_KUR:     KancaKur(); break;
        case M_KALDIR:  KancaKaldir(); break;
        case M_YENIDEN: KancaKaldir(); KancaKur(); break;
        case M_DUZEN:   DuzeniOku(); break;
        }
    }
    KancaKaldir();
    return 0;
}

static void KancayaGonder(UINT ileti) { PostThreadMessageW(g_kancaIsNo, ileti, 0, 0); }

// ---------------------------------------------------------------- oyun ve tam ekran algılama

static wchar_t g_epicYol[64][MAX_PATH];
static int     g_epicAdet;

// Epic oyunları istenen klasöre kurulabilir; kurulu yerler Epic'in kendi bildirim dosyalarındadır.
static void EpicYollariniOku() {
    g_epicAdet = 0;
    wchar_t kok[MAX_PATH], desen[MAX_PATH];
    if (!GetEnvironmentVariableW(L"ProgramData", kok, MAX_PATH)) return;
    StringCchCatW(kok, MAX_PATH, L"\\Epic\\EpicGamesLauncher\\Data\\Manifests\\");
    StringCchPrintfW(desen, MAX_PATH, L"%s*.item", kok);
    WIN32_FIND_DATAW f;
    HANDLE ara = FindFirstFileW(desen, &f);
    if (ara == INVALID_HANDLE_VALUE) return;
    static char icerik[256 * 1024];
    do {
        wchar_t yol[MAX_PATH];
        StringCchPrintfW(yol, MAX_PATH, L"%s%s", kok, f.cFileName);
        HANDLE d = CreateFileW(yol, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (d == INVALID_HANDLE_VALUE) continue;
        DWORD n = 0;
        const BOOL okundu = ReadFile(d, icerik, sizeof icerik - 1, &n, nullptr);
        CloseHandle(d);
        if (!okundu) continue;
        icerik[n] = 0;
        const char* p = strstr(icerik, "\"InstallLocation\"");
        if (p) p = strchr(p + 17, '"');
        if (!p) continue;
        char u8[MAX_PATH * 3]; int k = 0;
        for (++p; *p && *p != '"' && k < (int)sizeof u8 - 1; ++p) {
            if (*p == '\\' && p[1]) ++p;                    // JSON kaçışı
            u8[k++] = *p == '/' ? '\\' : *p;
        }
        u8[k] = 0;
        if (k > 3 && MultiByteToWideChar(CP_UTF8, 0, u8, -1, g_epicYol[g_epicAdet], MAX_PATH)) ++g_epicAdet;
    } while (g_epicAdet < 64 && FindNextFileW(ara, &f));
    FindClose(ara);
}

static bool Iceriyor(const wchar_t* metin, const wchar_t* parca) {
    return FindStringOrdinal(FIND_FROMSTART, metin, -1, parca, -1, TRUE) >= 0;
}
static const wchar_t* DosyaAdi(const wchar_t* yol) {
    const wchar_t* p = wcsrchr(yol, L'\\');
    return p ? p + 1 : yol;
}
static bool DosyaVar(const wchar_t* yol) { return GetFileAttributesW(yol) != INVALID_FILE_ATTRIBUTES; }

static bool OyunYolu(const wchar_t* yol) {
    if (Iceriyor(yol, L"\\Riot Games\\") || Iceriyor(yol, L"\\steamapps\\common\\") || Iceriyor(yol, L"\\XboxGames\\"))
        return true;
    if (Iceriyor(yol, L"\\Epic Games\\") && !Iceriyor(yol, L"\\Epic Games\\Launcher\\")) return true;
    for (int i = 0; i < g_epicAdet; ++i) {
        const int n = lstrlenW(g_epicYol[i]);
        if (CompareStringOrdinal(yol, min(n, lstrlenW(yol)), g_epicYol[i], n, TRUE) == CSTR_EQUAL &&
            (yol[n] == L'\\' || yol[n] == 0)) return true;
    }
    // Xbox/Microsoft Store oyunlarının yanında MicrosoftGame.config bulunur.
    wchar_t aday[MAX_PATH];
    if (SUCCEEDED(StringCchCopyW(aday, MAX_PATH, yol))) {
        if (wchar_t* p = wcsrchr(aday, L'\\')) {
            p[1] = 0;
            if (SUCCEEDED(StringCchCatW(aday, MAX_PATH, L"MicrosoftGame.config")) && DosyaVar(aday)) return true;
        }
    }
    const int w = FindStringOrdinal(FIND_FROMSTART, yol, -1, L"\\WindowsApps\\", -1, TRUE);
    if (w >= 0 && SUCCEEDED(StringCchCopyW(aday, MAX_PATH, yol))) {
        if (wchar_t* p = wcschr(aday + w + 13, L'\\')) {
            p[1] = 0;
            if (SUCCEEDED(StringCchCatW(aday, MAX_PATH, L"MicrosoftGame.config")) && DosyaVar(aday)) return true;
        }
    }
    return false;
}

struct Surec { bool oyun, kabuk; };

static DWORD PencereSureci(HWND h) {
    DWORD no = 0;
    GetWindowThreadProcessId(h, &no);
    return no;
}

static Surec SurecIncele(HWND h) {
    static HWND sonPencere; static DWORD sonNo; static Surec son;
    const DWORD no = PencereSureci(h);
    if (h == sonPencere && no == sonNo) return son;

    Surec s = { false, false };
    wchar_t yol[1024] = L""; DWORD n = ARRAYSIZE(yol);
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, no);
    if (!p || !QueryFullProcessImageNameW(p, 0, yol, &n)) {
        s.oyun = true;                                      // bilgisi okunamayan korumalı süreç: uzak dur
    } else {
        const wchar_t* ad = DosyaAdi(yol);
        if (!lstrcmpiW(ad, L"ApplicationFrameHost.exe")) {  // UWP: asıl süreç içteki pencerededir
            const HWND ic = FindWindowExW(h, nullptr, L"Windows.UI.Core.CoreWindow", nullptr);
            if (ic) {
                HANDLE q = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, PencereSureci(ic));
                n = ARRAYSIZE(yol);
                if (q) { QueryFullProcessImageNameW(q, 0, yol, &n); CloseHandle(q); }
            }
        }
        for (const wchar_t* k : { L"explorer.exe", L"StartMenuExperienceHost.exe", L"SearchHost.exe", L"ShellExperienceHost.exe", L"ShellHost.exe" })
            s.kabuk |= !lstrcmpiW(ad, k);
        s.oyun = !s.kabuk && OyunYolu(yol);
    }
    if (p) CloseHandle(p);
    sonPencere = h; sonNo = no; son = s;
    return s;
}

static bool TamEkran(HWND h) {
    RECT r; MONITORINFO mi = { sizeof mi };
    if (!IsWindowVisible(h) || IsIconic(h) || !GetWindowRect(h, &r)) return false;
    if (!GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi)) return false;
    const RECT& e = mi.rcMonitor;
    if (r.left > e.left || r.top > e.top || r.right < e.right || r.bottom < e.bottom) return false;
    // Görev çubuğu olmayan ekranda büyütülmüş sıradan pencere de ekranı kaplar; o tam ekran değildir.
    const LONG_PTR stil = GetWindowLongPtrW(h, GWL_STYLE);
    return !(IsZoomed(h) && (stil & (WS_CAPTION | WS_THICKFRAME)));
}

// ---------------------------------------------------------------- ana iş parçacığı

enum class Durum { Etkin, Duraklatildi, Oyun, TamEkran };
static const wchar_t* const DURUM_ADI[] = { L"Etkin", L"Duraklatıldı", L"Beklemede: oyun önde", L"Beklemede: tam ekran uygulama önde" };

constexpr UINT WM_TEPSI = WM_APP + 100;
enum { K_DURAKLAT = 1, K_CIKIS, KISAYOL_ACIL = 1, Z_IZLE = 1, Z_DUZEN = 2 };

static HWND  g_pencere;
static UINT  g_tepsiYeniden;
static HICON g_simge[2];
static Durum g_durum = Durum::Etkin;
static bool  g_duraklatildi;

// 32x32 simge: solda küçük, sağda büyük ekran, aralarında geçiş çizgisi.
static HICON SimgeYap(DWORD renk) {
    static DWORD nokta[32 * 32];
    auto doldur = [&](int x0, int y0, int x1, int y1, DWORD c) {
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) nokta[y * 32 + x] = c;
    };
    ZeroMemory(nokta, sizeof nokta);
    doldur(0, 9, 12, 23, renk);   doldur(2, 11, 10, 21, 0xFFFFFFFF);
    doldur(14, 4, 32, 28, renk);  doldur(16, 6, 30, 26, 0xFFFFFFFF);
    doldur(5, 15, 25, 17, renk);
    static const BYTE maske[32 * 4] = {};
    ICONINFO b = { TRUE, 0, 0, CreateBitmap(32, 32, 1, 1, maske), CreateBitmap(32, 32, 1, 32, nokta) };
    HICON s = CreateIconIndirect(&b);
    DeleteObject(b.hbmMask); DeleteObject(b.hbmColor);
    return s;
}

static void Tepsi(DWORD islem) {
    NOTIFYICONDATAW n = { sizeof n };
    n.hWnd = g_pencere; n.uID = 1;
    n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    n.uCallbackMessage = WM_TEPSI;
    n.hIcon = g_simge[g_durum == Durum::Etkin ? 0 : 1];
    StringCchPrintfW(n.szTip, ARRAYSIZE(n.szTip), L"%s - %s", AD, DURUM_ADI[(int)g_durum]);
    Shell_NotifyIconW(islem, &n);
}

static void DurumuGuncelle() {
    Durum yeni = g_durum;
    if (g_duraklatildi) yeni = Durum::Duraklatildi;
    else if (const HWND h = GetForegroundWindow()) {
        const Surec s = SurecIncele(h);
        yeni = s.oyun ? Durum::Oyun : (!s.kabuk && TamEkran(h)) ? Durum::TamEkran : Durum::Etkin;
    } else if (g_durum == Durum::Duraklatildi) yeni = Durum::Etkin;
    if (yeni == g_durum) return;
    const bool eskiAcik = g_durum == Durum::Etkin, yeniAcik = yeni == Durum::Etkin;
    g_durum = yeni;
    if (eskiAcik != yeniAcik) KancayaGonder(yeniAcik ? M_KUR : M_KALDIR);
    Tepsi(NIM_MODIFY);
}

// İmleç yer değiştirdiği hâlde kancaya hiç olay gelmiyorsa Windows kancayı düşürmüş olabilir.
static void KancaSagligi() {
    static POINT sonYer; static LONG sonSayac; static int supheli; static ULONGLONG sonOnarim;
    POINT p;
    if (!GetCursorPos(&p)) return;
    const LONG sayac = g_olaySayaci;
    const bool oynadi = p.x != sonYer.x || p.y != sonYer.y;
    if (sayac != sonSayac || g_durum != Durum::Etkin) supheli = 0;
    else if (oynadi || !g_kancaVar) ++supheli;
    sonYer = p; sonSayac = sayac;
    if (supheli >= 2 && GetTickCount64() - sonOnarim > 5000) {
        sonOnarim = GetTickCount64(); supheli = 0;
        KancayaGonder(M_YENIDEN);
    }
}

static void CALLBACK OnPencereDegisti(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) { DurumuGuncelle(); }

static void MenuGoster(int x, int y) {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING | MF_GRAYED, 0, DURUM_ADI[(int)g_durum]);
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, K_DURAKLAT, g_duraklatildi ? L"Devam" : L"Duraklat");
    AppendMenuW(m, MF_STRING, K_CIKIS, L"Çıkış\tCtrl+Alt+Shift+F12");
    SetForegroundWindow(g_pencere);                         // dışarı tıklanınca menü kapansın
    TrackPopupMenu(m, TPM_RIGHTBUTTON, x, y, 0, g_pencere, nullptr);
    PostMessageW(g_pencere, WM_NULL, 0, 0);
    DestroyMenu(m);
}

static LRESULT CALLBACK PencereIslemi(HWND h, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case WM_TIMER:
        if (w == Z_DUZEN) { KillTimer(h, Z_DUZEN); KancayaGonder(M_DUZEN); }
        else { DurumuGuncelle(); KancaSagligi(); }
        return 0;
    case WM_DISPLAYCHANGE:
        KancayaGonder(M_DUZEN);
        SetTimer(h, Z_DUZEN, 1000, nullptr);                // düzen birkaç adımda oturabilir
        return 0;
    case WM_HOTKEY:
        if (w == KISAYOL_ACIL) DestroyWindow(h);
        return 0;
    case WM_TEPSI:
        if (LOWORD(l) == WM_RBUTTONUP || LOWORD(l) == WM_LBUTTONUP) {
            POINT p; GetCursorPos(&p); MenuGoster(p.x, p.y);
        }
        return 0;
    case WM_COMMAND:
        if (LOWORD(w) == K_DURAKLAT) { g_duraklatildi = !g_duraklatildi; DurumuGuncelle(); }
        if (LOWORD(w) == K_CIKIS) DestroyWindow(h);
        return 0;
    case WM_ENDSESSION:
        if (w) DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    if (msg == g_tepsiYeniden && msg) { Tepsi(NIM_ADD); return 0; }
    return DefWindowProcW(h, msg, w, l);
}

static bool LittleBigMouseCalisiyor() {
    bool var = false;
    HANDLE a = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (a == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W p = { sizeof p };
    for (BOOL t = Process32FirstW(a, &p); t && !var; t = Process32NextW(a, &p))
        var = Iceriyor(p.szExeFile, L"LittleBigMouse");
    CloseHandle(a);
    return var;
}

static void GunluguYaz() {
    if (!g_kayit) return;
    wchar_t yol[MAX_PATH];
    GetModuleFileNameW(nullptr, yol, MAX_PATH);
    *(wchar_t*)DosyaAdi(yol) = 0;
    StringCchCatW(yol, MAX_PATH, L"gunluk");
    CreateDirectoryW(yol, nullptr);
    SYSTEMTIME z; GetLocalTime(&z);
    wchar_t dosya[MAX_PATH];
    StringCchPrintfW(dosya, MAX_PATH, L"%s\\FareGecis-%04u%02u%02u-%02u%02u%02u.csv", yol, z.wYear, z.wMonth, z.wDay, z.wHour, z.wMinute, z.wSecond);
    HANDLE d = CreateFileW(dosya, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (d == INVALID_HANDLE_VALUE) { MessageBoxW(nullptr, L"Günlük dosyası yazılamadı.", AD, MB_ICONWARNING); return; }

    static char tampon[64 * 1024]; size_t dolu = 0; DWORD n;
    auto yaz = [&](const char* s) {
        const size_t u = strlen(s);
        if (dolu + u > sizeof tampon) { WriteFile(d, tampon, (DWORD)dolu, &n, nullptr); dolu = 0; }
        memcpy(tampon + dolu, s, u); dolu += u;
    };
    char s[256];
    const LONG toplam = g_kayitAdet, adet = min(toplam, KAYIT_SINIRI);
    StringCchPrintfA(s, sizeof s, "# hareket=%lld ort_us=%lld.%02lld en_uzun_us=%lld kayit=%ld kaybolan=%ld\r\n", g_hareketAdet,
        g_hareketAdet ? g_toplamSure * 1000000 / g_frekans / g_hareketAdet : 0,
        g_hareketAdet ? g_toplamSure * 100000000 / g_frekans / g_hareketAdet % 100 : 0,
        g_enUzunSure * 1000000 / g_frekans, adet, toplam - adet);
    yaz(s);
    yaz("ms,tur,dugme,yapay,sure_us,simdi_x,simdi_y,onerilen_x,onerilen_y,hedef_x,hedef_y\r\n");
    for (LONG i = 0; i < adet; ++i) {
        const Kayit& k = g_kayit[i];
        const LONGLONG us = (k.zaman - g_baslangic) * 1000000 / g_frekans;
        StringCchPrintfA(s, sizeof s, "%lld.%03lld,%s,%d,%d,%d,%ld,%ld,%ld,%ld,%ld,%ld\r\n", us / 1000, us % 1000, TUR_ADI[k.tur],
            k.dugme, k.yapay, k.sureUs, k.simdi.x, k.simdi.y, k.onerilen.x, k.onerilen.y, k.hedef.x, k.hedef.y);
        yaz(s);
    }
    WriteFile(d, tampon, (DWORD)dolu, &n, nullptr);
    CloseHandle(d);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int) {
    bool gunluk = false;
    int argc = 0;
    if (LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc)) {
        for (int i = 1; i < argc; ++i) {
            if (!lstrcmpiW(argv[i], L"--log")) gunluk = true;
            if (!lstrcmpiW(argv[i], L"--yapay")) g_yapayKabul = true;
        }
        LocalFree(argv);
    }
    g_yapayKabul = g_yapayKabul && gunluk;                  // yalnızca otomatik testte anlamlı

    HANDLE tek = CreateMutexW(nullptr, FALSE, L"Local\\FareGecis-TekKopya");
    if (!tek || GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxW(nullptr, L"FareGecis zaten çalışıyor. Tepsi simgesine bakın.", AD, MB_ICONINFORMATION);
        return 1;
    }
    while (LittleBigMouseCalisiyor()) {
        if (MessageBoxW(nullptr, L"Little Big Mouse çalışıyor. İkisi birlikte çalışırsa fare titreyebilir.\n\n"
            L"Little Big Mouse'u kendiniz kapatıp \"Yeniden Dene\"ye basın ya da FareGecis'i başlatmamak için \"İptal\"i seçin.",
            AD, MB_ICONWARNING | MB_RETRYCANCEL | MB_SETFOREGROUND) != IDRETRY) return 2;
    }

    // Pencere göstermeyen süreçler verimlilik moduna alınabilir; bu, kancayı geciktirir.
    PROCESS_POWER_THROTTLING_STATE guc = { PROCESS_POWER_THROTTLING_CURRENT_VERSION, PROCESS_POWER_THROTTLING_EXECUTION_SPEED, 0 };
    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &guc, sizeof guc);

    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    g_frekans = f.QuadPart; g_baslangic = Simdi();
    if (gunluk) {
        g_kayit = (Kayit*)VirtualAlloc(nullptr, sizeof(Kayit) * KAYIT_SINIRI, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!g_kayit) { MessageBoxW(nullptr, L"Günlük için bellek ayrılamadı.", AD, MB_ICONERROR); return 1; }
    }
    EpicYollariniOku();

    g_simge[0] = SimgeYap(0xFF1F6FEB); g_simge[1] = SimgeYap(0xFF8A8A8A);
    g_tepsiYeniden = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW wc = {};
    wc.lpfnWndProc = PencereIslemi; wc.hInstance = hi; wc.lpszClassName = L"FareGecisPencere";
    RegisterClassW(&wc);
    // WM_DISPLAYCHANGE yalnızca üst düzey pencereye gelir; bu yüzden HWND_MESSAGE kullanılmaz.
    g_pencere = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, AD, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, hi, nullptr);
    if (!g_pencere) return 1;

    if (!RegisterHotKey(g_pencere, KISAYOL_ACIL, MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_NOREPEAT, VK_F12))
        MessageBoxW(nullptr, L"Ctrl+Alt+Shift+F12 başka bir program tarafından kullanılıyor.\n"
            L"FareGecis çalışacak, ama yalnızca tepsi simgesinden kapatılabilir.", AD, MB_ICONWARNING);

    g_kancaHazir = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE is = g_kancaHazir ? CreateThread(nullptr, 0, KancaIsi, nullptr, 0, &g_kancaIsNo) : nullptr;
    if (!is) return 1;
    WaitForSingleObject(g_kancaHazir, INFINITE);

    KancayaGonder(M_KUR);
    Tepsi(NIM_ADD);
    DurumuGuncelle();
    HWINEVENTHOOK oh = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, OnPencereDegisti, 0, 0, WINEVENT_OUTOFCONTEXT);
    SetTimer(g_pencere, Z_IZLE, 500, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }

    KancayaGonder(WM_QUIT);
    WaitForSingleObject(is, 2000);
    if (oh) UnhookWinEvent(oh);
    Tepsi(NIM_DELETE);
    GunluguYaz();
    return 0;
}
