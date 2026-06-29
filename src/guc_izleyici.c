/*
 * Guc Izleyici (Power/Activity Monitor) - v2
 * ------------------------------------------
 * Bilgisayarin zaman icindeki "guc/aktivite" yukunu gosteren native Win32 uygulamasi.
 *
 * Ozellikler:
 *  - Her saniye CPU kullanimi, bellek ve pil durumu olculur.
 *  - GERCEK GUC (watt): dizustuyse pil surucusunden anlik tuketim okunur
 *    (IOCTL_BATTERY_QUERY_STATUS). Okunamiyorsa CPU yukune dayali tahmin gosterilir.
 *  - ENERJI SAYACI: gun-basi ve toplam tuketim (kWh) + tahmini maliyet (TL).
 *  - EN COK YORAN PROCESS: o an CPU'yu en cok kullanan programin adi + yuzdesi.
 *  - Canli CPU cizgi grafigi (son ~2 dakika).
 *  - Dakika ortalamasi cubuk grafigi (son 60 dakika); en yuksek dakika kirmizi.
 *  - GUNLUK ISI HARITASI: son 7 gun x 24 saat; renk koyulugu = ortalama yuk.
 *  - SISTEM TEPSISI: pencere kapatilinca arka planda calismaya devam eder; tepsi
 *    ikonu anlik CPU yukune gore renk/yukseklik degistirir (canli mini ikon).
 *  - Tum saniyelik veri masaustundeki guc_log.csv'ye yazilir VE acilista bu dosyadan
 *    gecmis (grafikler + isi haritasi + enerji) geri yuklenir.
 *
 * Derleme:
 *   windres src/guc_izleyici.rc -o build/res.o
 *   gcc src/guc_izleyici.c build/res.o -o build/GucIzleyici.exe -O2 -Wall -mwindows -lgdi32 -lsetupapi
 */

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600   /* Vista+ : GetIfTable2 vb. icin */
#endif
#ifndef WINVER
#define WINVER 0x0600
#endif

#include <winsock2.h>         /* iphlpapi'den once gelmeli */
#include <ws2ipdef.h>
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <winioctl.h>
#include <iphlpapi.h>
#include <tlhelp32.h>
#include <setupapi.h>
#include <batclass.h>
#include <devguid.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "resource.h"

#define SEC_HISTORY   120   /* canli grafik: son 120 saniye */
#define MIN_HISTORY    60   /* dakika grafigi: son 60 dakika */
#define HEAT_DAYS       7   /* isi haritasi: son 7 gun       */
#define MAX_PROC     4096
#define ID_TIMER        1
#define ALERT_HYSTER  15.0   /* episodu kapatma histerezisi (%)   */
#define APP_MAX       256    /* uygulama siralamasi tablo boyutu  */

/* Ayarlar - guc_config.ini'den yuklenir (asagida varsayilanlar). */
static double g_cfgThreshold  = 85.0;
static int    g_cfgSustain    = 8;
static int    g_cfgIdleMs     = 60000;
static double g_cfgPrice      = 2.5;
static int    g_cfgIntervalMs = 1000;
static int    g_lang          = 0;     /* 0 = Turkce, 1 = English */

/* ---- Dil tablosu (TR, EN) ---- */
enum {
    S_CPUMEM, S_WATT, S_WATT_REAL, S_WATT_EST, S_GPU, S_TOPPROC, S_ENERGY,
    S_STATS, S_STATS_NOAVG, S_DUR_HM, S_DUR_M, S_ALERT_NONE, S_ALERT_PREFIX,
    S_ALERT_ITEM, S_NETDISK, S_APPS_TITLE, S_APPS_NONE, S_APP_ROW, S_LIVE,
    S_MIN, S_PEAK, S_HEAT, S_HEAT_NONE, S_FOOTER, S_PWR_AC, S_PWR_DC, S_PWR_UNK,
    S_PWR_BAT, S_PWR_NOBAT, S_M_SHOW, S_M_SNAP, S_M_CONFIG, S_M_LOGDIR, S_M_LANG,
    S_M_EXIT, S_NOTIF_HI_T, S_NOTIF_HI_B, S_NOTIF_SNAP, S_NOTIF_TITLE,
    S_SET_TITLE, S_SET_THRESH, S_SET_SUSTAIN, S_SET_IDLE, S_SET_PRICE,
    S_SET_INTERVAL, S_SET_LANG, S_BTN_OK, S_BTN_CANCEL,
    S_SET_CURRENCY, S_SET_THEME, S_THEME_DARK, S_THEME_LIGHT, S_COUNT
};
static const char *STR[S_COUNT][2] = {
    /* S_CPUMEM     */ { "CPU: %%%.0f     Bellek: %%%.0f (%.1f/%.0f GB)",
                         "CPU: %.0f%%     RAM: %.0f%% (%.1f/%.0f GB)" },
    /* S_WATT       */ { "Anlik guc: %.1f W  (%s)%s", "Power draw: %.1f W  (%s)%s" },
    /* S_WATT_REAL  */ { "gercek olcum", "measured" },
    /* S_WATT_EST   */ { "tahmini", "estimated" },
    /* S_GPU        */ { "      GPU: %%%.0f  %.0f C  %.0f W", "      GPU: %.0f%%  %.0f C  %.0f W" },
    /* S_TOPPROC    */ { "En cok yoran: %s  (%%%.0f)", "Top process: %s  (%.0f%%)" },
    /* S_ENERGY     */ { "Bugun: %.2f kWh (~%.2f %s)    Toplam: %.2f kWh",
                         "Today: %.2f kWh (~%.2f %s)    Total: %.2f kWh" },
    /* S_STATS      */ { "Bugun ort: %%%.0f   En yogun: %02d:00 (%%%.0f)   Aktif: %s / Bosta: %s (oturum)",
                         "Today avg: %.0f%%   Busiest: %02d:00 (%.0f%%)   Active: %s / Idle: %s (session)" },
    /* S_STATS_NOAVG*/ { "Aktif: %s / Bosta: %s (oturum)", "Active: %s / Idle: %s (session)" },
    /* S_DUR_HM     */ { "%dsa %ddk", "%dh %dm" },
    /* S_DUR_M      */ { "%ddk", "%dm" },
    /* S_ALERT_NONE */ { "Uyari yok  (esik %%%.0f, %d sn surekli)",
                         "No alerts  (threshold %.0f%%, %d s sustained)" },
    /* S_ALERT_PREFIX*/{ "Uyarilar: ", "Alerts: " },
    /* S_ALERT_ITEM */ { "%s(%%%.0f)  ", "%s(%.0f%%)  " },
    /* S_NETDISK    */ { "Ag  in: %s  out: %s  (bugun %s/%s)      Disk  oku: %s  yaz: %s  bos: %.0f GB",
                         "Net  in: %s  out: %s  (today %s/%s)      Disk  read: %s  write: %s  free: %.0f GB" },
    /* S_APPS_TITLE */ { "En cok yoran uygulamalar (oturum):", "Top apps by CPU (session):" },
    /* S_APPS_NONE  */ { "(henuz veri yok)", "(no data yet)" },
    /* S_APP_ROW    */ { "%d.  %-22.22s  %6.1f dk", "%d.  %-22.22s  %6.1f min" },
    /* S_LIVE       */ { "Canli CPU kullanimi (son 2 dakika)", "Live CPU usage (last 2 minutes)" },
    /* S_MIN        */ { "Dakika ortalamasi (son 60 dakika) - en yuksek dakika kirmizi",
                         "Per-minute average (last 60 min) - peak minute in red" },
    /* S_PEAK       */ { "ZIRVE %s  (%%%.0f)", "PEAK %s  (%.0f%%)" },
    /* S_HEAT       */ { "Gunluk isi haritasi (son 7 gun x 24 saat) - koyu=dusuk, kirmizi=yuksek",
                         "Daily heatmap (7 days x 24h) - dark=low, red=high" },
    /* S_HEAT_NONE  */ { "(henuz veri yok)", "(no data yet)" },
    /* S_FOOTER     */ { "Pencereyi kapatinca tepsiye kuculuyor. Tepsi sag tik: Goruntuyu Kaydet / Ayarlar / Log / Cikis.",
                         "Closing minimizes to tray. Tray right-click: Save Image / Settings / Log / Exit." },
    /* S_PWR_AC     */ { "Sarjda (AC)", "Charging (AC)" },
    /* S_PWR_DC     */ { "Pilde (DC)", "On battery (DC)" },
    /* S_PWR_UNK    */ { "Bilinmiyor", "Unknown" },
    /* S_PWR_BAT    */ { "Guc: %s  |  Pil: %%%d", "Power: %s  |  Battery: %d%%" },
    /* S_PWR_NOBAT  */ { "Guc: %s  |  Pil: yok/masaustu", "Power: %s  |  Battery: none/desktop" },
    /* S_M_SHOW     */ { "Goster", "Show" },
    /* S_M_SNAP     */ { "Goruntuyu Kaydet (BMP)", "Save Image (BMP)" },
    /* S_M_CONFIG   */ { "Ayarlar...", "Settings..." },
    /* S_M_LOGDIR   */ { "Log Klasorunu Ac", "Open Log Folder" },
    /* S_M_LANG     */ { "Dil: English", "Language: Turkce" },
    /* S_M_EXIT     */ { "Cikis", "Exit" },
    /* S_NOTIF_HI_T */ { "Guc Izleyici - Yuksek CPU", "Power Monitor - High CPU" },
    /* S_NOTIF_HI_B */ { "CPU %d sn boyunca %%%.0f uzerinde.", "CPU above the limit for %d s (now %.0f%%)." },
    /* S_NOTIF_SNAP */ { "Goruntu masaustune kaydedildi.", "Image saved to Desktop." },
    /* S_NOTIF_TITLE*/ { "Guc Izleyici", "Power Monitor" },
    /* S_SET_TITLE  */ { "Ayarlar", "Settings" },
    /* S_SET_THRESH */ { "Uyari esigi (%):", "Alert threshold (%):" },
    /* S_SET_SUSTAIN*/ { "Esik suresi (sn):", "Sustain time (s):" },
    /* S_SET_IDLE   */ { "Bosta esigi (ms):", "Idle threshold (ms):" },
    /* S_SET_PRICE  */ { "Birim fiyat (TL/kWh):", "Unit price (TL/kWh):" },
    /* S_SET_INTERVAL*/{ "Olcum araligi (ms):", "Sample interval (ms):" },
    /* S_SET_LANG   */ { "Dil:", "Language:" },
    /* S_BTN_OK     */ { "Tamam", "OK" },
    /* S_BTN_CANCEL */ { "Iptal", "Cancel" },
    /* S_SET_CURRENCY*/{ "Para birimi:", "Currency:" },
    /* S_SET_THEME  */ { "Tema:", "Theme:" },
    /* S_THEME_DARK */ { "Koyu", "Dark" },
    /* S_THEME_LIGHT*/ { "Acik", "Light" },
};
#define L(id) (STR[id][g_lang])

