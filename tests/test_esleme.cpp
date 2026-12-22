#include "../src/esleme.h"
#include <stdio.h>
#include <stdlib.h>
#include <initializer_list>

using namespace esleme;

static int g_hata = 0, g_kontrol = 0;
#define KONTROL(kosul, ...) do { ++g_kontrol; if (!(kosul)) { ++g_hata; \
    printf("HATA satir %d: %s  ", __LINE__, #kosul); printf(__VA_ARGS__); printf("\n"); } } while (0)

static Duzen Kur(const Alan* a, int n) {
    Duzen d; d.adet = n;
    for (int i = 0; i < n; ++i) d.ekran[i] = a[i];
    KomsulariBul(d);
    return d;
}

static int OranSatiri(const Alan& a, int yuzde) { return a.ust + (a.yukseklik() - 1) * yuzde / 100; }

static void OranTesti(const Alan& a, const Alan& b, const char* ad) {
    for (int yuzde : { 0, 10, 50, 90, 100 }) {
        const int y = OranSatiri(a, yuzde), g = SatirEsle(y, a, b), beklenen = OranSatiri(b, yuzde);
        const int geri = SatirEsle(g, b, a);
        KONTROL(abs(g - beklenen) <= 1, "%s %%%d: %d -> %d, beklenen %d", ad, yuzde, y, g, beklenen);
        KONTROL(abs(geri - y) <= 1, "%s %%%d donus: %d -> %d -> %d", ad, yuzde, y, g, geri);
        printf("  %-18s %%%-3d  %5d -> %5d -> %5d\n", ad, yuzde, y, g, geri);
    }
    KONTROL(SatirEsle(a.ust, a, b) == b.ust, "%s ilk satir", ad);
    KONTROL(SatirEsle(a.alt - 1, a, b) == b.alt - 1, "%s son satir", ad);
}

static int GidisDonus(const Duzen& d, int k, int h) {
    const Alan &a = d.ekran[k], &b = d.ekran[h];
    const bool sola = d.solKomsu[k] == h;
    int enBuyuk = 0, onceki = b.ust;
    for (int y = a.ust; y < a.alt; ++y) {
        const Nokta s = { sola ? a.sol + 3 : a.sag - 4, y };
        const int dx = sola ? -9 : 9;
        const Sonuc g = GecisHesapla(d, s, { s.x + dx, y });
        KONTROL(g.karar == Karar::Gecis && g.hedef == h && b.icerir(g.nokta), "gidis y=%d", y);
        KONTROL(g.nokta.y >= onceki, "sira bozuldu y=%d", y);
        onceki = g.nokta.y;
        Nokta geri = { g.nokta.x - dx, g.nokta.y };
        const Sonuc r = GecisHesapla(d, g.nokta, geri);
        KONTROL(r.karar == Karar::Gecis && r.hedef == k, "donus y=%d", y);
        KONTROL(r.nokta.x == s.x, "x kaydi y=%d: %d != %d", y, r.nokta.x, s.x);
        const int fark = abs(r.nokta.y - y);
        if (fark > enBuyuk) enBuyuk = fark;
        // Art arda gidip gelmek kaymayı büyütmemeli.
        int t = y;
        for (int i = 0; i < 20; ++i) t = SatirEsle(SatirEsle(t, a, b), b, a);
        KONTROL(abs(t - y) <= 1, "20 turda kayma y=%d -> %d", y, t);
    }
    KONTROL(enBuyuk <= 1, "en buyuk fark %d", enBuyuk);
    return enBuyuk;
}

int main() {
    const Alan ekranlar[] = { { 0, 0, 2560, 1440 }, { -1920, 174, 0, 1254 } };
    const Duzen d = Kur(ekranlar, 2);
    const Alan &L = ekranlar[0], &H = ekranlar[1];

    KONTROL(d.solKomsu[0] == 1 && d.sagKomsu[1] == 0, "komsuluk");
    KONTROL(d.sagKomsu[0] == -1 && d.solKomsu[1] == -1, "dis kenarlar");

    puts("Oranlar:");
    OranTesti(L, H, "laptop->harici");
    OranTesti(H, L, "harici->laptop");
    printf("Tum satirlar, laptop'tan cikis: en buyuk fark %d px\n", GidisDonus(d, 0, 1));
    printf("Tum satirlar, harici'den cikis: en buyuk fark %d px\n", GidisDonus(d, 1, 0));

    // Hızlı ve çapraz: çıkış satırı ekran dışına taşsa da köşeye oturur.
    Sonuc s = GecisHesapla(d, { 5, 5 }, { -400, -300 });
    KONTROL(s.karar == Karar::Gecis && s.nokta.x == -400 && s.nokta.y == 174, "sol ust capraz");
    s = GecisHesapla(d, { 5, 1430 }, { -9000, 5000 });
    KONTROL(s.karar == Karar::Gecis && s.nokta.x == -1920 && s.nokta.y == 1253, "sol alt asiri hizli");
    s = GecisHesapla(d, { -5, 180 }, { 200, 100 });
    KONTROL(s.karar == Karar::Gecis && s.nokta.x == 200 && s.nokta.y == 0, "harici sag ust capraz");

    // Ekran içi hareket ve dış kenarlar Windows'a kalır.
    KONTROL(GecisHesapla(d, { 5, 5 }, { 0, 0 }).karar == Karar::Birak, "ic hareket");
    KONTROL(GecisHesapla(d, { 2550, 500 }, { 2570, 500 }).karar == Karar::Birak, "sag dis kenar");
    KONTROL(GecisHesapla(d, { -1900, 500 }, { -1950, 500 }).karar == Karar::Birak, "sol dis kenar");
    KONTROL(GecisHesapla(d, { 100, 5 }, { 100, -9 }).karar == Karar::Birak, "ust dis kenar");
    KONTROL(GecisHesapla(d, { -9999, 0 }, { 5, 5 }).karar == Karar::Birak, "bilinmeyen yer");

    // Haricinin üstünden çıkan nokta laptopa daha yakın: laptopa sıçramamalı.
    s = GecisHesapla(d, { -10, 180 }, { -3, 100 });
    KONTROL(s.karar == Karar::KoseTut && s.nokta.x == -3 && s.nokta.y == 174, "ust kose");
    s = GecisHesapla(d, { -10, 1250 }, { -3, 1400 });
    KONTROL(s.karar == Karar::KoseTut && s.nokta.x == -3 && s.nokta.y == 1253, "alt kose");

    // Ekranların yeri değişse de aynı kurallar geçerli.
    const Alan ters[] = { { 0, 0, 2560, 1440 }, { 2560, -300, 4480, 780 } };
    const Duzen dt = Kur(ters, 2);
    KONTROL(dt.sagKomsu[0] == 1 && dt.solKomsu[1] == 0, "ters duzen");
    GidisDonus(dt, 0, 1); GidisDonus(dt, 1, 0);

    const Alan uclu[] = { { 0, 0, 2560, 1440 }, { -1920, -400, 0, 680 }, { -1920, 680, 0, 1760 } };
    const Duzen du = Kur(uclu, 3);
    KONTROL(du.solKomsu[0] == -1 && du.sagKomsu[1] == -1 && du.sagKomsu[2] == -1, "belirsiz kenar");

    const Alan tek[] = { { 0, 0, 2560, 1440 } };
    const Duzen d1 = Kur(tek, 1);
    KONTROL(GecisHesapla(d1, { 5, 5 }, { -5, 5 }).karar == Karar::Birak, "tek ekran");

    printf("\n%d kontrol, %d hata\n", g_kontrol, g_hata);
    return g_hata ? 1 : 0;
}
