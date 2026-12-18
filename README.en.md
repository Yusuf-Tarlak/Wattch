# Wattch ⚡

[Türkçe](README.md) · **English**

> A lightweight, **dependency-free** native Windows system & power monitor written in pure C (Win32 + GDI).

[![Build](https://img.shields.io/github/actions/workflow/status/Yusuf-Tarlak/Wattch/build.yml?branch=main)](https://github.com/Yusuf-Tarlak/Wattch/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/Yusuf-Tarlak/Wattch)](https://github.com/Yusuf-Tarlak/Wattch/releases/latest)
![Language](https://img.shields.io/badge/language-C%20(C99)-blue)
![Platform](https://img.shields.io/badge/platform-Windows-0078D6)
[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)

![Wattch screenshot](docs/screenshot_en.png)

## ⬇️ Download

**[Download the latest Wattch.exe](https://github.com/Yusuf-Tarlak/Wattch/releases/latest)**

- No installer: a single `.exe` (~105 KB). Download and run.
- 64-bit Windows 10 / 11.
- No extra libraries or runtimes required.

> The file is not digitally signed, so Windows SmartScreen may show a warning on first
> launch: **More info → Run anyway**. If you prefer, you can build it from source
> yourself ([Building](#-building)).

## ✨ Features

### Monitoring
- **Live CPU graph** — per-second CPU usage for the last 2 minutes.
- **Real power (Watt) reading** — on laptops the instantaneous draw is read from the
  battery driver (`IOCTL_BATTERY_QUERY_STATUS`); when unavailable, an estimate based on
  CPU load is shown instead.
- **RAM & battery** — memory percentage with used/total GB, charge/battery status.
- **Network traffic** — current download/upload speed and daily total (IP Helper API).
- **Disk** — live read/write speed of the physical disk (`IOCTL_DISK_PERFORMANCE`) and
  free space on the system drive.
- **GPU** — NVIDIA GPU usage, temperature and power (`nvidia-smi`, on a background
  thread; hidden automatically when there is no GPU).
- **Top process** — the process using the most CPU right now, plus the top 5 apps of
  the session (accumulated CPU minutes).

### Analysis
- **Minute analysis** — per-minute averages for the last 60 minutes as a bar chart. The
  **most power-hungry minute is red**, busy (80%+) minutes are **orange**.
- **Daily heatmap** — last 7 days × 24 hours; answers "when do I push my PC the
  hardest?" at a glance (blue = low, red = high).
- **Energy counter** — daily and total consumption (kWh) with an estimated cost;
  selectable currency (**TL / USD / EUR / GBP**).
- **Daily stats** — today's average load, busiest hour and active/idle time.
- **High-CPU alert** — sends a Windows notification when the threshold (85% by default)
  is exceeded for a set time, and lists recent alerts (time + peak).
- **Persistent history** — data is written to `wattch_log.csv` and restored on startup,
  so the app continues where it left off.

### Interface
- **System tray** — closing the window minimizes to the tray and keeps measuring. The
  tray icon changes **color and height** with the current CPU load (a live mini graph).
- **Settings dialog** — threshold, durations, unit price, currency, sampling interval,
  language and theme. Open it with the **Settings...** button, **F2** or the tray menu;
  **OK** applies immediately (no restart needed).
- **Turkish / English** — switch the language instantly from the tray menu.
- **Dark / Light theme** — the whole UI is drawn from a single color palette.
- **Screenshot** — save the window as a BMP to the Desktop from the tray menu.

### Lightweight
- Uses only the Windows API: a single ~105 KB `.exe`, ~15 MB RAM.
- Flicker-free drawing with double buffering.

| Turkish UI | Light theme |
|---|---|
| ![Turkish UI](docs/screenshot.png) | ![Light theme](docs/screenshot_light.png) |

## 📏 How is "power" measured?

On Windows, the instantaneous wattage is hardware-specific and cannot be read reliably
through a general API. Wattch therefore uses two methods:

1. **Real measurement** — if the device has an accessible battery, the current
   discharge/charge rate (mW) is read from the battery driver and converted to Watts.
   The header shows `(measured)`.
2. **Estimate** — if there is no battery (desktop) or the driver returns no value, power
   is estimated from CPU load with a simple model: `power ≈ base + CPU% × factor`.
   The header shows `(estimated)`.

> CPU usage is a good proxy for the power a system draws: as load rises, so does
> consumption.

## 🔧 Building

Requirement: **MinGW-w64** (gcc). Recommended distributions: [WinLibs](https://winlibs.com/) or MSYS2 (UCRT64).

### Option 1 — PowerShell script (easiest)
```powershell
.\build.ps1          # builds -> build\Wattch.exe
.\build.ps1 -Run     # builds and runs
```

### Option 2 — Make
```bash
make            # build
make run        # build and run
make clean      # remove build/
```

### Option 3 — By hand
```bash
windres src/wattch.rc -o build/res.o
gcc src/wattch.c build/res.o -o build/Wattch.exe -O2 -Wall -mwindows -lgdi32 -lsetupapi -liphlpapi
```

> If you don't need the icon/version info, the source file compiles on its own:
> `gcc src/wattch.c -o Wattch.exe -mwindows -lgdi32 -lsetupapi -liphlpapi -O2`

## 🚀 Usage

Run `Wattch.exe`; it starts measuring right away. Closing the window minimizes it to the
system tray, where it keeps measuring. To quit completely, right-click the tray icon and
choose **Exit**. Data accumulates in `wattch_log.csv` on your Desktop.

### CSV format
```
zaman,cpu_yuzde,bellek_yuzde,guc_watt
2026-06-28 13:04:31,8.6,62.0,15.0
```
The columns are time, CPU %, memory % and power (W). You can open the file in
Excel/LibreOffice for your own analysis.

### Settings (`wattch_config.ini`)
On first run, a commented `wattch_config.ini` is created next to the `.exe`:

```ini
[ayarlar]
esik=85          ; high-CPU alert threshold (%)
sure_sn=8        ; seconds above the threshold before alerting
bosta_ms=60000   ; ms without input = idle
tl_kwh=2.5       ; electricity unit price (in the selected currency / kWh)
aralik_ms=1000   ; sampling interval (ms)
dil=tr           ; UI language: tr or en
birim=TL         ; currency: TL, USD, EUR, GBP
tema=koyu        ; theme: koyu (dark) or acik (light)
```

You can edit this file by hand or change everything from the **Settings...** dialog
(changes apply immediately).

## 🧠 How it works

| Measurement | Windows API |
|---|---|
| System CPU usage | `GetSystemTimes` (idle/kernel/user delta) |
| Per-process CPU | `CreateToolhelp32Snapshot` + `GetProcessTimes` (per-second delta) |
| Memory usage | `GlobalMemoryStatusEx` |
| Battery/charge status | `GetSystemPowerStatus` |
| Real power (Watt) | `SetupDi*` + `DeviceIoControl(IOCTL_BATTERY_QUERY_STATUS)` |
| Tray / notifications | `Shell_NotifyIcon` (`NIF_INFO`) + `CreateIconIndirect` (dynamic icon) |
| Active/idle detection | `GetLastInputInfo` |
| Network traffic | `GetIfTable2` (IP Helper API) |
| Disk I/O | `DeviceIoControl(IOCTL_DISK_PERFORMANCE)` |
| GPU | `nvidia-smi` (hidden `CreateProcess`, background thread) |
| Settings file / dialog | `GetPrivateProfileInt/String` + `DialogBox` (resource dialog) |
| Screenshot | `BitBlt` + `GetDIBits` → BMP |
| Drawing | GDI (double-buffered `BitBlt`) |

Data is kept in ring buffers: 120 seconds + 60 minutes. When a minute ends, its average
is computed and pushed to the minute buffer.

## 🗺️ Roadmap

- [ ] AMD/Intel GPU support

See the [changelog](CHANGELOG.md) (Turkish) for what has shipped so far.

## 📝 License

[MIT](LICENSE) © 2026 Yusuf Tarlak

---

> Contributions are welcome — feel free to open an issue or a PR.