/* ---- Para birimi ---- */
static const char *CURRENCIES[] = { "TL", "USD", "EUR", "GBP" };
#define CUR_COUNT 4
static char g_cfgCurrency[8] = "TL";

/* ---- Tema ---- */
static int g_cfgTheme = 0;   /* 0 = koyu, 1 = acik */

typedef struct {
    COLORREF bg, title, tPwr, tWatt, tTop, tEnergy, tStats, alertOn, alertOff,
             tNet, lbTitle, lbRow, panelLabel, footer, grid, frame, axis,
             liveLine, barNormal, barHigh, barPeak, peakLabel, heatEmpty,
             weekday, btnBg, btnBorder, btnText;
} Palette;
static const Palette PAL_DARK = {
    RGB(22,28,38),  RGB(230,235,245), RGB(150,200,160), RGB(240,210,120),
    RGB(210,180,230), RGB(120,210,200), RGB(180,205,225), RGB(240,120,120),
    RGB(120,130,145), RGB(160,200,210), RGB(170,195,215), RGB(205,200,220),
    RGB(120,190,230), RGB(110,120,135), RGB(45,55,70),   RGB(80,95,115),
    RGB(140,150,165), RGB(80,200,255), RGB(70,130,200),  RGB(230,150,60),
    RGB(240,70,70),   RGB(240,120,120), RGB(35,42,54),   RGB(150,160,175),
    RGB(45,55,70),    RGB(90,105,125),  RGB(205,215,230)
};
static const Palette PAL_LIGHT = {
    RGB(245,247,250), RGB(20,28,40),   RGB(40,130,70),   RGB(170,120,20),
    RGB(130,80,160),  RGB(20,140,130), RGB(60,90,120),   RGB(200,40,40),
    RGB(130,135,145), RGB(40,120,140), RGB(50,90,130),   RGB(90,75,120),
    RGB(40,110,170),  RGB(130,135,145),RGB(215,222,230), RGB(170,180,195),
    RGB(110,120,135), RGB(20,140,200), RGB(80,140,210),  RGB(210,140,40),
    RGB(210,50,50),   RGB(200,60,60),  RGB(225,230,236), RGB(90,100,115),
    RGB(225,230,238), RGB(170,180,195),RGB(40,60,90)
};
static const Palette *P = &PAL_DARK;

/* Tepsi (tray) mesaj/komut kimlikleri */
#define WM_TRAYICON    (WM_APP + 1)
#define ID_TRAY_SHOW   1001
#define ID_TRAY_EXIT   1002
#define ID_TRAY_CONFIG 1003
#define ID_TRAY_LOGDIR 1004
#define ID_TRAY_SNAP   1005
#define ID_TRAY_LANG   1006

/* ---- Saniyelik (canli) gecmis: dairesel tampon ---- */
static double  g_sec[SEC_HISTORY];
static int     g_secCount = 0, g_secHead = 0;

/* ---- Dakikalik gecmis ---- */
static double  g_min[MIN_HISTORY];
static time_t  g_minTime[MIN_HISTORY];
static int     g_minCount = 0, g_minHead = 0;

/* ---- Mevcut dakika birikimi ---- */
static double  g_curMinSum = 0.0;
static int     g_curMinN   = 0;
static int     g_curMinIdx = -1;

/* ---- Gunluk isi haritasi (kronolojik liste; en eski -> en yeni) ---- */
typedef struct { int dayKey; time_t dayTime; double sum[24]; int cnt[24]; } HeatDay;
static HeatDay g_heat[HEAT_DAYS];
static int     g_heatN = 0;

/* ---- Enerji sayaci ---- */
static double  g_energyTodayWh = 0.0;
static double  g_energyTotalWh = 0.0;
static int     g_energyDay = -1;

/* ---- Uyari / aktiflik ---- */
typedef struct { time_t when; double peak; } Alert;
static Alert   g_alerts[5];
static int     g_alertN = 0;             /* kayitli uyari (en yeni sonda) */
static int     g_overSecs = 0, g_alerting = 0;
static double  g_episodePeak = 0.0;
static double  g_activeSecs = 0.0, g_idleSecs = 0.0;   /* bu oturum */

/* ---- Uygulama bazli CPU siralamasi (oturum/gun) ---- */
typedef struct { char name[64]; double cpuSec; } AppAccum;
static AppAccum g_apps[APP_MAX];
static int      g_appsN = 0;

/* ---- Ag trafigi ---- */
static ULONGLONG g_prevNetIn = 0, g_prevNetOut = 0;
static int       g_haveNet = 0;
static double    g_netDown = 0, g_netUp = 0;           /* bayt/sn (anlik) */
static double    g_netDownToday = 0, g_netUpToday = 0; /* bayt (bugun)    */

/* ---- Bellek (GB) ---- */
static double    g_memUsedGB = 0, g_memTotalGB = 0;

/* ---- Disk I/O (PhysicalDrive0) ---- */
static ULONGLONG g_prevDiskR = 0, g_prevDiskW = 0;
static int       g_haveDisk = 0;
static double    g_diskR = 0, g_diskW = 0;             /* bayt/sn (anlik) */
static double    g_diskFreeGB = 0;                     /* sistem diskinde bos alan */

/* ---- GPU (nvidia-smi, arka plan thread) ---- */
static CRITICAL_SECTION g_gpuLock;
static double  g_gpuUtil = 0, g_gpuTemp = 0, g_gpuPower = 0;
static int     g_gpuOk = 0;
static volatile int g_gpuRun = 0;
static HANDLE  g_gpuThread = NULL;

/* ---- Yollar (tepsi menusu icin) ---- */
static char g_iniPath[MAX_PATH]  = "";
static char g_deskPath[MAX_PATH] = "";
static HINSTANCE g_hInst = NULL;
static RECT g_btnSettings = { 0, 0, 0, 0 };   /* penceredeki "Ayarlar" dugmesi alani */

/* ---- Anlik durum ---- */
static double  g_cpuNow = 0.0, g_memNow = 0.0;
static double  g_wattNow = 0.0;
static int     g_wattReal = 0;                 /* 1 = gercek olcum, 0 = tahmini */
static char    g_powLine[160] = "Pil durumu okunuyor...";
static char    g_topProc[MAX_PATH] = "-";
static double  g_topProcPct = 0.0;

/* ---- CPU olcumu icin onceki degerler ---- */
static ULONGLONG g_prevIdle = 0, g_prevKernel = 0, g_prevUser = 0;
static int       g_havePrev = 0;

/* ---- process olcumu icin onceki anlik degerler ---- */
typedef struct { DWORD pid; ULONGLONG t; } ProcTime;
static ProcTime  g_prevProc[MAX_PROC];
static int       g_prevProcN = 0;
static ULONGLONG g_lastTick = 0;
static int       g_ncpu = 1;

/* ---- Tepsi durumu ---- */
static NOTIFYICONDATA g_nid;
static HICON          g_trayIcon = NULL;
static int            g_inTray   = 0;

static FILE     *g_log = NULL;

static ULONGLONG ft2ull(FILETIME ft) {
    ULARGE_INTEGER u; u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
    return u.QuadPart;
}

/* Yerel takvime gore benzersiz gun anahtari. */
static int dayKeyOf(time_t t) {
    struct tm *tm = localtime(&t);
    return tm->tm_year * 366 + tm->tm_yday;
}

/* ---------------- Olcum fonksiyonlari ---------------- */

