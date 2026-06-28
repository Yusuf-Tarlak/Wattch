# Güç İzleyici ⚡

> Bilgisayarın CPU/güç aktivitesini gerçek zamanlı izleyen, **bağımlılıksız** native Windows uygulaması — saf C (Win32 + GDI).
>
> *A lightweight, dependency-free Windows CPU & power activity monitor written in pure C (Win32 + GDI).*

![Build](https://img.shields.io/github/actions/workflow/status/KULLANICI_ADIN/GucIzleyici/build.yml?branch=main)
![Language](https://img.shields.io/badge/dil-C%20(C99)-blue)
![Platform](https://img.shields.io/badge/platform-Windows-0078D6)
![License](https://img.shields.io/badge/lisans-MIT-green)

![Güç İzleyici ekran görüntüsü](docs/screenshot.png)

---

## ✨ Özellikler

- **Canlı CPU grafiği** — son 2 dakikanın saniyelik CPU kullanımı, akıcı çizgi grafiği.
- **Dakika analizi** — son 60 dakikanın dakika-başı ortalaması çubuk grafiği. Bilgisayarın
  **en çok güç harcadığı dakika kırmızı**, yoğun (%80+) dakikalar **turuncu** vurgulanır.
- **Gerçek güç (Watt) ölçümü** — dizüstüde pil sürücüsünden anlık tüketim okunur
  (`IOCTL_BATTERY_QUERY_STATUS`). Okunamıyorsa CPU yüküne dayalı tahmin gösterilir.
- **En çok yoran uygulama** — o an CPU'yu en çok kullanan process'in adı ve yüzdesi.
- **Bellek & pil durumu** — anlık bellek kullanımı ve şarj/pil bilgisi.
- **Kalıcı geçmiş** — tüm veriler `guc_log.csv`'ye yazılır ve **açılışta geri yüklenir**;
  programı kapatıp açtığınızda grafik kaldığı yerden devam eder.
- **Hafif & bağımlılıksız** — yalnızca Windows API kullanır, ~90 KB tek `.exe`, ~12 MB RAM.
- **Akıcı çizim** — çift tamponlama (double buffering) ile titremesiz.

## 📏 "Güç" nasıl ölçülüyor?

Windows'ta anlık watt değeri donanıma özeldir ve genel bir API ile güvenilir okunamaz.
Bu yüzden uygulama iki yöntem kullanır:

1. **Gerçek ölçüm** — Cihazda erişilebilir bir pil varsa, pil sürücüsünden anlık deşarj/şarj
   hızı (mW) okunur ve Watt'a çevrilir. Başlıkta `(gercek olcum)` yazar.
2. **Tahmin** — Pil yoksa (masaüstü) veya sürücü değer vermiyorsa, CPU yükünden basit bir
   model ile tahmin edilir: `güç ≈ taban + CPU% × katsayı`. Başlıkta `(tahmini)` yazar.

> CPU kullanımı, sistemin harcadığı gücün iyi bir göstergesidir (proxy): yük arttıkça
> tüketim de artar.

## 🔧 Derleme

Gereksinim: **MinGW-w64** (gcc). Önerilen dağıtım: [WinLibs](https://winlibs.com/) veya MSYS2 (UCRT64).

### Yöntem 1 — PowerShell script (en kolay)
```powershell
.\build.ps1          # derler -> build\GucIzleyici.exe
.\build.ps1 -Run     # derler ve çalıştırır
```

### Yöntem 2 — Make
```bash
make            # derler
make run        # derler ve çalıştırır
make clean      # build/ klasörünü temizler
```

### Yöntem 3 — Elle (tek satır)
```bash
windres src/guc_izleyici.rc -o build/res.o
gcc src/guc_izleyici.c build/res.o -o build/GucIzleyici.exe -O2 -Wall -mwindows -lgdi32 -lsetupapi
```

> İkon/sürüm bilgisine ihtiyacınız yoksa kaynak dosyayı tek başına da derleyebilirsiniz:
> `gcc src/guc_izleyici.c -o GucIzleyici.exe -mwindows -lgdi32 -lsetupapi -O2`

## 🚀 Kullanım

`GucIzleyici.exe`'yi çalıştırın. Uygulama hemen ölçmeye başlar; pencereyi kapatınca durur.
Veriler masaüstünüzde `guc_log.csv` olarak birikir.

### CSV biçimi
```
zaman,cpu_yuzde,bellek_yuzde,guc_watt
2026-06-28 13:04:31,8.6,62.0,15.0
```
Bu dosyayı Excel/LibreOffice ile açıp geçmiş analizini kendiniz de yapabilirsiniz.

## 📁 Proje yapısı

```
GucIzleyici/
├─ src/
│  ├─ guc_izleyici.c     # tüm uygulama (tek dosya)
│  ├─ guc_izleyici.rc    # ikon + sürüm bilgisi kaynağı
│  └─ app.ico            # uygulama ikonu
├─ docs/
│  └─ screenshot.png     # önizleme
├─ .github/workflows/
│  └─ build.yml          # GitHub Actions (Windows'ta otomatik derleme)
├─ Makefile
├─ build.ps1
├─ CHANGELOG.md
└─ README.md
```

## 🧠 Nasıl çalışıyor? (teknik)

| Ölçüm | Windows API |
|---|---|
| Sistem CPU kullanımı | `GetSystemTimes` (idle/kernel/user farkı) |
| Process başına CPU | `CreateToolhelp32Snapshot` + `GetProcessTimes` (saniyelik delta) |
| Bellek kullanımı | `GlobalMemoryStatusEx` |
| Pil/şarj durumu | `GetSystemPowerStatus` |
| Gerçek güç (Watt) | `SetupDi*` + `DeviceIoControl(IOCTL_BATTERY_QUERY_STATUS)` |
| Çizim | GDI (çift tamponlu `BitBlt`) |

Veriler dairesel tamponlarda (ring buffer) tutulur: 120 saniye + 60 dakika. Her dakika
kapandığında o dakikanın ortalaması hesaplanıp dakika tamponuna eklenir.

## 🗺️ Yol haritası

- [ ] Sistem tepsisi (tray) ikonu — kapatınca arka planda çalışmaya devam etme
- [ ] Eşik aşımında Windows bildirimi (ör. CPU uzun süre %90+)
- [ ] GPU yükü / sıcaklık paneli
- [ ] Saat-başı ve gün-başı özet görünümü
- [ ] Açık/koyu tema ve ayarlanabilir örnekleme aralığı

## 📝 Lisans

[MIT](LICENSE) © 2026 Yusuf Tarlak

---

> Arayüz Türkçedir. Katkılara açıktır — PR ve issue'lar memnuniyetle karşılanır.
