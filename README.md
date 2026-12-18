# Wattch ⚡

**Türkçe** · [English](README.en.md)

> Bilgisayarın nabzını tutan, **bağımlılıksız** native Windows sistem & güç monitörü — saf C (Win32 + GDI).

[![Build](https://img.shields.io/github/actions/workflow/status/Yusuf-Tarlak/Wattch/build.yml?branch=main)](https://github.com/Yusuf-Tarlak/Wattch/actions/workflows/build.yml)
[![Sürüm](https://img.shields.io/github/v/release/Yusuf-Tarlak/Wattch?label=s%C3%BCr%C3%BCm)](https://github.com/Yusuf-Tarlak/Wattch/releases/latest)
![Language](https://img.shields.io/badge/dil-C%20(C99)-blue)
![Platform](https://img.shields.io/badge/platform-Windows-0078D6)
[![License](https://img.shields.io/badge/lisans-MIT-green)](LICENSE)

![Wattch ekran görüntüsü](docs/screenshot.png)

## ⬇️ İndir

**[Wattch.exe — son sürümü indir](https://github.com/Yusuf-Tarlak/Wattch/releases/latest)**

- Kurulum yok: tek bir `.exe` (~105 KB), indir ve çalıştır.
- 64-bit Windows 10 / 11.
- Hiçbir ek kütüphane ya da çalışma zamanı gerektirmez.

> Dosya dijital olarak imzalı olmadığı için Windows SmartScreen ilk açılışta uyarı
> gösterebilir: **Ek bilgi → Yine de çalıştır**. Emin olmak istersen kaynağı kendin de
> derleyebilirsin ([Derleme](#-derleme)).

## ✨ Özellikler

### İzleme
- **Canlı CPU grafiği** — son 2 dakikanın saniyelik CPU kullanımı.
- **Gerçek güç (Watt) ölçümü** — dizüstüde pil sürücüsünden anlık tüketim okunur
  (`IOCTL_BATTERY_QUERY_STATUS`); okunamıyorsa CPU yüküne dayalı tahmin gösterilir.
- **RAM & pil** — bellek yüzdesi ve kullanılan/toplam GB, şarj/pil durumu.
- **Ağ trafiği** — anlık indir/yükle hızı ve günlük toplam (IP Helper API).
- **Disk** — fiziksel diskin anlık okuma/yazma hızı (`IOCTL_DISK_PERFORMANCE`) ve sistem
  diskindeki boş alan.
- **GPU** — NVIDIA GPU kullanımı, sıcaklığı ve gücü (`nvidia-smi`, arka plan iş
  parçacığında; GPU yoksa otomatik gizlenir).
- **En çok yoran uygulama** — o an CPU'yu en çok kullanan process ve oturum boyunca ilk 5
  uygulama (biriken CPU dakikası).

### Analiz
- **Dakika analizi** — son 60 dakikanın ortalamaları çubuk grafikte. **En çok güç harcanan
  dakika kırmızı**, yoğun (%80+) dakikalar **turuncu** vurgulanır.
- **Günlük ısı haritası** — son 7 gün × 24 saat; "bilgisayarı en çok ne zaman zorluyorum?"
  sorusunu tek bakışta yanıtlar (mavi = düşük, kırmızı = yüksek).
- **Enerji sayacı** — günlük ve toplam tüketim (kWh) ile tahmini maliyet; para birimi
  seçilebilir (**TL / USD / EUR / GBP**).
- **Günlük istatistik** — bugünün ortalama yükü, en yoğun saati ve aktif/boşta süresi.
- **Yüksek-CPU alarmı** — eşik (varsayılan %85) belirli süre aşılınca Windows bildirimi
  gönderir ve son aşımları (saat + zirve) listeler.
- **Kalıcı geçmiş** — veriler `wattch_log.csv`'ye yazılır ve açılışta geri yüklenir;
  program kaldığı yerden devam eder.

### Arayüz
- **Sistem tepsisi** — pencereyi kapatınca tepsiye küçülüp çalışmaya devam eder. Tepsi
  ikonu anlık CPU yüküne göre **renk ve yükseklik** değiştirir (canlı mini grafik).
- **Ayarlar penceresi** — eşik, süreler, birim fiyat, para birimi, ölçüm aralığı, dil ve
  tema. Sağ üstteki **Ayarlar...** düğmesi, **F2** ya da tepsi menüsünden açılır; **Tamam**
  ile anında uygulanır (yeniden başlatma gerekmez).
- **Türkçe / İngilizce** — dil tepsi menüsünden anında değiştirilir.
- **Koyu / Açık tema** — tüm arayüz tek bir renk paletinden çizilir.
- **Ekran görüntüsü** — tepsi menüsünden pencereyi BMP olarak masaüstüne kaydeder.

### Hafif
- Yalnızca Windows API kullanır: ~105 KB tek `.exe`, ~15 MB RAM.
- Çift tamponlama (double buffering) ile titremesiz çizim.

| İngilizce arayüz | Açık tema |
|---|---|
| ![English UI](docs/screenshot_en.png) | ![Açık tema](docs/screenshot_light.png) |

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
.\build.ps1          # derler -> build\Wattch.exe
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
windres src/wattch.rc -o build/res.o
gcc src/wattch.c build/res.o -o build/Wattch.exe -O2 -Wall -mwindows -lgdi32 -lsetupapi -liphlpapi
```

> İkon/sürüm bilgisine ihtiyacınız yoksa kaynak dosyayı tek başına da derleyebilirsiniz:
> `gcc src/wattch.c -o Wattch.exe -mwindows -lgdi32 -lsetupapi -liphlpapi -O2`

## 🚀 Kullanım

`Wattch.exe`'yi çalıştırın; uygulama hemen ölçmeye başlar. Pencereyi kapatınca sistem
tepsisine küçülür ve ölçmeye devam eder. Tamamen kapatmak için tepsi ikonuna sağ tıklayıp
**Çıkış**'ı seçin. Veriler masaüstünüzde `wattch_log.csv` olarak birikir.

### CSV biçimi
```
zaman,cpu_yuzde,bellek_yuzde,guc_watt
2026-06-28 13:04:31,8.6,62.0,15.0
```
Bu dosyayı Excel/LibreOffice ile açıp geçmiş analizini kendiniz de yapabilirsiniz.

### Ayarlar (`wattch_config.ini`)
İlk çalıştırmada `.exe`'nin yanında açıklamalı bir `wattch_config.ini` oluşturulur:

```ini
[ayarlar]
esik=85          ; yüksek-CPU uyarı eşiği (%)
sure_sn=8        ; eşik üstünde kaç sn sürekli kalınca uyarı
bosta_ms=60000   ; bu kadar ms girdisizlik = boşta
tl_kwh=2.5       ; elektrik birim fiyatı (seçili para biriminde / kWh)
aralik_ms=1000   ; ölçüm aralığı (ms)
dil=tr           ; arayüz dili: tr veya en
birim=TL         ; para birimi: TL, USD, EUR, GBP
tema=koyu        ; tema: koyu veya acik
```

Bu dosyayı elle düzenleyebilir ya da tepsi ikonuna sağ tıklayıp **Ayarlar...** penceresinden değiştirebilirsiniz (değişiklikler anında uygulanır).

## 📁 Proje yapısı

```
Wattch/
├─ src/
│  ├─ wattch.c           # tüm uygulama (tek dosya)
│  ├─ wattch.rc          # ikon + sürüm bilgisi + ayarlar diyaloğu kaynağı
│  ├─ resource.h         # diyalog/kontrol kimlikleri
│  └─ app.ico            # uygulama ikonu
├─ docs/                 # ekran görüntüleri
├─ .github/workflows/
│  ├─ build.yml          # her push'ta Windows'ta otomatik derleme
│  └─ release.yml        # v* etiketi gelince Wattch.exe'yi sürüm olarak yayınlar
├─ Makefile
├─ build.ps1
├─ CHANGELOG.md
├─ README.md
└─ README.en.md
```

## 🧠 Nasıl çalışıyor? (teknik)

| Ölçüm | Windows API |
|---|---|
| Sistem CPU kullanımı | `GetSystemTimes` (idle/kernel/user farkı) |
| Process başına CPU | `CreateToolhelp32Snapshot` + `GetProcessTimes` (saniyelik delta) |
| Bellek kullanımı | `GlobalMemoryStatusEx` |
| Pil/şarj durumu | `GetSystemPowerStatus` |
| Gerçek güç (Watt) | `SetupDi*` + `DeviceIoControl(IOCTL_BATTERY_QUERY_STATUS)` |
| Sistem tepsisi / bildirim | `Shell_NotifyIcon` (`NIF_INFO`) + `CreateIconIndirect` (dinamik ikon) |
| Aktif/boşta tespiti | `GetLastInputInfo` |
| Ağ trafiği | `GetIfTable2` (IP Helper API) |
| Disk I/O | `DeviceIoControl(IOCTL_DISK_PERFORMANCE)` |
| GPU | `nvidia-smi` (gizli `CreateProcess`, arka plan thread) |
| Ayar dosyası / penceresi | `GetPrivateProfileInt/String` + `DialogBox` (kaynak diyalog) |
| Ekran görüntüsü | `BitBlt` + `GetDIBits` → BMP |
| Çizim | GDI (çift tamponlu `BitBlt`) |

Veriler dairesel tamponlarda (ring buffer) tutulur: 120 saniye + 60 dakika. Her dakika
kapandığında o dakikanın ortalaması hesaplanıp dakika tamponuna eklenir.

## 🗺️ Yol haritası

- [x] Günlük ısı haritası (gün × saat)
- [x] Enerji sayacı (kWh / TL)
- [x] Sistem tepsisi (tray) ikonu — kapatınca arka planda çalışmaya devam etme
- [x] Eşik aşımında Windows bildirimi + aşım kayıtları
- [x] Günlük istatistik & aktif/boşta süre takibi
- [x] Uygulama bazlı CPU sıralaması (oturum)
- [x] Ağ trafiği izleme (indir/yükle)
- [x] Disk I/O izleme (oku/yaz)
- [x] Ayar dosyası (`wattch_config.ini`)
- [x] Ekran görüntüsü kaydetme (tepsi menüsü)
- [x] GPU yükü / sıcaklık / güç (NVIDIA)
- [x] İngilizce/Türkçe dil seçeneği
- [x] Açık/koyu tema
- [x] Para birimi seçimi (TL/USD/EUR/GBP)
- [ ] AMD/Intel GPU desteği

## 📝 Lisans

[MIT](LICENSE) © 2026 Yusuf Tarlak

---

> Katkılara açıktır — PR ve issue'lar memnuniyetle karşılanır.