static double sampleCpu(void) {
    FILETIME idle, kernel, user;
    if (!GetSystemTimes(&idle, &kernel, &user)) return 0.0;
    ULONGLONG i = ft2ull(idle), k = ft2ull(kernel), u = ft2ull(user);
    if (!g_havePrev) {
        g_prevIdle = i; g_prevKernel = k; g_prevUser = u; g_havePrev = 1;
        return 0.0;
    }
    ULONGLONG dIdle = i - g_prevIdle, dKern = k - g_prevKernel, dUser = u - g_prevUser;
    g_prevIdle = i; g_prevKernel = k; g_prevUser = u;
    ULONGLONG total = dKern + dUser;
    if (total == 0) return 0.0;
    double pct = (double)(total - dIdle) * 100.0 / (double)total;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    return pct;
}

static double sampleMem(void) {
    MEMORYSTATUSEX ms; ms.dwLength = sizeof(ms);
    if (!GlobalMemoryStatusEx(&ms)) return 0.0;
    g_memTotalGB = ms.ullTotalPhys / 1073741824.0;
    g_memUsedGB  = (ms.ullTotalPhys - ms.ullAvailPhys) / 1073741824.0;
    return (double)ms.dwMemoryLoad;
}

/* Tum (loopback haric, acik) arayuzlerin toplam ag trafigini olc. */
static void sampleNet(double elapsed) {
    PMIB_IF_TABLE2 t = NULL;
    if (GetIfTable2(&t) != NO_ERROR || !t) return;
    ULONGLONG in = 0, out = 0;
    for (ULONG i = 0; i < t->NumEntries; i++) {
        MIB_IF_ROW2 *r = &t->Table[i];
        if (r->Type == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        if (r->OperStatus != IfOperStatusUp) continue;
        in  += r->InOctets;
        out += r->OutOctets;
    }
    FreeMibTable(t);

    if (g_haveNet && elapsed > 0) {
        double di  = (in  >= g_prevNetIn)  ? (double)(in  - g_prevNetIn)  : 0;
        double dou = (out >= g_prevNetOut) ? (double)(out - g_prevNetOut) : 0;
        g_netDown = di / elapsed;
        g_netUp   = dou / elapsed;
        g_netDownToday += di;
        g_netUpToday   += dou;
    }
    g_prevNetIn = in; g_prevNetOut = out; g_haveNet = 1;
}

/* Fiziksel diskin (PhysicalDrive0) anlik okuma/yazma hizini olc. */
static void sampleDisk(double elapsed) {
    HANDLE h = CreateFile("\\\\.\\PhysicalDrive0", 0,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                          OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    DISK_PERFORMANCE dp; DWORD br = 0;
    if (DeviceIoControl(h, IOCTL_DISK_PERFORMANCE, NULL, 0, &dp, sizeof(dp), &br, NULL)) {
        ULONGLONG r = (ULONGLONG)dp.BytesRead.QuadPart;
        ULONGLONG w = (ULONGLONG)dp.BytesWritten.QuadPart;
        if (g_haveDisk && elapsed > 0) {
            double dr = (r >= g_prevDiskR) ? (double)(r - g_prevDiskR) : 0;
            double dw = (w >= g_prevDiskW) ? (double)(w - g_prevDiskW) : 0;
            g_diskR = dr / elapsed;
            g_diskW = dw / elapsed;
        }
        g_prevDiskR = r; g_prevDiskW = w; g_haveDisk = 1;
    }
    CloseHandle(h);

    ULARGE_INTEGER freeAvail;
    if (GetDiskFreeSpaceEx(NULL, &freeAvail, NULL, NULL))
        g_diskFreeGB = (double)freeAvail.QuadPart / 1073741824.0;
}

/* Bayt/sn -> insan-okur ("1.2 MB/s"). */
static void fmtRate(double bps, char *out, int n) {
    if (bps >= 1048576.0)   snprintf(out, n, "%.1f MB/s", bps / 1048576.0);
    else if (bps >= 1024.0) snprintf(out, n, "%.0f KB/s", bps / 1024.0);
    else                    snprintf(out, n, "%.0f B/s", bps);
}

/* Bayt -> insan-okur ("1.2 GB"). */
static void fmtBytes(double b, char *out, int n) {
    if (b >= 1073741824.0)  snprintf(out, n, "%.2f GB", b / 1073741824.0);
    else if (b >= 1048576.0) snprintf(out, n, "%.1f MB", b / 1048576.0);
    else                     snprintf(out, n, "%.0f KB", b / 1024.0);
}

/* Bir komutu gizli pencerede calistir, stdout'u out'a al. Basari: 1. */
static int runCapture(const char *cmd, char *out, int n) {
    SECURITY_ATTRIBUTES sa; memset(&sa, 0, sizeof(sa));
    sa.nLength = sizeof(sa); sa.bInheritHandle = TRUE;
    HANDLE rd = NULL, wr = NULL;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return 0;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFO si; memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = wr; si.hStdError = wr;
    PROCESS_INFORMATION pi; memset(&pi, 0, sizeof(pi));

    char cmdline[256];
    snprintf(cmdline, sizeof(cmdline), "%s", cmd);
    BOOL ok = CreateProcess(NULL, cmdline, NULL, NULL, TRUE,
                            CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    CloseHandle(wr);
    if (!ok) { CloseHandle(rd); return 0; }

    int total = 0; DWORD br = 0; char buf[128];
    while (ReadFile(rd, buf, sizeof(buf) - 1, &br, NULL) && br > 0)
        if (total + (int)br < n - 1) { memcpy(out + total, buf, br); total += br; }
    out[total] = 0;

    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, 3000);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    return total > 0;
}

/* GPU bilgisini periyodik (~3 sn) olcen arka plan thread'i. */
static DWORD WINAPI gpuThread(LPVOID p) {
    (void)p;
    const char *cmd = "nvidia-smi --query-gpu=utilization.gpu,temperature.gpu,power.draw"
                      " --format=csv,noheader,nounits";
    while (g_gpuRun) {
        char out[256] = "";
        double u = 0, t = 0, w = 0;
        int ok = 0;
        if (runCapture(cmd, out, sizeof(out)) &&
            sscanf(out, "%lf , %lf , %lf", &u, &t, &w) >= 2)
            ok = 1;
        EnterCriticalSection(&g_gpuLock);
        g_gpuOk = ok; g_gpuUtil = u; g_gpuTemp = t; g_gpuPower = w;
        LeaveCriticalSection(&g_gpuLock);
        for (int i = 0; i < 30 && g_gpuRun; i++) Sleep(100);  /* ~3 sn, durmaya duyarli */
    }
    return 0;
}

static void samplePower(void) {
    SYSTEM_POWER_STATUS ps;
    if (!GetSystemPowerStatus(&ps)) { strcpy(g_powLine, "Guc durumu okunamadi"); return; }
    const char *kaynak = (ps.ACLineStatus == 1) ? L(S_PWR_AC) :
                         (ps.ACLineStatus == 0) ? L(S_PWR_DC) : L(S_PWR_UNK);
    if (ps.BatteryLifePercent == 255)
        snprintf(g_powLine, sizeof(g_powLine), L(S_PWR_NOBAT), kaynak);
    else
        snprintf(g_powLine, sizeof(g_powLine), L(S_PWR_BAT), kaynak, ps.BatteryLifePercent);
}

/* Pil cihaz arayuzu GUID'i (MinGW sembolu saglamadigi icin elle tanimli). */
static const GUID kBatteryGuid =
    { 0x72631e54, 0x78a4, 0x11d0, { 0xbc, 0xf7, 0x00, 0xaa, 0x00, 0xb7, 0xb3, 0x2a } };

/* Pil surucusunden anlik gercek tuketimi (Watt) oku. Yoksa -1 doner. */
static double getBatteryWatts(void) {
    HDEVINFO hdev = SetupDiGetClassDevs(&kBatteryGuid, 0, 0,
                                        DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (hdev == INVALID_HANDLE_VALUE) return -1;
    double result = -1;
    SP_DEVICE_INTERFACE_DATA did; did.cbSize = sizeof(did);
    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(hdev, 0, &kBatteryGuid, i, &did); i++) {
        DWORD cb = 0;
        SetupDiGetDeviceInterfaceDetail(hdev, &did, 0, 0, &cb, 0);
        if (!cb) continue;
        PSP_DEVICE_INTERFACE_DETAIL_DATA pdd =
            (PSP_DEVICE_INTERFACE_DETAIL_DATA)LocalAlloc(LPTR, cb);
        if (!pdd) continue;
        pdd->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA);
        if (SetupDiGetDeviceInterfaceDetail(hdev, &did, pdd, cb, &cb, 0)) {
            HANDLE hb = CreateFile(pdd->DevicePath, GENERIC_READ | GENERIC_WRITE,
                FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                FILE_ATTRIBUTE_NORMAL, NULL);
            if (hb != INVALID_HANDLE_VALUE) {
                DWORD bytes = 0; ULONG tag = 0, zero = 0;
                if (DeviceIoControl(hb, IOCTL_BATTERY_QUERY_TAG, &zero, sizeof(zero),
                                    &tag, sizeof(tag), &bytes, NULL) && tag) {
                    BATTERY_WAIT_STATUS bws; memset(&bws, 0, sizeof(bws));
                    bws.BatteryTag = tag;
                    BATTERY_STATUS bs; memset(&bs, 0, sizeof(bs));
                    if (DeviceIoControl(hb, IOCTL_BATTERY_QUERY_STATUS, &bws, sizeof(bws),
                                        &bs, sizeof(bs), &bytes, NULL)) {
                        if ((ULONG)bs.Rate != BATTERY_UNKNOWN_RATE && bs.Rate != 0) {
                            long r = bs.Rate; if (r < 0) r = -r;
                            result = (double)r / 1000.0;   /* mW -> W */
                        }
                    }
                }
                CloseHandle(hb);
            }
        }
        LocalFree(pdd);
        if (result >= 0) break;
    }
    SetupDiDestroyDeviceInfoList(hdev);
    return result;
}

/* Gercek olcum yoksa CPU yukune dayali kaba tahmin (Watt). */
static double estimateWatts(double cpu) {
    const double base = 12.0, cpuMax = 35.0;   /* tipik dizustu: bos ~12W, tam yuk ~47W */
    return base + cpu / 100.0 * cpuMax;
}

static ULONGLONG procBusy(HANDLE h) {
    FILETIME c, e, k, u;
    if (!GetProcessTimes(h, &c, &e, &k, &u)) return 0;
    return ft2ull(k) + ft2ull(u);
}

/* Bir uygulamanin biriken CPU suresine (cpu-cekirdek-sn) ekle. */
static void addAppTime(const char *name, double secs) {
    if (secs <= 0) return;
    for (int i = 0; i < g_appsN; i++)
        if (strcmp(g_apps[i].name, name) == 0) { g_apps[i].cpuSec += secs; return; }
    if (g_appsN < APP_MAX) {
        snprintf(g_apps[g_appsN].name, sizeof(g_apps[g_appsN].name), "%.63s", name);
        g_apps[g_appsN].cpuSec = secs;
        g_appsN++;
    }
}

/* En cok CPU biriktiren ilk k uygulamayi out[] icine doldur, sayisini dondur. */
static int topApps(AppAccum *out, int k) {
    static char used[APP_MAX];
    memset(used, 0, sizeof(used));
    int got = 0;
    for (int n = 0; n < k; n++) {
        int best = -1; double bv = 0;
        for (int i = 0; i < g_appsN; i++)
            if (!used[i] && g_apps[i].cpuSec > bv) { bv = g_apps[i].cpuSec; best = i; }
        if (best < 0) break;
        used[best] = 1; out[got++] = g_apps[best];
    }
    return got;
}

/* O an CPU'yu en cok kullanan process'i bul. */
static void sampleTopProcess(double elapsedSec) {
    if (elapsedSec <= 0) return;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;

    static ProcTime cur[MAX_PROC];
    int curN = 0;
    char bestName[MAX_PATH] = "-"; double bestPct = 0;

    PROCESSENTRY32 pe; pe.dwSize = sizeof(pe);
    if (Process32First(snap, &pe)) {
        do {
            if (curN >= MAX_PROC) break;
            HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
            if (!h) continue;
            ULONGLONG t = procBusy(h);
            CloseHandle(h);

            cur[curN].pid = pe.th32ProcessID;
            cur[curN].t   = t;

            ULONGLONG prev = 0; int found = 0;
            for (int j = 0; j < g_prevProcN; j++)
                if (g_prevProc[j].pid == pe.th32ProcessID) { prev = g_prevProc[j].t; found = 1; break; }

            if (found && t >= prev) {
                addAppTime(pe.szExeFile, (double)(t - prev) / 1e7);  /* cpu-cekirdek-sn */
                double pct = (double)(t - prev) / (elapsedSec * 1e7 * g_ncpu) * 100.0;
                if (pct > bestPct) {
                    bestPct = pct;
                    snprintf(bestName, sizeof(bestName), "%s", pe.szExeFile);
                }
            }
            curN++;
        } while (Process32Next(snap, &pe));
    }
    CloseHandle(snap);

    memcpy(g_prevProc, cur, sizeof(ProcTime) * curN);
    g_prevProcN = curN;
    if (bestPct > 100) bestPct = 100;
    strcpy(g_topProc, bestName);
    g_topProcPct = bestPct;
}

/* ---------------- Tampon islemleri ---------------- */

static void pushMinute(double avg, time_t when) {
    int idx = g_minHead % MIN_HISTORY;
    g_min[idx] = avg; g_minTime[idx] = when;
    g_minHead = (g_minHead + 1) % MIN_HISTORY;
    if (g_minCount < MIN_HISTORY) g_minCount++;
}
static void pushSecond(double v) {
    g_sec[g_secHead] = v;
    g_secHead = (g_secHead + 1) % SEC_HISTORY;
    if (g_secCount < SEC_HISTORY) g_secCount++;
}

/* Isi haritasina (gun x saat) bir olcum ekle. Veri kronolojik gelir. */
static void addHeat(time_t when, double cpu) {
    struct tm *tm = localtime(&when);
    int key = tm->tm_year * 366 + tm->tm_yday;
    int hour = tm->tm_hour;

    int slot = -1;
    for (int i = 0; i < g_heatN; i++)
        if (g_heat[i].dayKey == key) { slot = i; break; }

    if (slot < 0) {
        if (g_heatN == HEAT_DAYS) {                 /* en eski gunu dusur, kaydir */
            memmove(&g_heat[0], &g_heat[1], sizeof(HeatDay) * (HEAT_DAYS - 1));
            g_heatN = HEAT_DAYS - 1;
        }
        slot = g_heatN++;
        memset(&g_heat[slot], 0, sizeof(HeatDay));
        g_heat[slot].dayKey  = key;
        g_heat[slot].dayTime = when;
    }
    g_heat[slot].sum[hour] += cpu;
    g_heat[slot].cnt[hour] += 1;
}

/* Tek bir (cpu, zaman) verisini grafiklere isle (canli + tarihce ortak). */
static void feed(double cpu, time_t when) {
    pushSecond(cpu);
    int minIdx = (int)(when / 60);
    if (g_curMinIdx == -1) g_curMinIdx = minIdx;
    if (minIdx != g_curMinIdx) {
        if (g_curMinN > 0) pushMinute(g_curMinSum / g_curMinN, (time_t)g_curMinIdx * 60);
        g_curMinSum = 0; g_curMinN = 0; g_curMinIdx = minIdx;
    }
    g_curMinSum += cpu; g_curMinN++;
}

/* Acilista CSV'den gecmisi geri yukle (grafikler + isi haritasi + enerji). */
static void loadHistory(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[256];
    time_t prev = 0;
    int todayKey = dayKeyOf(time(NULL));
    while (fgets(line, sizeof(line), f)) {
        int Y, Mo, D, h, m, s; double cpu, mem, watt;
        int n = sscanf(line, "%d-%d-%d %d:%d:%d,%lf,%lf,%lf",
                       &Y, &Mo, &D, &h, &m, &s, &cpu, &mem, &watt);
        if (n < 7) continue;                         /* baslik/bozuk satir */
        struct tm tm; memset(&tm, 0, sizeof(tm));
        tm.tm_year = Y - 1900; tm.tm_mon = Mo - 1; tm.tm_mday = D;
        tm.tm_hour = h; tm.tm_min = m; tm.tm_sec = s; tm.tm_isdst = -1;
        time_t when = mktime(&tm);
        if (when == (time_t)-1) continue;

        if (n < 9) watt = estimateWatts(cpu);        /* eski 3 kolonlu kayit */

        feed(cpu, when);
        addHeat(when, cpu);

        double dt = (prev && when > prev && (when - prev) <= 5) ? (double)(when - prev) : 1.0;
        prev = when;
        double e = watt * dt / 3600.0;               /* Wh */
        g_energyTotalWh += e;
        if (dayKeyOf(when) == todayKey) g_energyTodayWh += e;
    }
    fclose(f);
    g_energyDay = todayKey;
}

/* ---------------- Uyari & aktiflik yardimcilari ---------------- */

static int idleMs(void) {
    LASTINPUTINFO li; li.cbSize = sizeof(li);
    if (!GetLastInputInfo(&li)) return 0;
    return (int)(GetTickCount() - li.dwTime);
}

static void notifyHigh(double cpu) {
    g_nid.uFlags = NIF_INFO;
    g_nid.dwInfoFlags = NIIF_WARNING;
    snprintf(g_nid.szInfoTitle, sizeof(g_nid.szInfoTitle), "%s", L(S_NOTIF_HI_T));
    snprintf(g_nid.szInfo, sizeof(g_nid.szInfo), L(S_NOTIF_HI_B), g_cfgSustain, cpu);
    Shell_NotifyIcon(NIM_MODIFY, &g_nid);
}

static void fmtDur(double secs, char *out, int n) {
    int t = (int)secs, h = t / 3600, m = (t % 3600) / 60;
    if (h > 0) snprintf(out, n, L(S_DUR_HM), h, m);
    else       snprintf(out, n, L(S_DUR_M), m);
}

/* Bugunun isi-haritasi satirindan ortalama ve en yogun saati hesapla. */
static void todayStats(double *avg, int *busyHour, double *busyVal) {
    *avg = -1; *busyHour = -1; *busyVal = -1;
    int key = dayKeyOf(time(NULL));
    for (int i = 0; i < g_heatN; i++) if (g_heat[i].dayKey == key) {
        double sum = 0, bv = -1; int cnt = 0, bh = -1;
        for (int h = 0; h < 24; h++) {
            sum += g_heat[i].sum[h]; cnt += g_heat[i].cnt[h];
            if (g_heat[i].cnt[h]) {
                double a = g_heat[i].sum[h] / g_heat[i].cnt[h];
                if (a > bv) { bv = a; bh = h; }
            }
        }
        if (cnt) *avg = sum / cnt;
        *busyHour = bh; *busyVal = bv;
        return;
    }
}

/* ---------------- Her saniye ---------------- */

static void updateTray(void);   /* ileri bildirim */

static void onTick(void) {
    ULONGLONG nowTick = GetTickCount64();
    double elapsed = g_lastTick ? (double)(nowTick - g_lastTick) / 1000.0 : 1.0;
    g_lastTick = nowTick;

    g_cpuNow = sampleCpu();
    g_memNow = sampleMem();
    samplePower();
    sampleNet(elapsed);
    sampleDisk(elapsed);
    sampleTopProcess(elapsed);

    double w = getBatteryWatts();
    if (w >= 0) { g_wattNow = w; g_wattReal = 1; }
    else        { g_wattNow = estimateWatts(g_cpuNow); g_wattReal = 0; }

    time_t now = time(NULL);
    feed(g_cpuNow, now);
    addHeat(now, g_cpuNow);

    /* enerji + aktiflik birikimi */
    int dk = dayKeyOf(now);
    if (g_energyDay == -1) g_energyDay = dk;
    if (dk != g_energyDay) {                 /* gun degisti -> gunluk sayaclari sifirla */
        g_energyTodayWh = 0; g_activeSecs = 0; g_idleSecs = 0; g_appsN = 0;
        g_netDownToday = 0; g_netUpToday = 0; g_energyDay = dk;
    }
    if (elapsed > 0 && elapsed < 10) {
        double e = g_wattNow * elapsed / 3600.0;
        g_energyTotalWh += e;
        g_energyTodayWh += e;
        if (idleMs() < g_cfgIdleMs) g_activeSecs += elapsed; else g_idleSecs += elapsed;
    }

    /* yuksek-CPU uyarisi (esik ustunde g_cfgSustain sn surekli kalinca) */
    if (g_cpuNow >= g_cfgThreshold) {
        g_overSecs++;
        if (g_cpuNow > g_episodePeak) g_episodePeak = g_cpuNow;
        if (!g_alerting && g_overSecs >= g_cfgSustain) {
            g_alerting = 1;
            notifyHigh(g_cpuNow);
            if (g_alertN >= 5) { memmove(&g_alerts[0], &g_alerts[1], sizeof(Alert) * 4); g_alertN = 4; }
            g_alerts[g_alertN].when = now; g_alerts[g_alertN].peak = g_episodePeak; g_alertN++;
        }
        if (g_alerting && g_alertN > 0) g_alerts[g_alertN - 1].peak = g_episodePeak;
    } else if (g_cpuNow < g_cfgThreshold - ALERT_HYSTER) {
        g_overSecs = 0; g_alerting = 0; g_episodePeak = 0;
    }

    updateTray();

    if (g_log) {
        char ts[32];
        strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", localtime(&now));
        fprintf(g_log, "%s,%.1f,%.1f,%.1f\n", ts, g_cpuNow, g_memNow, g_wattNow);
        fflush(g_log);
    }
}

/* ---------------- Tepsi (tray) ---------------- */

/* Anlik CPU yukune gore kucuk, renkli/yuksekligi degisen 16x16 tepsi ikonu cizer. */
static HICON makeTrayIcon(double cpu) {
    const int sz = 16;
    HDC sdc = GetDC(NULL);
    HDC dc  = CreateCompatibleDC(sdc);
    HBITMAP color = CreateCompatibleBitmap(sdc, sz, sz);
    HBITMAP mask  = CreateBitmap(sz, sz, 1, 1, NULL);
    HGDIOBJ ob = SelectObject(dc, color);

    RECT r = { 0, 0, sz, sz };
    HBRUSH bg = CreateSolidBrush(RGB(22, 28, 38));
    FillRect(dc, &r, bg); DeleteObject(bg);

    int bh = (int)(cpu / 100.0 * (sz - 2));
    COLORREF c = (cpu >= 80) ? RGB(240, 70, 70) :
                 (cpu >= 50) ? RGB(230, 150, 60) : RGB(80, 200, 255);
    HBRUSH br = CreateSolidBrush(c);
    RECT bar = { 2, sz - 1 - bh, sz - 2, sz - 1 };
    FillRect(dc, &bar, br); DeleteObject(br);
    SelectObject(dc, ob);

    HDC mdc = CreateCompatibleDC(sdc);
    HGDIOBJ om = SelectObject(mdc, mask);
    RECT mr = { 0, 0, sz, sz };
    FillRect(mdc, &mr, (HBRUSH)GetStockObject(BLACK_BRUSH));  /* opak */
    SelectObject(mdc, om);

    ICONINFO ii; memset(&ii, 0, sizeof(ii));
    ii.fIcon = TRUE; ii.hbmColor = color; ii.hbmMask = mask;
    HICON ic = CreateIconIndirect(&ii);

    DeleteDC(dc); DeleteDC(mdc);
    DeleteObject(color); DeleteObject(mask);
    ReleaseDC(NULL, sdc);
    return ic;
}

static void updateTray(void) {
    HICON ic = makeTrayIcon(g_cpuNow);
    g_nid.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    g_nid.hIcon  = ic;
    snprintf(g_nid.szTip, sizeof(g_nid.szTip),
             "Guc Izleyici  -  CPU %%%.0f  |  %.1f W", g_cpuNow, g_wattNow);
    Shell_NotifyIcon(NIM_MODIFY, &g_nid);
    if (g_trayIcon) DestroyIcon(g_trayIcon);
    g_trayIcon = ic;
}

static void showFromTray(HWND hwnd) {
    ShowWindow(hwnd, SW_SHOW);
    ShowWindow(hwnd, SW_RESTORE);
    SetForegroundWindow(hwnd);
    g_inTray = 0;
}

static void trayBalloon(const char *title, const char *msg, DWORD flag) {
    g_nid.uFlags = NIF_INFO;
    g_nid.dwInfoFlags = flag;
    snprintf(g_nid.szInfoTitle, sizeof(g_nid.szInfoTitle), "%s", title);
    snprintf(g_nid.szInfo, sizeof(g_nid.szInfo), "%s", msg);
    Shell_NotifyIcon(NIM_MODIFY, &g_nid);
}

/* Pencerenin anlik goruntusunu masaustune BMP olarak kaydet (saf GDI). */
static void saveSnapshot(HWND hwnd) {
    RECT rc; GetClientRect(hwnd, &rc);
    int w = rc.right, h = rc.bottom;
    if (w < 1 || h < 1) return;

    HDC dc = GetDC(hwnd);
    HDC mdc = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, w, h);
    HGDIOBJ ob = SelectObject(mdc, bmp);
    BitBlt(mdc, 0, 0, w, h, dc, 0, 0, SRCCOPY);
    SelectObject(mdc, ob);

    BITMAPINFOHEADER bi; memset(&bi, 0, sizeof(bi));
    bi.biSize = sizeof(bi); bi.biWidth = w; bi.biHeight = h;
    bi.biPlanes = 1; bi.biBitCount = 24; bi.biCompression = BI_RGB;
    int stride = ((w * 3 + 3) & ~3), imgSize = stride * h;
    BYTE *bits = (BYTE *)malloc(imgSize);
    char path[MAX_PATH] = "";
    if (bits && GetDIBits(mdc, bmp, 0, h, bits, (BITMAPINFO *)&bi, DIB_RGB_COLORS)) {
        char ts[32];
        time_t now = time(NULL);
        strftime(ts, sizeof(ts), "%Y%m%d_%H%M%S", localtime(&now));
        snprintf(path, sizeof(path), "%.200s\\guc_goruntu_%.20s.bmp", g_deskPath, ts);
        FILE *f = fopen(path, "wb");
        if (f) {
            BITMAPFILEHEADER fh; memset(&fh, 0, sizeof(fh));
            fh.bfType = 0x4D42;
            fh.bfOffBits = sizeof(fh) + sizeof(bi);
            fh.bfSize = fh.bfOffBits + imgSize;
            fwrite(&fh, sizeof(fh), 1, f);
            fwrite(&bi, sizeof(bi), 1, f);
            fwrite(bits, imgSize, 1, f);
            fclose(f);
        }
    }
    free(bits);
    DeleteObject(bmp); DeleteDC(mdc); ReleaseDC(hwnd, dc);
    if (path[0]) trayBalloon(L(S_NOTIF_TITLE), L(S_NOTIF_SNAP), NIIF_INFO);
}

