# FareGecis

**Çözünürlüğü farklı iki Windows ekranı arasında geçerken farenin ışınlanmasını önler.**

[English](README.md)

**[Windows 11 için indir](../../raw/main/download/FareGecis.exe)** · [Kullanım](#kullanım) · [Sınırlar](#sınırlar)

![Aynı fare hareketi, FareGecis olmadan ve FareGecis ile](docs/tr/demo.gif)

FareGecis, kurulumu ve ayarı olmayan tek bir küçük Windows programıdır. Fare bir ekrandan üstten %10'da çıkarsa diğer ekrana da üstten %10'da girer. Düz geri dönerseniz en fazla 1 piksel farkla başladığınız yere gelirsiniz.

Çözünürlüğü, ölçeği, yenileme hızını ve fare ayarlarını değiştirmez.

## Fare neden ışınlanıyor?

Windows ekranları piksel sayısına göre yan yana koyar. 1440 satırlık laptop ekranı ile 1080 satırlık monitör arasında, yanında ekran olmayan 360 satır kalır. Windows 11'de *Ekranlar arasında imleç hareketini kolaylaştırma* açıkken bu satırlardan çıkan fare en yakın köşeye atlar. Geri döndüğünde de o yükseklikte kalır.

![Farenin neden ışınlandığı ve yüzdeyle eşlemenin bunu nasıl çözdüğü](docs/tr/how-it-works.png)

FareGecis piksel farkına bakmaz, yüzdeye göre eşler. İlk satır her zaman ilk satıra, son satır her zaman son satıra gider.

## Neden titremiyor?

Doğru yüksekliği bulmak işin yarısıydı. Bir program fareyi önce diğer ekrana hapsedip yüksekliğini sonra düzeltirse, yanlış konum bir an görünür.

![Fareyi önce hapsetmek titreme yapar; FareGecis tek hareketle taşır](docs/tr/no-flicker.png)

FareGecis fare hareketini düşük düzeyli bir kancayla (`WH_MOUSE_LL`) dinler. Bu kanca farenin birazdan nereye gideceğini bildirir. O nokta ortak kenarı geçtiğinde program:

1. diğer ekrandaki karşılık gelen satırı hesaplar,
2. fareyi tek bir `SetCursorPos` çağrısıyla oraya taşır,
3. özgün hareketi yutar; böylece Windows yanlış konumu hiç çizmez.

## Gerçekten çalışıyor mu?

![36 gerçek fare geçişinin tam eşleşmeyle karşılaştırması](docs/tr/real-test.png)

| Kontrol | Sonuç |
|---|---|
| Gerçek fareyle geçiş | 36 geçişin 36'sı orantılı |
| Eşleme testleri | 25.243 kontrol, 0 hata |
| Tüm satırlarda en büyük gidiş-dönüş farkı | 1 piksel |
| Fare hareketi başına ortalama süre | 47.583 harekette 3,5 µs |

Bu sonuçların hepsi tek bir bilgisayardan: Windows 11, %150 ölçekli 2560×1440 laptop ekranı ve %100 ölçekli 1920×1080 monitör. Farklı düzenlerdeki sonuçlarınızı Issues bölümüne yazabilirsiniz.

## Kullanım

1. [`FareGecis.exe` dosyasını indirin](../../raw/main/download/FareGecis.exe) (157 KB, 64 bit) ya da programı kendiniz derleyin (aşağıda).
2. `FareGecis.exe` dosyasını çalıştırın. Saatin yanında iki küçük ekran simgesi çıkar.
3. Simgeye tıklayarak **Duraklat**, **Devam** veya **Çıkış** seçin.

`Ctrl+Alt+Shift+F12` programı her an kapatır.

Program dijital olarak imzalı değildir; indirilen kopyada Windows SmartScreen uyarı verebilir. 1.0.0 sürümünün SHA-256 değeri:

```
f613de2ffdb89cea2d99dfe27b68f2707743a48851cf478e6431a2c2c083f15c
```

**Windows ile başlatmak için:** `Win+R` ile `shell:startup` klasörünü açıp `FareGecis.exe` kısayolunu oraya koyun. Programı taşırsanız kısayolu yenileyin.

**Kaldırmak için:** Programdan çıkın, bu kısayolu ve programı silin. Kayıt defterine hiçbir şey yazmaz.

## Derleme

C++ iş yükü kurulu Visual Studio veya Build Tools gerekir.

```bat
derle.cmd
```

Bu komut eşleme testlerini çalıştırır ve `bin\FareGecis.exe` dosyasını oluşturur. Kod yalnızca Win32 API kullanır.

| Dosya | Görevi |
|---|---|
| `src/esleme.h` | Windows'tan bağımsız eşleme hesabı |
| `src/main.cpp` | Fare kancası, tepsi simgesi, oyun ve tam ekran algılama |
| `tests/` | Eşleme testleri ve uçtan uca otomatik test |

Programı `--log` ile başlatırsanız geçişleri çıkışta `gunluk` klasörüne yazar.

## Sınırlar

- Yan yana duran ekranlarda çalışır, üst üste duranlarda çalışmaz. Birden çok komşusu olan kenar Windows'a bırakılır.
- Riot, Steam, Epic, Xbox oyunları veya tam ekran bir uygulama öndeyken fare kancasını kaldırır. Hile koruma yazılımlarıyla uyumu **garanti değildir**; emin değilseniz oyundan önce programı kapatın.
- Bilinmeyen bir klasördeki pencereli oyunu algılamaz. Bu durumda **Duraklat**'ı kullanın.
- Yönetici olarak çalışan bir pencere öndeyken çalışmayabilir.
- Dokunmatik ekran, kalem ve yazılımın ürettiği hareketler eşlenmez.
- Little Big Mouse ile aynı anda çalıştırmayın.

## Daha fazla ayar gerekiyorsa

[Little Big Mouse](https://github.com/mgth/LittleBigMouse), ekranların fiziksel boyutuna göre eşleme yapan, çok daha fazla ayarı olan olgun bir açık kaynak programdır. FareGecis ise hiçbir şey ayarlamadan yalnızca orantılı geçiş isteyenler içindir.

## Lisans

[MIT](LICENSE)
