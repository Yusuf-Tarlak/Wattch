# Güç İzleyici ⚡

> Bilgisayarın CPU/güç aktivitesini gerçek zamanlı izleyen, **bağımlılıksız** native Windows uygulaması — saf C (Win32 + GDI).
>
> *A lightweight, dependency-free Windows CPU & power activity monitor written in pure C (Win32 + GDI).*

![Build](https://img.shields.io/github/actions/workflow/status/KULLANICI_ADIN/GucIzleyici/build.yml?branch=main)
![Language](https://img.shields.io/badge/dil-C%20(C99)-blue)
![Platform](https://img.shields.io/badge/platform-Windows-0078D6)
![License](https://img.shields.io/badge/lisans-MIT-green)

![Güç İzleyici ekran görüntüsü](docs/screenshot.png)

> Arayüz **Türkçe ve İngilizce** — tepsi menüsünden anında değiştirilebilir.
> *The UI is available in Turkish and English (switchable from the tray menu).*
>
> ![English UI](docs/screenshot_en.png)

---

## ✨ Özellikler

- **Canlı CPU grafiği** — son 2 dakikanın saniyelik CPU kullanımı, akıcı çizgi grafiği.
- **Dakika analizi** — son 60 dakikanın dakika-başı ortalaması çubuk grafiği. Bilgisayarın
  **en çok güç harcadığı dakika kırmızı**, yoğun (%80+) dakikalar **turuncu** vurgulanır.
- **Günlük ısı haritası** — son 7 gün × 24 saat; renk koyuluğu o saatteki ortalama yükü
  gösterir (mavi = düşük, kırmızı = yüksek). "Bilgisayarı en çok ne zaman zorluyorum?"
  sorusunu tek bakışta yanıtlar.
- **Enerji sayacı** — gün-başı ve toplam tüketim (kWh) ile tahmini maliyet; para birimi
  seçilebilir (**TL / USD / EUR / GBP**).
- **Yüksek-CPU alarmı** — CPU eşiği (varsayılan %85) belirli süre aşılınca Windows tepsi
  bildirimi gönderir ve son aşım kayıtlarını (saat + zirve) ekranda listeler.
- **Günlük istatistik & aktiflik** — bugünün ortalama yükü, en yoğun saati ve oturum
  boyunca aktif/boşta süresi (`GetLastInputInfo`).
- **Uygulama sıralaması** — oturum boyunca CPU'yu en çok meşgul eden ilk 5 uygulama
  (biriken CPU dakikası).
- **Ağ trafiği** — anlık indir/yükle hızı ve günlük toplam (IP Helper API).
- **Disk I/O** — fiziksel diskin anlık okuma/yazma hızı (`IOCTL_DISK_PERFORMANCE`) ve sistem
  diskindeki boş alan.
- **RAM detayı** — yüzdenin yanında kullanılan/toplam bellek (GB).
- **GPU izleme** — NVIDIA GPU kullanımı, sıcaklığı ve gücü (`nvidia-smi`, arka plan
  iş parçacığında; GPU yoksa otomatik gizlenir).
- **Koyu / Açık tema** — Ayarlar'dan anında değiştirilir (tüm arayüz tek bir renk
  paletinden çizilir).
- **Ayarlar penceresi** — eşik, eşik süresi, boşta süresi, birim fiyat, para birimi, ölçüm
  aralığı, dil ve tema için uygulama içi diyalog. Pencerenin sağ üstündeki **Ayarlar...**
  düğmesi, **F2** kısayolu veya tepsi menüsünden açılır; **Tamam** ile anında uygulanır ve
  `guc_config.ini`'ye yazılır (yeniden başlatma gerekmez). Dosya yoksa açıklamalı varsayılan
  oluşturulur.
- **Tepsi menüsü** — ekran görüntüsünü BMP kaydet, ayarlar penceresini aç, log klasörünü aç.
- **Çok dilli (TR/EN)** — arayüz Türkçe veya İngilizce; tepsi menüsünden anında değiştirilir
  ve seçim `guc_config.ini`'ye yazılır.
- **Gerçek güç (Watt) ölçümü** — dizüstüde pil sürücüsünden anlık tüketim okunur
  (`IOCTL_BATTERY_QUERY_STATUS`). Okunamıyorsa CPU yüküne dayalı tahmin gösterilir.
- **En çok yoran uygulama** — o an CPU'yu en çok kullanan process'in adı ve yüzdesi.
- **Sistem tepsisi & arka plan** — pencereyi kapatınca tepsiye küçülüp çalışmaya devam eder.
  Tepsi ikonu anlık CPU yüküne göre **renk ve yükseklik** değiştirir (canlı mini grafik).
- **Bellek & pil durumu** — anlık bellek kullanımı ve şarj/pil bilgisi.
- **Kalıcı geçmiş** — tüm veriler `guc_log.csv`'ye yazılır ve **açılışta geri yüklenir**
  (grafikler + ısı haritası + enerji); program kaldığı yerden devam eder.
- **Hafif & bağımlılıksız** — yalnızca Windows API kullanır, ~100 KB tek `.exe`, ~15 MB RAM.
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
gcc src/guc_izleyici.c build/res.o -o build/GucIzleyici.exe -O2 -Wall -mwindows -lgdi32 -lsetupapi -liphlpapi
```

> İkon/sürüm bilgisine ihtiyacınız yoksa kaynak dosyayı tek başına da derleyebilirsiniz:
> `gcc src/guc_izleyici.c -o GucIzleyici.exe -mwindows -lgdi32 -lsetupapi -liphlpapi -O2`

## 🚀 Kullanım

`GucIzleyici.exe`'yi çalıştırın. Uygulama hemen ölçmeye başlar; pencereyi kapatınca durur.
Veriler masaüstünüzde `guc_log.csv` olarak birikir.

### CSV biçimi
```
zaman,cpu_yuzde,bellek_yuzde,guc_watt
2026-06-28 13:04:31,8.6,62.0,15.0
```
Bu dosyayı Excel/LibreOffice ile açıp geçmiş analizini kendiniz de yapabilirsiniz.

### Ayarlar (`guc_config.ini`)
İlk çalıştırmada `.exe`'nin yanında açıklamalı bir `guc_config.ini` oluşturulur:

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

Açık tema:

![Açık tema](docs/screenshot_light.png)

Bu dosyayı elle düzenleyebilir ya da tepsi ikonuna sağ tıklayıp **Ayarlar...** penceresinden değiştirebilirsiniz (değişiklikler anında uygulanır).

## 📁 Proje yapısı

```
GucIzleyici/
├─ src/
│  ├─ guc_izleyici.c     # tüm uygulama (tek dosya)
│  ├─ guc_izleyici.rc    # ikon + sürüm bilgisi + ayarlar diyaloğu kaynağı
│  ├─ resource.h         # diyalog/kontrol kimlikleri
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
- [x] Ayar dosyası (`guc_config.ini`)
- [x] Ekran görüntüsü kaydetme (tepsi menüsü)
- [x] GPU yükü / sıcaklık / güç (NVIDIA)
- [x] İngilizce/Türkçe dil seçeneği
- [x] Açık/koyu tema
- [x] Para birimi seçimi (TL/USD/EUR/GBP)
- [ ] AMD/Intel GPU desteği

## 📝 Lisans

[MIT](LICENSE) © 2026 Yusuf Tarlak

---

> Arayüz Türkçedir. Katkılara açıktır — PR ve issue'lar memnuniyetle karşılanır.