/* ---------------- Cizim ---------------- */

static HFONT g_fontBig, g_fontSml;

static void drawText(HDC hdc, int x, int y, HFONT f, COLORREF c, const char *s) {
    HGDIOBJ old = SelectObject(hdc, f);
    SetTextColor(hdc, c); SetBkMode(hdc, TRANSPARENT);
    TextOut(hdc, x, y, s, (int)strlen(s));
    SelectObject(hdc, old);
}

static void drawGrid(HDC hdc, RECT r) {
    HPEN grid = CreatePen(PS_SOLID, 1, P->grid);
    HPEN frame = CreatePen(PS_SOLID, 1, P->frame);
    HGDIOBJ old = SelectObject(hdc, frame);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, r.left, r.top, r.right, r.bottom);
    SelectObject(hdc, grid);
    int h = r.bottom - r.top;
    for (int p = 0; p <= 100; p += 25) {
        int y = r.bottom - (int)((double)p / 100.0 * h);
        MoveToEx(hdc, r.left + 1, y, NULL); LineTo(hdc, r.right - 1, y);
        char lbl[8]; snprintf(lbl, sizeof(lbl), "%d%%", p);
        drawText(hdc, r.right + 4, y - 8, g_fontSml, P->axis, lbl);
    }
    SelectObject(hdc, old); DeleteObject(grid); DeleteObject(frame);
}

