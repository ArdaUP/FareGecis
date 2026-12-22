// Ekran geçiş hesabı. Win32'den bağımsızdır; bellek ayırmaz, beklemez.
// Dikdörtgenlerde sağ ve alt kenar hariçtir (Win32 RECT ile aynı).
#pragma once
#include <stdint.h>

namespace esleme {

struct Nokta { int x, y; };
struct Alan {
    int sol, ust, sag, alt;
    int yukseklik() const { return alt - ust; }
    bool icerir(Nokta p) const { return p.x >= sol && p.x < sag && p.y >= ust && p.y < alt; }
};

inline int Sikistir(int v, int enAz, int enCok) { return v < enAz ? enAz : (v > enCok ? enCok : v); }

// Kaynak ekrandaki satırı hedef ekranda aynı orana taşır. Piksel merkezini kullanır,
// böylece ilk satır ilk satıra, son satır son satıra gider.
inline int SatirEsle(int y, const Alan& k, const Alan& h) {
    const int64_t s = Sikistir(y, k.ust, k.alt - 1) - (int64_t)k.ust;
    return h.ust + (int)(((2 * s + 1) * h.yukseklik()) / (2 * (int64_t)k.yukseklik()));
}

constexpr int EN_COK_EKRAN = 16;

struct Duzen {
    int  adet = 0;
    Alan ekran[EN_COK_EKRAN] = {};
    int  solKomsu[EN_COK_EKRAN] = {};   // -1: yok
    int  sagKomsu[EN_COK_EKRAN] = {};
};

// Ortak dikey kenarları bulur. Bir kenarda birden çok komşu varsa oran tanımsız
// olacağı için o kenar Windows'a bırakılır.
inline void KomsulariBul(Duzen& d) {
    int solAdet[EN_COK_EKRAN] = {}, sagAdet[EN_COK_EKRAN] = {};
    for (int i = 0; i < d.adet; ++i) d.solKomsu[i] = d.sagKomsu[i] = -1;
    for (int i = 0; i < d.adet; ++i)
        for (int j = 0; j < d.adet; ++j) {
            const Alan &a = d.ekran[i], &b = d.ekran[j];   // b, a'nın solunda mı?
            if (i == j || b.sag != a.sol || b.ust >= a.alt || b.alt <= a.ust) continue;
            d.solKomsu[i] = j; ++solAdet[i];
            d.sagKomsu[j] = i; ++sagAdet[j];
        }
    for (int i = 0; i < d.adet; ++i) {
        const int j = d.solKomsu[i];
        if (j >= 0 && (solAdet[i] != 1 || sagAdet[j] != 1)) d.solKomsu[i] = -1;
        const int k = d.sagKomsu[i];
        if (k >= 0 && (sagAdet[i] != 1 || solAdet[k] != 1)) d.sagKomsu[i] = -1;
    }
}

inline int EkranBul(const Duzen& d, Nokta p) {
    for (int i = 0; i < d.adet; ++i) if (d.ekran[i].icerir(p)) return i;
    return -1;
}

inline int EnYakinEkran(const Duzen& d, Nokta p) {
    int en = -1; int64_t enMesafe = INT64_MAX;
    for (int i = 0; i < d.adet; ++i) {
        const Alan& a = d.ekran[i];
        const int64_t dx = (int64_t)p.x - Sikistir(p.x, a.sol, a.sag - 1);
        const int64_t dy = (int64_t)p.y - Sikistir(p.y, a.ust, a.alt - 1);
        const int64_t m = dx * dx + dy * dy;
        if (m < enMesafe) { enMesafe = m; en = i; }
    }
    return en;
}

enum class Karar {
    Birak,     // olaya dokunma
    Gecis,     // ortak kenardan orantılı geçiş
    KoseTut    // ekran dışı nokta yanlış ekrana yuvarlanacaktı; aynı ekranda tut
};

struct Sonuc { Karar karar; int kaynak, hedef; Nokta nokta; };

// simdi: imlecin şu anki yeri, onerilen: olayın götürmek istediği yer.
inline Sonuc GecisHesapla(const Duzen& d, Nokta simdi, Nokta onerilen) {
    const int k = EkranBul(d, simdi);
    if (k < 0) return { Karar::Birak, -1, -1, onerilen };
    const Alan& a = d.ekran[k];
    if (a.icerir(onerilen)) return { Karar::Birak, k, k, onerilen };

    int h = -1;
    if (onerilen.x < a.sol)       h = d.solKomsu[k];
    else if (onerilen.x >= a.sag) h = d.sagKomsu[k];
    if (h >= 0) {
        const Alan& b = d.ekran[h];
        return { Karar::Gecis, k, h,
                 { Sikistir(onerilen.x, b.sol, b.sag - 1), SatirEsle(onerilen.y, a, b) } };
    }
    if (EkranBul(d, onerilen) < 0 && EnYakinEkran(d, onerilen) != k)
        return { Karar::KoseTut, k, k,
                 { Sikistir(onerilen.x, a.sol, a.sag - 1), Sikistir(onerilen.y, a.ust, a.alt - 1) } };
    return { Karar::Birak, k, -1, onerilen };
}

} // namespace esleme
