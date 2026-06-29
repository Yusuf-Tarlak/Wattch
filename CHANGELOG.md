# Changelog

Bu projedeki tüm önemli değişiklikler bu dosyada belgelenir.
Format [Keep a Changelog](https://keepachangelog.com/) temel alınmıştır.

## [1.8.1] - 2026-06-29

### Eklenenler
- **RAM (GB) detayı** — başlıkta yüzdenin yanında kullanılan/toplam bellek (örn. `(11.4/16 GB)`).
- **Boş disk alanı** — ağ/disk satırında sistem diskindeki boş alan (`GetDiskFreeSpaceEx`).

## [1.8.0] - 2026-06-29

### Eklenenler
- **Para birimi seçimi** — enerji maliyeti TL / USD / EUR / GBP olarak gösterilebilir
  (Ayarlar > Para birimi; `birim` anahtarı).
- **Koyu / Açık tema** — tüm arayüz tek bir renk paletinden (`Palette`) çizilir; Ayarlar'dan
  anında değiştirilir (`tema` anahtarı).

## [1.7.1] - 2026-06-29

### Değişti
- Ayarlar artık pencerenin sağ üstündeki **Ayarlar...** düğmesiyle ve **F2** kısayoluyla da
  açılabiliyor (önceden yalnızca tepsi menüsündeydi). Diyalog açılamazsa `guc_config.ini`
  editörde açılır (güvenli yedek).

## [1.7.0] - 2026-06-29

### Eklenenler
- **Ayarlar penceresi** — uygulama içi diyalog (kaynak tabanlı): eşik, eşik süresi, boşta
  süresi, TL/kWh fiyatı, ölçüm aralığı ve dil. **Tamam** ile anında uygulanır (ölçüm
  zamanlayıcısı yeniden kurulur) ve `guc_config.ini`'ye yazılır. Tepsi menüsündeki
  "Ayarlar..." ile açılır.

## [1.6.0] - 2026-06-29

### Eklenenler
- **Çok dilli arayüz (Türkçe / İngilizce)** — tüm metinler dil tablosuna taşındı;
  tepsi menüsünden anında değiştirilebilir ve seçim `guc_config.ini`'ye (`dil=tr|en`) yazılır.

## [1.5.0] - 2026-06-29

### Eklenenler
- **GPU izleme** — NVIDIA GPU kullanımı, sıcaklığı ve gücü `nvidia-smi` ile okunur.
  Sorgu arka plan iş parçacığında ve gizli pencerede (`CreateProcess` + `CREATE_NO_WINDOW`)
  yapılır; UI donmaz, konsol parlamaz. GPU yoksa satır otomatik gizlenir.

## [1.4.0] - 2026-06-29

### Eklenenler
- **Disk I/O izleme** — fiziksel diskin (PhysicalDrive0) anlık okuma/yazma hızı
  (`IOCTL_DISK_PERFORMANCE`). Ağ satırıyla birleşik gösterilir.

## [1.3.0] - 2026-06-29

### Eklenenler
- **Ayar dosyası** — `guc_config.ini`: uyarı eşiği, ölçüm aralığı, boşta süresi ve elektrik
  birim fiyatı (TL/kWh) ayarlanabilir; dosya yoksa açıklamalı varsayılan oluşturulur.
- **Uygulama bazlı CPU sıralaması** — oturum boyunca CPU'yu en çok meşgul eden ilk 5 uygulama
  (biriken CPU dakikası), sağ üstte liste.
- **Ağ trafiği** — anlık indir/yükle hızı ve günlük toplam (`GetIfTable2`).
- **Tepsi menüsü eylemleri** — "Görüntüyü Kaydet (BMP)", "Ayarları Düzenle", "Log Klasörünü Aç".
- Pencere iki sütunlu daha geniş yerleşime taşındı (1180×836).

## [1.2.0] - 2026-06-28

### Eklenenler
- **Yüksek-CPU alarmı** — CPU eşiği (`ALERT_THRESHOLD`, varsayılan %85) `ALERT_SUSTAIN` sn
  boyunca aşılınca Windows tepsi bildirimi gönderilir; son 5 aşım kaydı (saat + zirve)
  ekranda listelenir. Histerezis ile tekrar tekrar tetiklenme önlenir.
- **Günlük istatistik** — bugünün ortalama CPU yükü ve en yoğun saati (ısı haritasından).
- **Aktif/boşta süre** — oturum boyunca aktif ve boşta geçen süre (`GetLastInputInfo`).

## [1.1.0] - 2026-06-28

### Eklenenler
- **Günlük ısı haritası** — son 7 gün × 24 saat; renk koyuluğu o saatteki ortalama yükü gösterir.
- **Enerji sayacı** — gün-başı ve toplam tüketim (kWh) + tahmini maliyet (TL).
- **Sistem tepsisi (tray)** — pencere kapatılınca arka planda çalışmaya devam eder; tepsi
  ikonu anlık CPU yüküne göre renk/yükseklik değiştirir (canlı mini ikon). Sağ tık menüsü
  ile Göster/Çıkış.
- Açılışta CSV'den ısı haritası ve enerji geçmişi de geri yüklenir.

## [1.0.0] - 2026-06-28

### Eklenenler
- Native Win32 + GDI ile yazılmış, bağımlılıksız tek dosyalık C uygulaması.
- Saniyelik CPU kullanımı ölçümü (`GetSystemTimes`) ve canlı çizgi grafiği (son 2 dakika).
- Dakika ortalaması çubuk grafiği (son 60 dakika); en yüksek dakika kırmızı, %80+ dakikalar turuncu vurgulu.
- Gerçek güç (Watt) okuması: dizüstüde pil sürücüsünden `IOCTL_BATTERY_QUERY_STATUS`;
  okunamıyorsa CPU yüküne dayalı tahmin.
- "En çok yoran process" göstergesi (`GetProcessTimes` ile saniyelik delta).
- Bellek ve pil/şarj durumu göstergeleri.
- CSV günlüğü (`guc_log.csv`) ve açılışta otomatik geçmiş geri yükleme.
- Çift tamponlu (flicker'sız) çizim.
- Uygulama ikonu ve sürüm bilgisi kaynağı (`.rc`).
- Makefile, PowerShell build script'i ve GitHub Actions CI (Windows derlemesi).