static void drawLive(HDC hdc, RECT r) {
    drawGrid(hdc, r);
    if (g_secCount < 2) return;
    int w = r.right - r.left, h = r.bottom - r.top;
    HPEN pen = CreatePen(PS_SOLID, 2, P->liveLine);
    HGDIOBJ old = SelectObject(hdc, pen);
    int start = (g_secHead - g_secCount + SEC_HISTORY) % SEC_HISTORY;
    for (int n = 0; n < g_secCount; n++) {
        int idx = (start + n) % SEC_HISTORY;
        int x = r.left + (int)((double)n / (SEC_HISTORY - 1) * w);
        int y = r.bottom - (int)(g_sec[idx] / 100.0 * h);
        if (n == 0) MoveToEx(hdc, x, y, NULL); else LineTo(hdc, x, y);
    }
    SelectObject(hdc, old); DeleteObject(pen);
}

static void drawMinutes(HDC hdc, RECT r) {
    drawGrid(hdc, r);
    if (g_minCount < 1) return;
    int w = r.right - r.left, h = r.bottom - r.top;
    int peakN = -1; double peakV = -1;
    int start = (g_minHead - g_minCount + MIN_HISTORY) % MIN_HISTORY;
    for (int n = 0; n < g_minCount; n++) {
        int idx = (start + n) % MIN_HISTORY;
        if (g_min[idx] > peakV) { peakV = g_min[idx]; peakN = n; }
    }
    double slot = (double)w / MIN_HISTORY;
    int barW = (int)(slot * 0.7); if (barW < 2) barW = 2;
    for (int n = 0; n < g_minCount; n++) {
        int idx = (start + n) % MIN_HISTORY;
        int bh = (int)(g_min[idx] / 100.0 * h);
        int x = r.left + (int)(n * slot), y = r.bottom - bh;
        COLORREF col = (n == peakN) ? P->barPeak :
                       (g_min[idx] >= 80) ? P->barHigh : P->barNormal;
        HBRUSH br = CreateSolidBrush(col);
        RECT bar = { x, y, x + barW, r.bottom - 1 };
        FillRect(hdc, &bar, br); DeleteObject(br);
    }
    if (peakN >= 0) {
        int idx = (start + peakN) % MIN_HISTORY;
        char tbuf[16] = "??:??";
        if (g_minTime[idx]) strftime(tbuf, sizeof(tbuf), "%H:%M", localtime(&g_minTime[idx]));
        char lbl[64];
        snprintf(lbl, sizeof(lbl), L(S_PEAK), tbuf, peakV);
        drawText(hdc, r.left + 6, r.top + 4, g_fontSml, P->peakLabel, lbl);
    }
}

