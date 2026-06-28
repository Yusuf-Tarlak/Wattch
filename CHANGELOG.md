# Changelog

Bu projedeki tüm önemli değişiklikler bu dosyada belgelenir.
Format [Keep a Changelog](https://keepachangelog.com/) temel alınmıştır.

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