/* Yuk degerini (0..100) mavi -> turuncu -> kirmizi isi rengine cevir. */
static COLORREF heatColor(double v) {
    if (v < 0) return RGB(35, 42, 54);     /* veri yok */
    double t = v / 100.0; if (t > 1) t = 1;
    int r, g, b;
    if (t < 0.5) { double k = t / 0.5;
        r = (int)(40 + (230 - 40) * k); g = (int)(90 + (150 - 90) * k); b = (int)(160 + (60 - 160) * k);
    } else { double k = (t - 0.5) / 0.5;
        r = 230; g = (int)(150 + (60 - 150) * k); b = 60;
    }
    return RGB(r, g, b);
}

static void drawHeatmap(HDC hdc, RECT r) {
    static const char *wdTR[7] = { "Paz", "Pzt", "Sal", "Car", "Per", "Cum", "Cmt" };
    static const char *wdEN[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    const char **wd = g_lang ? wdEN : wdTR;
    if (g_heatN < 1) {
        drawText(hdc, r.left, r.top, g_fontSml, P->axis, L(S_HEAT_NONE));
        return;
    }
    int rows = g_heatN, cols = 24;
    double cw = (double)(r.right - r.left) / cols;
    double ch = (double)(r.bottom - r.top) / rows;

    for (int d = 0; d < rows; d++) {
        struct tm *tm = localtime(&g_heat[d].dayTime);
        drawText(hdc, r.left - 34, r.top + (int)(d * ch) + (int)(ch / 2) - 8,
                 g_fontSml, P->weekday, wd[tm->tm_wday % 7]);
        for (int h = 0; h < cols; h++) {
            double avg = g_heat[d].cnt[h] ? g_heat[d].sum[h] / g_heat[d].cnt[h] : -1;
            int x = r.left + (int)(h * cw), y = r.top + (int)(d * ch);
            int x2 = r.left + (int)((h + 1) * cw) - 1, y2 = r.top + (int)((d + 1) * ch) - 1;
            HBRUSH br = CreateSolidBrush(avg < 0 ? P->heatEmpty : heatColor(avg));
            RECT cell = { x, y, x2, y2 };
            FillRect(hdc, &cell, br); DeleteObject(br);
        }
    }
    /* saat etiketleri */
    int marks[] = { 0, 6, 12, 18, 23 };
    for (int i = 0; i < 5; i++) {
        char lbl[8]; snprintf(lbl, sizeof(lbl), "%02d", marks[i]);
        drawText(hdc, r.left + (int)(marks[i] * cw), r.bottom + 4,
                 g_fontSml, P->axis, lbl);
    }
}

static void paint(HWND hwnd) {
    PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc; GetClientRect(hwnd, &rc);

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    P = g_cfgTheme ? &PAL_LIGHT : &PAL_DARK;

    HBRUSH bg = CreateSolidBrush(P->bg);
    FillRect(mem, &rc, bg); DeleteObject(bg);

    char buf[MAX_PATH + 64];
    snprintf(buf, sizeof(buf), L(S_CPUMEM), g_cpuNow, g_memNow, g_memUsedGB, g_memTotalGB);
    drawText(mem, 16, 8, g_fontBig, P->title, buf);

    drawText(mem, 16, 46, g_fontSml, P->tPwr, g_powLine);

    {
        double gu, gt, gw; int gok;
        EnterCriticalSection(&g_gpuLock);
        gok = g_gpuOk; gu = g_gpuUtil; gt = g_gpuTemp; gw = g_gpuPower;
        LeaveCriticalSection(&g_gpuLock);
        char gpu[64] = "";
        if (gok) snprintf(gpu, sizeof(gpu), L(S_GPU), gu, gt, gw);
        snprintf(buf, sizeof(buf), L(S_WATT),
                 g_wattNow, g_wattReal ? L(S_WATT_REAL) : L(S_WATT_EST), gpu);
        drawText(mem, 16, 66, g_fontSml, P->tWatt, buf);
    }

    snprintf(buf, sizeof(buf), L(S_TOPPROC), g_topProc, g_topProcPct);
    drawText(mem, 16, 86, g_fontSml, P->tTop, buf);

    snprintf(buf, sizeof(buf), L(S_ENERGY),
             g_energyTodayWh / 1000.0, g_energyTodayWh / 1000.0 * g_cfgPrice,
             g_cfgCurrency, g_energyTotalWh / 1000.0);
    drawText(mem, 16, 106, g_fontSml, P->tEnergy, buf);

    /* gunluk istatistik + oturum aktifligi */
    {
        double avg, bv; int bh;
        todayStats(&avg, &bh, &bv);
        char a1[24], a2[24];
        fmtDur(g_activeSecs, a1, sizeof(a1));
        fmtDur(g_idleSecs, a2, sizeof(a2));
        if (avg >= 0)
            snprintf(buf, sizeof(buf), L(S_STATS), avg, bh, bv, a1, a2);
        else
            snprintf(buf, sizeof(buf), L(S_STATS_NOAVG), a1, a2);
        drawText(mem, 16, 126, g_fontSml, P->tStats, buf);
    }

    /* uyari satiri */
    {
        char al[256];
        if (g_alertN == 0) {
            snprintf(al, sizeof(al), L(S_ALERT_NONE), g_cfgThreshold, g_cfgSustain);
        } else {
            int off = snprintf(al, sizeof(al), "%s", L(S_ALERT_PREFIX));
            for (int i = g_alertN - 1; i >= 0 && off < (int)sizeof(al) - 16; i--) {
                char t[8]; strftime(t, sizeof(t), "%H:%M", localtime(&g_alerts[i].when));
                off += snprintf(al + off, sizeof(al) - off, L(S_ALERT_ITEM), t, g_alerts[i].peak);
            }
        }
        drawText(mem, 16, 146, g_fontSml,
                 g_alertN ? P->alertOn : P->alertOff, al);
    }

    /* sag ust: en cok yoran uygulamalar (oturum) */
    {
        int lbx = 640;
        drawText(mem, lbx, 46, g_fontSml, P->lbTitle, L(S_APPS_TITLE));
        AppAccum top[5];
        int tn = topApps(top, 5);
        if (tn == 0)
            drawText(mem, lbx, 66, g_fontSml, P->alertOff, L(S_APPS_NONE));
        for (int i = 0; i < tn; i++) {
            char row[96];
            snprintf(row, sizeof(row), L(S_APP_ROW), i + 1, top[i].name, top[i].cpuSec / 60.0);
            drawText(mem, lbx, 66 + i * 20, g_fontSml, P->lbRow, row);
        }
    }

    /* ag + disk trafigi satiri */
    {
        char rd[16], ru[16], dr[16], dw[16], td[16], tu[16];
        fmtRate(g_netDown, rd, sizeof(rd)); fmtRate(g_netUp, ru, sizeof(ru));
        fmtRate(g_diskR, dr, sizeof(dr));   fmtRate(g_diskW, dw, sizeof(dw));
        fmtBytes(g_netDownToday, td, sizeof(td)); fmtBytes(g_netUpToday, tu, sizeof(tu));
        snprintf(buf, sizeof(buf), L(S_NETDISK), rd, ru, td, tu, dr, dw, g_diskFreeGB);
        drawText(mem, 16, 166, g_fontSml, P->tNet, buf);
    }

    int marginL = 16, marginR = 50;

    RECT live = { marginL, 200, rc.right - marginR, 316 };
    drawText(mem, live.left, live.top - 18, g_fontSml, P->panelLabel, L(S_LIVE));
    drawLive(mem, live);

    RECT mins = { marginL, 354, rc.right - marginR, 486 };
    drawText(mem, mins.left, mins.top - 18, g_fontSml, P->panelLabel, L(S_MIN));
    drawMinutes(mem, mins);

    RECT heat = { marginL + 36, 528, rc.right - 16, 674 };
    drawText(mem, marginL, heat.top - 20, g_fontSml, P->panelLabel, L(S_HEAT));
    drawHeatmap(mem, heat);

    drawText(mem, marginL, rc.bottom - 24, g_fontSml, P->footer, L(S_FOOTER));

    /* sag ust: tiklanabilir Ayarlar dugmesi (F2) */
    {
        RECT b = { rc.right - 152, 10, rc.right - 16, 32 };
        g_btnSettings = b;
        HBRUSH bb = CreateSolidBrush(P->btnBg);
        FillRect(mem, &b, bb); DeleteObject(bb);
        HPEN pen = CreatePen(PS_SOLID, 1, P->btnBorder);
        HGDIOBJ op = SelectObject(mem, pen);
        SelectObject(mem, GetStockObject(NULL_BRUSH));
        Rectangle(mem, b.left, b.top, b.right, b.bottom);
        SelectObject(mem, op); DeleteObject(pen);
        char bt[48]; snprintf(bt, sizeof(bt), "%s  (F2)", L(S_M_CONFIG));
        drawText(mem, b.left + 8, b.top + 3, g_fontSml, P->btnText, bt);
    }

    BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp); DeleteObject(bmp); DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

/* Ayarlar dialogu: alanlari doldur, OK'te uygula + ini'ye yaz. */
static INT_PTR CALLBACK settingsProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG: {
        SetWindowText(h, L(S_SET_TITLE));
        SetDlgItemText(h, IDC_L_THRESH,   L(S_SET_THRESH));
        SetDlgItemText(h, IDC_L_SUSTAIN,  L(S_SET_SUSTAIN));
        SetDlgItemText(h, IDC_L_IDLE,     L(S_SET_IDLE));
        SetDlgItemText(h, IDC_L_PRICE,    L(S_SET_PRICE));
        SetDlgItemText(h, IDC_L_INTERVAL, L(S_SET_INTERVAL));
        SetDlgItemText(h, IDC_L_LANG,     L(S_SET_LANG));
        SetDlgItemText(h, IDC_L_CUR,      L(S_SET_CURRENCY));
        SetDlgItemText(h, IDC_L_THEME,    L(S_SET_THEME));
        SetDlgItemText(h, IDOK,           L(S_BTN_OK));
        SetDlgItemText(h, IDCANCEL,       L(S_BTN_CANCEL));

        SetDlgItemInt(h, IDC_E_THRESH,   (UINT)g_cfgThreshold, FALSE);
        SetDlgItemInt(h, IDC_E_SUSTAIN,  (UINT)g_cfgSustain,   FALSE);
        SetDlgItemInt(h, IDC_E_IDLE,     (UINT)g_cfgIdleMs,    FALSE);
        SetDlgItemInt(h, IDC_E_INTERVAL, (UINT)g_cfgIntervalMs,FALSE);
        char pb[32]; snprintf(pb, sizeof(pb), "%.2f", g_cfgPrice);
        SetDlgItemText(h, IDC_E_PRICE, pb);

        HWND cb = GetDlgItem(h, IDC_C_LANG);
        SendMessage(cb, CB_ADDSTRING, 0, (LPARAM)"Turkce");
        SendMessage(cb, CB_ADDSTRING, 0, (LPARAM)"English");
        SendMessage(cb, CB_SETCURSEL, g_lang, 0);

        HWND cc = GetDlgItem(h, IDC_C_CUR);
        int csel = 0;
        for (int i = 0; i < CUR_COUNT; i++) {
            SendMessage(cc, CB_ADDSTRING, 0, (LPARAM)CURRENCIES[i]);
            if (strcmp(CURRENCIES[i], g_cfgCurrency) == 0) csel = i;
        }
        SendMessage(cc, CB_SETCURSEL, csel, 0);

        HWND ct = GetDlgItem(h, IDC_C_THEME);
        SendMessage(ct, CB_ADDSTRING, 0, (LPARAM)L(S_THEME_DARK));
        SendMessage(ct, CB_ADDSTRING, 0, (LPARAM)L(S_THEME_LIGHT));
        SendMessage(ct, CB_SETCURSEL, g_cfgTheme, 0);
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            BOOL ok; int v;
            v = GetDlgItemInt(h, IDC_E_THRESH, &ok, FALSE);
            if (ok && v >= 10 && v <= 100) g_cfgThreshold = v;
            v = GetDlgItemInt(h, IDC_E_SUSTAIN, &ok, FALSE);
            if (ok && v >= 1) g_cfgSustain = v;
            v = GetDlgItemInt(h, IDC_E_IDLE, &ok, FALSE);
            if (ok && v >= 1000) g_cfgIdleMs = v;
            v = GetDlgItemInt(h, IDC_E_INTERVAL, &ok, FALSE);
            if (ok && v >= 200) g_cfgIntervalMs = v;
            char pb[32]; GetDlgItemText(h, IDC_E_PRICE, pb, sizeof(pb));
            double pr = atof(pb); if (pr >= 0) g_cfgPrice = pr;
            int sel = (int)SendMessage(GetDlgItem(h, IDC_C_LANG), CB_GETCURSEL, 0, 0);
            if (sel >= 0) g_lang = sel;
            int cs = (int)SendMessage(GetDlgItem(h, IDC_C_CUR), CB_GETCURSEL, 0, 0);
            if (cs >= 0 && cs < CUR_COUNT)
                snprintf(g_cfgCurrency, sizeof(g_cfgCurrency), "%s", CURRENCIES[cs]);
            int ts = (int)SendMessage(GetDlgItem(h, IDC_C_THEME), CB_GETCURSEL, 0, 0);
            if (ts >= 0) g_cfgTheme = ts;

            char s[32];
            snprintf(s, sizeof(s), "%d", (int)g_cfgThreshold);
            WritePrivateProfileString("ayarlar", "esik", s, g_iniPath);
            snprintf(s, sizeof(s), "%d", g_cfgSustain);
            WritePrivateProfileString("ayarlar", "sure_sn", s, g_iniPath);
            snprintf(s, sizeof(s), "%d", g_cfgIdleMs);
            WritePrivateProfileString("ayarlar", "bosta_ms", s, g_iniPath);
            snprintf(s, sizeof(s), "%d", g_cfgIntervalMs);
            WritePrivateProfileString("ayarlar", "aralik_ms", s, g_iniPath);
            snprintf(s, sizeof(s), "%.2f", g_cfgPrice);
            WritePrivateProfileString("ayarlar", "tl_kwh", s, g_iniPath);
            WritePrivateProfileString("ayarlar", "dil", g_lang ? "en" : "tr", g_iniPath);
            WritePrivateProfileString("ayarlar", "birim", g_cfgCurrency, g_iniPath);
            WritePrivateProfileString("ayarlar", "tema", g_cfgTheme ? "acik" : "koyu", g_iniPath);

            HWND parent = GetParent(h);
            KillTimer(parent, ID_TIMER);
            SetTimer(parent, ID_TIMER, g_cfgIntervalMs, NULL);
            InvalidateRect(parent, NULL, FALSE);
            EndDialog(h, IDOK);
            return TRUE;
        } else if (LOWORD(wp) == IDCANCEL) {
            EndDialog(h, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* Ayarlar dialogunu ac; acilamazsa ini'yi editorde ac (yedek). */
static void openSettings(HWND hwnd) {
    INT_PTR r = DialogBox(g_hInst, MAKEINTRESOURCE(IDD_SETTINGS), hwnd, settingsProc);
    if (r == -1) ShellExecute(hwnd, "open", g_iniPath, NULL, NULL, SW_SHOWNORMAL);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_fontBig = CreateFont(28, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, "Segoe UI");
        g_fontSml = CreateFont(16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, "Segoe UI");
        SYSTEM_INFO si; GetSystemInfo(&si);
        g_ncpu = si.dwNumberOfProcessors > 0 ? si.dwNumberOfProcessors : 1;
        sampleCpu();
        g_lastTick = GetTickCount64();

        /* tepsi ikonu */
        memset(&g_nid, 0, sizeof(g_nid));
        g_nid.cbSize = sizeof(g_nid);
        g_nid.hWnd = hwnd;
        g_nid.uID = 1;
        g_nid.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
        g_nid.uCallbackMessage = WM_TRAYICON;
        g_nid.hIcon = LoadIcon(NULL, IDI_APPLICATION);
        strcpy(g_nid.szTip, "Guc Izleyici");
        Shell_NotifyIcon(NIM_ADD, &g_nid);

        InitializeCriticalSection(&g_gpuLock);
        g_gpuRun = 1;
        g_gpuThread = CreateThread(NULL, 0, gpuThread, NULL, 0, NULL);

        SetTimer(hwnd, ID_TIMER, g_cfgIntervalMs, NULL);
        return 0;
    }
    case WM_TIMER:    onTick(); InvalidateRect(hwnd, NULL, FALSE); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT:    paint(hwnd); return 0;

    case WM_LBUTTONDOWN: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (PtInRect(&g_btnSettings, pt)) openSettings(hwnd);
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_F2) openSettings(hwnd);
        return 0;

    case WM_TRAYICON:
        if (lp == WM_LBUTTONDBLCLK) {
            showFromTray(hwnd);
        } else if (lp == WM_RBUTTONUP) {
            POINT pt; GetCursorPos(&pt);
            HMENU m = CreatePopupMenu();
            AppendMenu(m, MF_STRING, ID_TRAY_SHOW,   L(S_M_SHOW));
            AppendMenu(m, MF_STRING, ID_TRAY_SNAP,   L(S_M_SNAP));
            AppendMenu(m, MF_SEPARATOR, 0, NULL);
            AppendMenu(m, MF_STRING, ID_TRAY_CONFIG, L(S_M_CONFIG));
            AppendMenu(m, MF_STRING, ID_TRAY_LOGDIR, L(S_M_LOGDIR));
            AppendMenu(m, MF_STRING, ID_TRAY_LANG,   L(S_M_LANG));
            AppendMenu(m, MF_SEPARATOR, 0, NULL);
            AppendMenu(m, MF_STRING, ID_TRAY_EXIT,   L(S_M_EXIT));
            SetForegroundWindow(hwnd);
            TrackPopupMenu(m, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
            DestroyMenu(m);
        }
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_TRAY_SHOW:   showFromTray(hwnd); break;
        case ID_TRAY_SNAP:   saveSnapshot(hwnd); break;
        case ID_TRAY_CONFIG: openSettings(hwnd); break;
        case ID_TRAY_LOGDIR: ShellExecute(hwnd, "explore", g_deskPath, NULL, NULL, SW_SHOWNORMAL); break;
        case ID_TRAY_LANG:
            g_lang ^= 1;
            WritePrivateProfileString("ayarlar", "dil", g_lang ? "en" : "tr", g_iniPath);
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case ID_TRAY_EXIT:   DestroyWindow(hwnd); break;
        }
        return 0;

    case WM_CLOSE:                       /* kapatma -> tepsiye kucul */
        ShowWindow(hwnd, SW_HIDE);
        g_inTray = 1;
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, ID_TIMER);
        g_gpuRun = 0;
        if (g_gpuThread) { WaitForSingleObject(g_gpuThread, 1500); CloseHandle(g_gpuThread); }
        DeleteCriticalSection(&g_gpuLock);
        Shell_NotifyIcon(NIM_DELETE, &g_nid);
        if (g_trayIcon) DestroyIcon(g_trayIcon);
        DeleteObject(g_fontBig); DeleteObject(g_fontSml);
        if (g_log) fclose(g_log);
        PostQuitMessage(0); return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

/* Ayarlari guc_config.ini'den yukle; dosya yoksa aciklamali varsayilani olustur. */
static void loadConfig(void) {
    char *ini = g_iniPath;
    GetModuleFileName(NULL, ini, MAX_PATH);
    char *p = strrchr(ini, '\\');
    if (p) *(p + 1) = 0; else ini[0] = 0;
    strncat(ini, "guc_config.ini", MAX_PATH - strlen(ini) - 1);

    if (GetFileAttributes(ini) == INVALID_FILE_ATTRIBUTES) {
        FILE *f = fopen(ini, "w");
        if (f) {
            fprintf(f,
                "; Guc Izleyici ayarlari\n"
                "[ayarlar]\n"
                "; Yuksek-CPU uyari esigi (%%)\n"
                "esik=85\n"
                "; Esik ustunde kac saniye surekli kalinca uyari verilir\n"
                "sure_sn=8\n"
                "; Bu kadar ms girdisizlik bosta sayilir (60000 = 60 sn)\n"
                "bosta_ms=60000\n"
                "; Elektrik birim fiyati (TL/kWh)\n"
                "tl_kwh=2.5\n"
                "; Olcum araligi (ms)\n"
                "aralik_ms=1000\n"
                "; Arayuz dili: tr veya en\n"
                "dil=tr\n"
                "; Para birimi: TL, USD, EUR, GBP\n"
                "birim=TL\n"
                "; Tema: koyu veya acik\n"
                "tema=koyu\n");
            fclose(f);
        }
    }
    g_cfgThreshold   = (double)GetPrivateProfileInt("ayarlar", "esik", 85, ini);
    g_cfgSustain     = GetPrivateProfileInt("ayarlar", "sure_sn", 8, ini);
    g_cfgIdleMs      = GetPrivateProfileInt("ayarlar", "bosta_ms", 60000, ini);
    g_cfgIntervalMs  = GetPrivateProfileInt("ayarlar", "aralik_ms", 1000, ini);
    char buf[32];
    GetPrivateProfileString("ayarlar", "tl_kwh", "2.5", buf, sizeof(buf), ini);
    g_cfgPrice = atof(buf);
    char lbuf[8];
    GetPrivateProfileString("ayarlar", "dil", "tr", lbuf, sizeof(lbuf), ini);
    g_lang = (_stricmp(lbuf, "en") == 0) ? 1 : 0;
    GetPrivateProfileString("ayarlar", "birim", "TL", g_cfgCurrency, sizeof(g_cfgCurrency), ini);
    char tbuf[8];
    GetPrivateProfileString("ayarlar", "tema", "koyu", tbuf, sizeof(tbuf), ini);
    g_cfgTheme = (_stricmp(tbuf, "acik") == 0) ? 1 : 0;

    if (g_cfgIntervalMs < 200)  g_cfgIntervalMs = 200;
    if (g_cfgSustain < 1)       g_cfgSustain = 1;
    if (g_cfgThreshold < 10)    g_cfgThreshold = 10;
    if (g_cfgPrice < 0)         g_cfgPrice = 0;
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmd, int show) {
    (void)hPrev; (void)cmd;
    g_hInst = hInst;
    loadConfig();

    char path[MAX_PATH];
    if (GetEnvironmentVariable("USERPROFILE", path, MAX_PATH)) {
        snprintf(g_deskPath, sizeof(g_deskPath), "%.240s\\Desktop", path);
        strncat(path, "\\Desktop\\guc_log.csv", MAX_PATH - strlen(path) - 1);
        loadHistory(path);                       /* once gecmisi yukle */
        int yeni = (GetFileAttributes(path) == INVALID_FILE_ATTRIBUTES);
        g_log = fopen(path, "a");
        if (g_log && yeni) fprintf(g_log, "zaman,cpu_yuzde,bellek_yuzde,guc_watt\n");
    }

    WNDCLASS wc = {0};
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "GucIzleyiciWnd";
    wc.hIcon         = LoadIcon(hInst, MAKEINTRESOURCE(1));
    RegisterClass(&wc);

    HWND hwnd = CreateWindow(wc.lpszClassName, "Guc Izleyici - CPU/Guc Grafigi",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1180, 836,
        NULL, NULL, hInst, NULL);
    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    MSG m;
    while (GetMessage(&m, NULL, 0, 0) > 0) { TranslateMessage(&m); DispatchMessage(&m); }
    return 0;
}
