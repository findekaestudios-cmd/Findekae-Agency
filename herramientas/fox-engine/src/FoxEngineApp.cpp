// Findekae Studios · FOX ENGINE — aplicación (interfaz, bandeja, inicio con Windows e instalador)
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <sddl.h>
#include <initguid.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <gdiplus.h>
#include <math.h>
#include <stdio.h>
#include <wchar.h>
#include "apo_defs.h"

using namespace Gdiplus;

// ======================================================================
//  Parte 1 · Motor: instalación / desinstalación (se ejecuta elevado)
// ======================================================================
#define FX_KEY(n)    L"{d04e05a6-594b-4fb6-a80d-01af5eed7d1d}," n
#define MODES_MFX    L"{d3993a3f-99c2-4402-b5ec-a92a0367664b},6"
#define SYSFX_OFF    L"{1da5d803-d492-4edd-8c23-e0c0ffee7f0e},5"
#define MODE_DEFAULT L"{C18E2F7E-933D-4965-B7D1-1EEF228D2AF3}"
#define MMDEV_ROOT   L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\MMDevices\\Audio\\Render\\"
#define BACKUP_KEY   L"SOFTWARE\\Findekae\\FoxEngineBackup"
#define AUDIO_KEY    L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Audio"
#define RUN_KEY      L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define PROG_DIR     L"C:\\Program Files\\Findekae\\FoxEngine"
#define ABSENT       0xFFFFFFFFu
#define MAX_DB       24

static WCHAR g_dll[MAX_PATH] = PROG_DIR L"\\FoxEngine.dll";
static WCHAR g_progExe[MAX_PATH] = PROG_DIR L"\\FoxEngine.exe";

static void enable_priv(const wchar_t *name) {
    HANDLE t; TOKEN_PRIVILEGES tp = {1};
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) return;
    LookupPrivilegeValueW(NULL, name, &tp.Privileges[0].Luid);
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    AdjustTokenPrivileges(t, FALSE, &tp, 0, NULL, NULL);
    CloseHandle(t);
}
static HKEY open_protected(const WCHAR *path) {   // ignora permisos gracias a SeRestorePrivilege
    HKEY k = NULL;
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, path, 0, NULL, REG_OPTION_BACKUP_RESTORE, KEY_ALL_ACCESS, NULL, &k, NULL)) return NULL;
    return k;
}
static BOOL value_exists(HKEY k, const WCHAR *n) { return RegQueryValueExW(k, n, NULL, NULL, NULL, NULL) == ERROR_SUCCESS; }
static void set_sz(HKEY k, const WCHAR *n, const WCHAR *v) { RegSetValueExW(k, n, 0, REG_SZ, (const BYTE *)v, (DWORD)(wcslen(v) + 1) * 2); }
static void set_dw(HKEY k, const WCHAR *n, DWORD v) { RegSetValueExW(k, n, 0, REG_DWORD, (BYTE *)&v, 4); }

static void backup_value(const WCHAR *dev, const WCHAR *tag, HKEY src, const WCHAR *name) {
    WCHAR bpath[512], bname[300];
    swprintf(bpath, 512, L"%ls\\%ls", BACKUP_KEY, dev);
    swprintf(bname, 300, L"%ls|%ls", tag, name);
    HKEY b;
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, bpath, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &b, NULL)) return;
    if (!value_exists(b, bname)) {
        BYTE buf[4100]; DWORD type = 0, n = 4096;
        if (RegQueryValueExW(src, name, NULL, &type, buf + 4, &n)) { type = ABSENT; n = 0; }
        memcpy(buf, &type, 4);
        RegSetValueExW(b, bname, 0, REG_BINARY, buf, n + 4);
    }
    RegCloseKey(b);
}

static BOOL restart_audio(void) {
    SC_HANDLE m = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (!m) return FALSE;
    SC_HANDLE s = OpenServiceW(m, L"Audiosrv", SERVICE_STOP | SERVICE_START | SERVICE_QUERY_STATUS);
    if (!s) { CloseServiceHandle(m); return FALSE; }
    SERVICE_STATUS st;
    ControlService(s, SERVICE_CONTROL_STOP, &st);
    for (int i = 0; i < 50 && QueryServiceStatus(s, &st) && st.dwCurrentState != SERVICE_STOPPED; i++) Sleep(200);
    StartServiceW(s, 0, NULL);
    for (int i = 0; i < 50 && QueryServiceStatus(s, &st) && st.dwCurrentState != SERVICE_RUNNING; i++) Sleep(200);
    BOOL r = st.dwCurrentState == SERVICE_RUNNING;
    CloseServiceHandle(s); CloseServiceHandle(m);
    return r;
}

static BOOL write_resource(int id, const WCHAR *path) {
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(id), (LPCWSTR)RT_RCDATA);
    if (!r) return FALSE;
    HGLOBAL h = LoadResource(NULL, r); DWORD n = SizeofResource(NULL, r);
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return FALSE;
    DWORD w; BOOL ok = WriteFile(f, LockResource(h), n, &w, NULL) && w == n;
    CloseHandle(f); return ok;
}

static BOOL register_com(void) {
    HKEY k;
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Classes\\CLSID\\" FOX_CLSID_STR, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL)) return FALSE;
    set_sz(k, NULL, L"Findekae Fox Engine"); RegCloseKey(k);
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Classes\\CLSID\\" FOX_CLSID_STR L"\\InprocServer32", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL)) return FALSE;
    set_sz(k, NULL, g_dll); set_sz(k, L"ThreadingModel", L"Both"); RegCloseKey(k);
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Classes\\AudioEngine\\AudioProcessingObjects\\" FOX_CLSID_STR, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL)) return FALSE;
    set_sz(k, L"FriendlyName", L"Findekae Fox Engine");
    set_sz(k, L"Copyright", L"Findekae Studios");
    set_dw(k, L"MajorVersion", 1); set_dw(k, L"MinorVersion", 0);
    set_dw(k, L"Flags", APO_FLAG_INPLACE | APO_FLAG_DEFAULT);
    set_dw(k, L"MinInputConnections", 1); set_dw(k, L"MaxInputConnections", 1);
    set_dw(k, L"MinOutputConnections", 1); set_dw(k, L"MaxOutputConnections", 1);
    set_dw(k, L"MaxInstances", 0xFFFFFFFF); set_dw(k, L"NumAPOInterfaces", 1);
    set_sz(k, L"APOInterface0", L"{FD7F2B29-24D0-4b5c-B177-592C39F9CA10}");
    RegCloseKey(k);
    return TRUE;
}

// Clave de ajustes que la app (sin admin) puede escribir y audiodg puede leer.
static BOOL create_settings_key(DWORD db, const WCHAR *devName) {
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, FALSE };
    ConvertStringSecurityDescriptorToSecurityDescriptorW(
        L"D:P(A;OICI;KA;;;SY)(A;OICI;KA;;;BA)(A;OICI;KA;;;BU)(A;OICI;KR;;;WD)", SDDL_REVISION_1, &sa.lpSecurityDescriptor, NULL);
    HKEY k; DWORD disp;
    LONG r = RegCreateKeyExW(HKEY_LOCAL_MACHINE, FOX_REG_KEY, 0, NULL, 0, KEY_ALL_ACCESS, &sa, &k, &disp);
    if (sa.lpSecurityDescriptor) LocalFree(sa.lpSecurityDescriptor);
    if (r) return FALSE;
    if (disp == REG_OPENED_EXISTING_KEY) {           // reaplica permisos si ya existía
        PSECURITY_DESCRIPTOR sd;
        if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
                L"D:P(A;OICI;KA;;;SY)(A;OICI;KA;;;BA)(A;OICI;KA;;;BU)(A;OICI;KR;;;WD)", SDDL_REVISION_1, &sd, NULL)) {
            RegSetKeySecurity(k, DACL_SECURITY_INFORMATION, sd); LocalFree(sd);
        }
    }
    set_dw(k, L"GainDb", db); set_dw(k, L"Enabled", 1); set_sz(k, L"DeviceName", devName);
    RegCloseKey(k);
    return TRUE;
}

static BOOL device_name(const WCHAR *guid, WCHAR *out, int cap) {
    wcsncpy(out, L"tu salida de audio", cap);
    IMMDeviceEnumerator *e = NULL;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void **)&e))) return FALSE;
    WCHAR id[128]; swprintf(id, 128, L"{0.0.0.00000000}.%ls", guid);
    IMMDevice *d; BOOL ok = FALSE;
    if (SUCCEEDED(e->GetDevice(id, &d))) {
        IPropertyStore *ps;
        if (SUCCEEDED(d->OpenPropertyStore(STGM_READ, &ps))) {
            PROPVARIANT pv; PropVariantInit(&pv);
            if (SUCCEEDED(ps->GetValue(PKEY_Device_FriendlyName, &pv)) && pv.vt == VT_LPWSTR) { wcsncpy(out, pv.pwszVal, cap - 1); ok = TRUE; }
            PropVariantClear(&pv); ps->Release();
        }
        d->Release();
    }
    e->Release(); return ok;
}

static void restore_all(void);

static int do_install(const WCHAR *guid, DWORD db) {
    enable_priv(SE_RESTORE_NAME); enable_priv(SE_BACKUP_NAME);
    restore_all();                                     // un solo dispositivo activo a la vez
    CreateDirectoryW(L"C:\\Program Files\\Findekae", NULL);
    CreateDirectoryW(PROG_DIR, NULL);
    if (!write_resource(101, g_dll)) { restart_audio(); if (!write_resource(101, g_dll)) return 2; }
    WCHAR self[MAX_PATH]; GetModuleFileNameW(NULL, self, MAX_PATH);
    if (_wcsicmp(self, g_progExe)) CopyFileW(self, g_progExe, FALSE);
    if (!register_com()) return 3;

    WCHAR name[256]; device_name(guid, name, 256);
    if (!create_settings_key(db, name)) return 4;

    HKEY k;
    if ((k = open_protected(AUDIO_KEY))) {
        backup_value(L"_global", L"A", k, L"DisableProtectedAudioDG");
        set_dw(k, L"DisableProtectedAudioDG", 1); RegCloseKey(k);
    }
    WCHAR fx[512], pr[512];
    swprintf(fx, 512, MMDEV_ROOT L"%ls\\FxProperties", guid);
    swprintf(pr, 512, MMDEV_ROOT L"%ls\\Properties", guid);
    if (!(k = open_protected(fx))) return 5;
    BOOL newStyle = value_exists(k, FX_KEY(L"5")) || value_exists(k, FX_KEY(L"6")) || value_exists(k, FX_KEY(L"7"));
    const WCHAR *slot = newStyle ? FX_KEY(L"6") : FX_KEY(L"2");
    backup_value(guid, L"F", k, slot);
    set_sz(k, slot, FOX_CLSID_STR);
    if (newStyle && !value_exists(k, MODES_MFX)) {
        backup_value(guid, L"F", k, MODES_MFX);
        WCHAR ms[64] = MODE_DEFAULT; size_t L = wcslen(ms); ms[L + 1] = 0;
        RegSetValueExW(k, MODES_MFX, 0, REG_MULTI_SZ, (BYTE *)ms, (DWORD)(L + 2) * 2);
    }
    DWORD v = 0, n = 4;
    if (!RegQueryValueExW(k, SYSFX_OFF, NULL, NULL, (BYTE *)&v, &n) && v) { backup_value(guid, L"F", k, SYSFX_OFF); set_dw(k, SYSFX_OFF, 0); }
    RegCloseKey(k);
    if ((k = open_protected(pr))) {
        v = 0; n = 4;
        if (!RegQueryValueExW(k, SYSFX_OFF, NULL, NULL, (BYTE *)&v, &n) && v) { backup_value(guid, L"P", k, SYSFX_OFF); set_dw(k, SYSFX_OFF, 0); }
        RegCloseKey(k);
    }
    return restart_audio() ? 0 : 6;
}

static void restore_device(const WCHAR *dev) {
    WCHAR bpath[512]; swprintf(bpath, 512, L"%ls\\%ls", BACKUP_KEY, dev);
    HKEY b; if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, bpath, 0, KEY_READ, &b)) return;
    WCHAR fx[512], pr[512];
    swprintf(fx, 512, MMDEV_ROOT L"%ls\\FxProperties", dev);
    swprintf(pr, 512, MMDEV_ROOT L"%ls\\Properties", dev);
    for (DWORD i = 0;; i++) {
        WCHAR name[300]; DWORD nn = 300; BYTE buf[4100]; DWORD n = sizeof buf;
        if (RegEnumValueW(b, i, name, &nn, NULL, NULL, buf, &n)) break;
        if (n < 4 || name[1] != L'|') continue;
        const WCHAR *target = name[0] == L'F' ? fx : name[0] == L'P' ? pr : AUDIO_KEY;
        HKEY k = open_protected(target); if (!k) continue;
        DWORD type; memcpy(&type, buf, 4);
        if (type == ABSENT) RegDeleteValueW(k, name + 2);
        else RegSetValueExW(k, name + 2, 0, type, buf + 4, n - 4);
        RegCloseKey(k);
    }
    RegCloseKey(b);
    RegDeleteKeyW(HKEY_LOCAL_MACHINE, bpath);
}
static void restore_all(void) {
    HKEY b; WCHAR devs[32][128]; int nd = 0;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, BACKUP_KEY, 0, KEY_READ, &b)) return;
    for (DWORD i = 0; nd < 32; i++) { DWORD n = 128; if (RegEnumKeyExW(b, i, devs[nd], &n, NULL, NULL, NULL, NULL)) break; nd++; }
    RegCloseKey(b);
    for (int i = 0; i < nd; i++) restore_device(devs[i]);
}

static int do_uninstall(void) {
    enable_priv(SE_RESTORE_NAME); enable_priv(SE_BACKUP_NAME);
    restore_all();
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, BACKUP_KEY);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Classes\\AudioEngine\\AudioProcessingObjects\\" FOX_CLSID_STR);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Classes\\CLSID\\" FOX_CLSID_STR);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, FOX_REG_KEY);
    restart_audio();
    if (!DeleteFileW(g_dll)) MoveFileExW(g_dll, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
    return 0;
}

// ======================================================================
//  Parte 2 · Estado y ajustes (sin admin)
// ======================================================================
static DWORD g_db = 6;
static BOOL  g_enabled = TRUE, g_installed = FALSE, g_startup = FALSE;
static WCHAR g_devName[256] = L"";

static void load_state(void) {
    DWORD v, n = 4;
    if (!RegGetValueW(HKEY_LOCAL_MACHINE, FOX_REG_KEY, L"GainDb", RRF_RT_REG_DWORD, NULL, &v, &n)) g_db = v > MAX_DB ? MAX_DB : v;
    n = 4; if (!RegGetValueW(HKEY_LOCAL_MACHINE, FOX_REG_KEY, L"Enabled", RRF_RT_REG_DWORD, NULL, &v, &n)) g_enabled = v != 0;
    n = sizeof g_devName; g_devName[0] = 0;
    RegGetValueW(HKEY_LOCAL_MACHINE, FOX_REG_KEY, L"DeviceName", RRF_RT_REG_SZ, NULL, g_devName, &n);
    HKEY b; g_installed = FALSE;
    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, BACKUP_KEY, 0, KEY_READ, &b)) {
        WCHAR nm[128]; DWORD nn = 128;
        for (DWORD i = 0; !RegEnumKeyExW(b, i, nm, &nn, NULL, NULL, NULL, NULL); i++, nn = 128)
            if (nm[0] == L'{') g_installed = TRUE;
        RegCloseKey(b);
    }
    g_installed = g_installed && GetFileAttributesW(g_dll) != INVALID_FILE_ATTRIBUTES;
    n = 0; g_startup = !RegGetValueW(HKEY_CURRENT_USER, RUN_KEY, L"FoxEngine", RRF_RT_REG_SZ, NULL, NULL, &n);
}
static void save_dw(const WCHAR *name, DWORD v) {
    HKEY k;
    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, FOX_REG_KEY, 0, KEY_SET_VALUE, &k)) { set_dw(k, name, v); RegCloseKey(k); }
}
static void set_startup(BOOL on) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_SET_VALUE, &k)) return;
    if (on) {
        WCHAR exe[MAX_PATH], cmd[MAX_PATH + 16];
        if (GetFileAttributesW(g_progExe) != INVALID_FILE_ATTRIBUTES) wcscpy(exe, g_progExe);
        else GetModuleFileNameW(NULL, exe, MAX_PATH);
        swprintf(cmd, MAX_PATH + 16, L"\"%ls\" --tray", exe);
        set_sz(k, L"FoxEngine", cmd);
    } else RegDeleteValueW(k, L"FoxEngine");
    RegCloseKey(k);
    g_startup = on;
}
static float mult(DWORD db) { return powf(10.f, db / 20.f); }

// ======================================================================
//  Parte 3 · Interfaz
// ======================================================================
#define WM_TRAY      (WM_APP + 1)
#define HK_UP        1
#define HK_DOWN      2
#define HK_TOGGLE    3
#define W_LOG        420
#define H_LOG        640

static HWND  g_hwnd;
static HICON g_iconBig, g_iconSmall;
static UINT  g_taskbarCreated;
static float g_scale = 1.f;
static BOOL  g_dragging = FALSE, g_busy = FALSE, g_toldTray = FALSE;
static WCHAR g_toast[128] = L"";
static int   g_hover = -1;

static const Color C_BG(255, 17, 16, 20), C_CARD(255, 27, 24, 31), C_TRACK(255, 42, 37, 48),
                   C_TEXT(255, 244, 241, 246), C_SUB(255, 142, 135, 150),
                   C_ORANGE(255, 255, 122, 47), C_MAGENTA(255, 228, 59, 255);

// Geometría (unidades lógicas)
static const float GX = 210, GY = 245, GR = 128, GT = 16;
static const float A0 = 135, SWEEP = 270;
struct Rc { float x, y, w, h; BOOL hit(float px, float py) const { return px >= x && px <= x + w && py >= y && py <= y + h; } };
static const Rc R_POWER = {150, 338, 120, 36};
static const int PRESETS[] = {0, 3, 6, 9, 12};
static Rc presetRc(int i) { return { 210 - (5 * 62 + 4 * 10) / 2.f + i * 72, 410, 62, 34 }; }
static const Rc R_CARD = {20, 470, 380, 78};
static const Rc R_ACTION = {282, 492, 102, 34};
static const Rc R_STARTUP = {20, 560, 380, 44};

// --- utilidades de dibujo ---
static void round_rect(GraphicsPath &p, float x, float y, float w, float h, float r) {
    float d = r * 2;
    p.AddArc(x, y, d, d, 180, 90); p.AddArc(x + w - d, y, d, d, 270, 90);
    p.AddArc(x + w - d, y + h - d, d, d, 0, 90); p.AddArc(x, y + h - d, d, d, 90, 90);
    p.CloseFigure();
}
static void fill_round(Graphics &g, const Rc &r, float rad, const Brush &b) {
    GraphicsPath p; round_rect(p, r.x, r.y, r.w, r.h, rad); g.FillPath(&b, &p);
}
static void text(Graphics &g, const WCHAR *s, float x, float y, float w, float h, float size, int style,
                 const Color &c, StringAlignment ha = StringAlignmentNear, const WCHAR *family = L"Segoe UI") {
    FontFamily ff(family); Font f(&ff, size, style, UnitPixel);
    if (f.GetLastStatus() != Ok) { FontFamily f2(L"Segoe UI"); Font fb(&f2, size, style, UnitPixel); SolidBrush b(c);
        StringFormat sf; sf.SetAlignment(ha); sf.SetLineAlignment(StringAlignmentCenter);
        RectF rc(x, y, w, h); g.DrawString(s, -1, &fb, rc, &sf, &b); return; }
    SolidBrush b(c); StringFormat sf; sf.SetAlignment(ha); sf.SetLineAlignment(StringAlignmentCenter);
    sf.SetFormatFlags(StringFormatFlagsNoWrap); sf.SetTrimming(StringTrimmingEllipsisCharacter);
    RectF rc(x, y, w, h); g.DrawString(s, -1, &f, rc, &sf, &b);
}

// El zorro: geometría limpia, orejas + mejillas blancas.
static void draw_fox(Graphics &g, float x, float y, float s) {
    PointF head[] = { {x + .04f*s, y}, {x + .34f*s, y + .30f*s}, {x + .66f*s, y + .30f*s}, {x + .96f*s, y},
                      {x + .96f*s, y + .48f*s}, {x + .5f*s, y + s}, {x + .04f*s, y + .48f*s} };
    LinearGradientBrush grad(PointF(x, y), PointF(x + s, y + s), C_ORANGE, Color(255, 255, 82, 120));
    g.FillPolygon(&grad, head, 7);
    SolidBrush white(Color(255, 250, 246, 242));
    PointF l[] = { {x + .04f*s, y + .48f*s}, {x + .40f*s, y + .62f*s}, {x + .5f*s, y + s} };
    PointF r[] = { {x + .96f*s, y + .48f*s}, {x + .60f*s, y + .62f*s}, {x + .5f*s, y + s} };
    g.FillPolygon(&white, l, 3); g.FillPolygon(&white, r, 3);
    SolidBrush dark(Color(255, 24, 20, 26));
    g.FillEllipse(&dark, x + .44f*s, y + .88f*s, .12f*s, .1f*s);
    g.FillEllipse(&dark, x + .30f*s, y + .44f*s, .09f*s, .09f*s);
    g.FillEllipse(&dark, x + .61f*s, y + .44f*s, .09f*s, .09f*s);
}

static HICON make_icon(int px) {
    Bitmap bmp(px, px, PixelFormat32bppARGB);
    Graphics g(&bmp); g.SetSmoothingMode(SmoothingModeAntiAlias); g.Clear(Color(0, 0, 0, 0));
    draw_fox(g, px * .06f, px * .1f, px * .88f);
    HICON h = NULL; bmp.GetHICON(&h); return h;
}

static void paint(HDC hdc, int W, int H) {
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bm = CreateCompatibleBitmap(hdc, W, H);
    HGDIOBJ old = SelectObject(mem, bm);
    {
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.Clear(C_BG);
        g.ScaleTransform(g_scale, g_scale);
        BOOL live = g_installed && g_enabled;

        // Halo ambiental detrás del dial
        GraphicsPath halo; halo.AddEllipse(GX - 190, GY - 190, 380.f, 380.f);
        PathGradientBrush hb(&halo);
        Color center(live ? 46 : 18, 255, 90, 60); Color edge(0, 17, 16, 20); INT cnt = 1;
        hb.SetCenterColor(center); hb.SetSurroundColors(&edge, &cnt);
        g.FillPath(&hb, &halo);

        // Cabecera
        draw_fox(g, 22, 22, 26);
        text(g, L"FOX ENGINE", 58, 18, 200, 34, 17, FontStyleBold, C_TEXT);
        text(g, L"by Findekae Studios", 200, 18, 198, 34, 12, FontStyleRegular, C_SUB, StringAlignmentFar);

        // Dial
        RectF arc(GX - GR, GY - GR, GR * 2, GR * 2);
        Pen track(C_TRACK, GT); track.SetStartCap(LineCapRound); track.SetEndCap(LineCapRound);
        g.DrawArc(&track, arc, A0, SWEEP);
        float frac = (float)g_db / MAX_DB;
        if (g_db > 0) {
            LinearGradientBrush lg(PointF(GX - GR, GY + GR), PointF(GX + GR, GY - GR),
                                   live ? C_ORANGE : Color(255, 90, 84, 96), live ? C_MAGENTA : Color(255, 120, 112, 128));
            Pen val(&lg, GT); val.SetStartCap(LineCapRound); val.SetEndCap(LineCapRound);
            g.DrawArc(&val, arc, A0, SWEEP * frac);
        }
        // Marcas cada 3 dB
        Pen tick(Color(255, 70, 64, 78), 2);
        for (int d = 0; d <= MAX_DB; d += 3) {
            float a = (A0 + SWEEP * d / MAX_DB) * 3.14159265f / 180;
            float r1 = GR - GT - 6, r2 = GR - GT - (d % 6 ? 10 : 16);
            g.DrawLine(&tick, GX + cosf(a) * r1, GY + sinf(a) * r1, GX + cosf(a) * r2, GY + sinf(a) * r2);
        }
        // Perilla
        float ka = (A0 + SWEEP * frac) * 3.14159265f / 180;
        float kx = GX + cosf(ka) * GR, ky = GY + sinf(ka) * GR;
        SolidBrush glow(Color(live ? 70 : 30, 255, 122, 47));
        g.FillEllipse(&glow, kx - 18, ky - 18, 36.f, 36.f);
        SolidBrush knob(C_TEXT); g.FillEllipse(&knob, kx - 11, ky - 11, 22.f, 22.f);

        // Lectura central
        WCHAR big[16]; swprintf(big, 16, g_db ? L"+%lu" : L"0", g_db);
        text(g, big, GX - 120, GY - 64, 240, 90, 76, FontStyleBold, C_TEXT, StringAlignmentCenter, L"Segoe UI Variable Display");
        text(g, L"dB", GX - 60, GY + 18, 120, 26, 16, FontStyleRegular, C_SUB, StringAlignmentCenter);
        WCHAR m[48]; swprintf(m, 48, L"× %.1f volumen", mult(g_db));
        text(g, m, GX - 100, GY + 42, 200, 24, 14, FontStyleRegular, live ? C_ORANGE : C_SUB, StringAlignmentCenter);

        // Botón de encendido
        {
            SolidBrush pb(g_enabled ? Color(255, 52, 30, 30) : C_CARD);
            fill_round(g, R_POWER, 18, pb);
            if (g_enabled) { Pen ring(C_ORANGE, 1.5f); GraphicsPath p; round_rect(p, R_POWER.x, R_POWER.y, R_POWER.w, R_POWER.h, 18); g.DrawPath(&ring, &p); }
            SolidBrush dot(g_enabled ? C_ORANGE : C_SUB);
            g.FillEllipse(&dot, R_POWER.x + 18, R_POWER.y + 13, 10.f, 10.f);
            text(g, g_enabled ? L"ACTIVO" : L"APAGADO", R_POWER.x + 32, R_POWER.y, R_POWER.w - 40, R_POWER.h, 13,
                 FontStyleBold, g_enabled ? C_TEXT : C_SUB);
        }

        // Presets
        for (int i = 0; i < 5; i++) {
            Rc r = presetRc(i); BOOL sel = (DWORD)PRESETS[i] == g_db;
            if (sel) { LinearGradientBrush lb(PointF(r.x, r.y), PointF(r.x + r.w, r.y + r.h), C_ORANGE, C_MAGENTA); fill_round(g, r, 17, lb); }
            else { SolidBrush b(g_hover == 10 + i ? Color(255, 40, 35, 46) : C_CARD); fill_round(g, r, 17, b); }
            WCHAR t[8]; swprintf(t, 8, PRESETS[i] ? L"+%d" : L"0", PRESETS[i]);
            text(g, t, r.x, r.y, r.w, r.h, 14, FontStyleBold, sel ? Color(255, 20, 14, 18) : C_TEXT, StringAlignmentCenter);
        }

        // Tarjeta del motor
        { SolidBrush cb(C_CARD); fill_round(g, R_CARD, 16, cb); }
        SolidBrush st(g_installed ? Color(255, 80, 220, 140) : Color(255, 255, 170, 60));
        g.FillEllipse(&st, R_CARD.x + 18, R_CARD.y + 23, 9.f, 9.f);
        text(g, g_busy ? L"Trabajando…" : g_installed ? L"Motor activo" : L"Motor no instalado",
             R_CARD.x + 36, R_CARD.y + 12, 230, 30, 15, FontStyleBold, C_TEXT);
        WCHAR sub[300];
        if (g_installed) swprintf(sub, 300, L"En %ls", g_devName[0] ? g_devName : L"tu salida de audio");
        else wcscpy(sub, L"Instálalo en la salida donde escuchas");
        text(g, sub, R_CARD.x + 18, R_CARD.y + 40, 242, 26, 12.5f, FontStyleRegular, C_SUB);
        {
            if (g_installed) { SolidBrush ab(g_hover == 2 ? Color(255, 58, 50, 64) : Color(255, 44, 38, 50)); fill_round(g, R_ACTION, 17, ab); }
            else { LinearGradientBrush ab(PointF(R_ACTION.x, 0), PointF(R_ACTION.x + R_ACTION.w, 0), C_ORANGE, C_MAGENTA); fill_round(g, R_ACTION, 17, ab); }
            text(g, g_installed ? L"Quitar" : L"Instalar", R_ACTION.x, R_ACTION.y, R_ACTION.w, R_ACTION.h, 13.5f,
                 FontStyleBold, g_installed ? C_TEXT : Color(255, 20, 14, 18), StringAlignmentCenter);
        }

        // Interruptor de inicio con Windows
        text(g, L"Iniciar con Windows", R_STARTUP.x + 4, R_STARTUP.y, 260, R_STARTUP.h, 14, FontStyleRegular, C_TEXT);
        Rc sw = {R_STARTUP.x + R_STARTUP.w - 50, R_STARTUP.y + 11, 46, 24};
        if (g_startup) { LinearGradientBrush sb(PointF(sw.x, 0), PointF(sw.x + sw.w, 0), C_ORANGE, C_MAGENTA); fill_round(g, sw, 12, sb); }
        else { SolidBrush sb(C_TRACK); fill_round(g, sw, 12, sb); }
        SolidBrush th(C_TEXT); g.FillEllipse(&th, g_startup ? sw.x + sw.w - 21 : sw.x + 3, sw.y + 3, 18.f, 18.f);

        // Pie
        text(g, g_toast[0] ? g_toast : L"Ctrl + Alt + ↑ / ↓  sube o baja el boost   ·   Ctrl + Alt + F  on/off",
             0, H_LOG - 34, W_LOG, 24, 11.5f, FontStyleRegular, g_toast[0] ? C_ORANGE : C_SUB, StringAlignmentCenter);
    }
    BitBlt(hdc, 0, 0, W, H, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old); DeleteObject(bm); DeleteDC(mem);
}

// --- bandeja ---
static void tray(DWORD msg) {
    NOTIFYICONDATAW n = { sizeof n };
    n.hWnd = g_hwnd; n.uID = 1; n.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    n.uCallbackMessage = WM_TRAY; n.hIcon = g_iconSmall;
    swprintf(n.szTip, 128, L"Fox Engine · %ls", !g_installed ? L"no instalado" : g_enabled ? L"" : L"apagado");
    if (g_installed && g_enabled) swprintf(n.szTip, 128, L"Fox Engine · +%lu dB", g_db);
    Shell_NotifyIconW(msg, &n);
}
static void balloon(const WCHAR *title, const WCHAR *msg) {
    NOTIFYICONDATAW n = { sizeof n };
    n.hWnd = g_hwnd; n.uID = 1; n.uFlags = NIF_INFO; n.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON; n.hBalloonIcon = g_iconBig;
    wcsncpy(n.szInfoTitle, title, 63); wcsncpy(n.szInfo, msg, 255);
    Shell_NotifyIconW(NIM_MODIFY, &n);
}

static void refresh(void) { InvalidateRect(g_hwnd, NULL, FALSE); tray(NIM_MODIFY); }

static void set_db(int db) {
    if (db < 0) db = 0; if (db > MAX_DB) db = MAX_DB;
    if ((DWORD)db == g_db) return;
    g_db = db; save_dw(L"GainDb", g_db); refresh();
}
static void set_enabled(BOOL on) { g_enabled = on; save_dw(L"Enabled", on); refresh(); }

static void toast(const WCHAR *t) { wcsncpy(g_toast, t, 127); SetTimer(g_hwnd, 7, 3500, NULL); InvalidateRect(g_hwnd, NULL, FALSE); }

// Ejecuta esta misma app como administrador para instalar / desinstalar.
static int run_elevated(const WCHAR *args) {
    WCHAR self[MAX_PATH]; GetModuleFileNameW(NULL, self, MAX_PATH);
    SHELLEXECUTEINFOW s = { sizeof s };
    s.fMask = SEE_MASK_NOCLOSEPROCESS; s.hwnd = g_hwnd; s.lpVerb = L"runas"; s.lpFile = self; s.lpParameters = args; s.nShow = SW_HIDE;
    if (!ShellExecuteExW(&s) || !s.hProcess) return -1;
    g_busy = TRUE; InvalidateRect(g_hwnd, NULL, FALSE);
    while (MsgWaitForMultipleObjects(1, &s.hProcess, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1) {
        MSG m; while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    DWORD code = 1; GetExitCodeProcess(s.hProcess, &code); CloseHandle(s.hProcess);
    g_busy = FALSE; return (int)code;
}

static void choose_and_install(void) {
    IMMDeviceEnumerator *e = NULL;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void **)&e))) return;
    WCHAR defId[256] = L""; IMMDevice *d;
    if (SUCCEEDED(e->GetDefaultAudioEndpoint(eRender, eConsole, &d))) { LPWSTR id; if (SUCCEEDED(d->GetId(&id))) { wcsncpy(defId, id, 255); CoTaskMemFree(id); } d->Release(); }
    static WCHAR guids[32][64]; int n = 0;
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, L"¿Dónde escuchas tu música?");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    IMMDeviceCollection *c;
    if (SUCCEEDED(e->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &c))) {
        UINT cnt = 0; c->GetCount(&cnt);
        for (UINT i = 0; i < cnt && n < 32; i++) {
            if (FAILED(c->Item(i, &d))) continue;
            LPWSTR id; WCHAR label[300] = L"(sin nombre)";
            if (SUCCEEDED(d->GetId(&id))) {
                const WCHAR *g = wcsrchr(id, L'.'); wcsncpy(guids[n], g ? g + 1 : id, 63);
                BOOL def = !wcscmp(id, defId); CoTaskMemFree(id);
                IPropertyStore *ps;
                if (SUCCEEDED(d->OpenPropertyStore(STGM_READ, &ps))) {
                    PROPVARIANT pv; PropVariantInit(&pv);
                    if (SUCCEEDED(ps->GetValue(PKEY_Device_FriendlyName, &pv)) && pv.vt == VT_LPWSTR)
                        swprintf(label, 300, L"%ls%ls", pv.pwszVal, def ? L"   ★ predeterminada" : L"");
                    PropVariantClear(&pv); ps->Release();
                }
                AppendMenuW(menu, MF_STRING, 100 + n, label); n++;
            }
            d->Release();
        }
        c->Release();
    }
    e->Release();
    RECT wr; GetWindowRect(g_hwnd, &wr);
    POINT pt = { wr.left + (LONG)(R_ACTION.x * g_scale), wr.top + (LONG)((R_ACTION.y + 70) * g_scale) };
    SetForegroundWindow(g_hwnd);
    int pick = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, g_hwnd, NULL);
    DestroyMenu(menu);
    if (pick < 100) return;
    WCHAR args[160]; swprintf(args, 160, L"--install %ls %lu", guids[pick - 100], g_db);
    int r = run_elevated(args);
    load_state();
    if (r == 0) { if (!g_startup) set_startup(TRUE); toast(L"Motor instalado. Ya puedes subir el volumen."); }
    else if (r == 6) toast(L"Instalado. Reinicia el PC para activarlo.");
    else if (r != -1) { WCHAR t[80]; swprintf(t, 80, L"No se pudo instalar (código %d).", r); toast(t); }
    refresh();
}

static void uninstall_flow(void) {
    if (MessageBoxW(g_hwnd, L"¿Quitar Fox Engine y dejar tu audio exactamente como estaba?", L"Fox Engine",
                    MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    int r = run_elevated(L"--uninstall");
    load_state();
    if (r == 0) toast(L"Motor quitado. Tu audio original está restaurado.");
    refresh();
}

static void show_window(void) { ShowWindow(g_hwnd, SW_SHOW); ShowWindow(g_hwnd, SW_RESTORE); SetForegroundWindow(g_hwnd); }

static int db_from_point(float x, float y) {
    float a = atan2f(y - GY, x - GX) * 180 / 3.14159265f;   // -180..180
    float rel = a - A0; while (rel < 0) rel += 360; while (rel >= 360) rel -= 360;
    if (rel > SWEEP) rel = rel - SWEEP < (360 - SWEEP) / 2 ? SWEEP : 0;
    return (int)lroundf(rel / SWEEP * MAX_DB);
}

static LRESULT CALLBACK wndproc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == g_taskbarCreated && g_taskbarCreated) { tray(NIM_ADD); return 0; }
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc); paint(dc, rc.right, rc.bottom);
        EndPaint(h, &ps); return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_DPICHANGED: {
        g_scale = HIWORD(wp) / 96.f; RECT *r = (RECT *)lp;
        SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER);
        return 0;
    }
    case WM_MOUSEMOVE: {
        float x = GET_X_LPARAM(lp) / g_scale, y = GET_Y_LPARAM(lp) / g_scale;
        if (g_dragging) { set_db(db_from_point(x, y)); return 0; }
        int hv = -1;
        for (int i = 0; i < 5; i++) if (presetRc(i).hit(x, y)) hv = 10 + i;
        if (R_ACTION.hit(x, y)) hv = 2;
        if (hv != g_hover) { g_hover = hv; InvalidateRect(h, NULL, FALSE); }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        float x = GET_X_LPARAM(lp) / g_scale, y = GET_Y_LPARAM(lp) / g_scale;
        float dist = hypotf(x - GX, y - GY);
        if (dist > GR - 40 && dist < GR + 30 && y < GY + GR * 0.75f) { g_dragging = TRUE; SetCapture(h); set_db(db_from_point(x, y)); return 0; }
        if (R_POWER.hit(x, y)) { set_enabled(!g_enabled); return 0; }
        for (int i = 0; i < 5; i++) if (presetRc(i).hit(x, y)) { set_db(PRESETS[i]); return 0; }
        if (R_ACTION.hit(x, y) && !g_busy) { g_installed ? uninstall_flow() : choose_and_install(); return 0; }
        if (R_STARTUP.hit(x, y)) { set_startup(!g_startup); InvalidateRect(h, NULL, FALSE); return 0; }
        return 0;
    }
    case WM_LBUTTONUP: if (g_dragging) { g_dragging = FALSE; ReleaseCapture(); } return 0;
    case WM_MOUSEWHEEL: set_db((int)g_db + (GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1 : -1)); return 0;
    case WM_KEYDOWN:
        if (wp == VK_UP || wp == VK_RIGHT) set_db((int)g_db + 1);
        else if (wp == VK_DOWN || wp == VK_LEFT) set_db((int)g_db - 1);
        else if (wp == VK_SPACE) set_enabled(!g_enabled);
        else if (wp == VK_ESCAPE) ShowWindow(h, SW_HIDE);
        return 0;
    case WM_HOTKEY:
        if (wp == HK_UP) set_db((int)g_db + 1);
        else if (wp == HK_DOWN) set_db((int)g_db - 1);
        else if (wp == HK_TOGGLE) set_enabled(!g_enabled);
        if (!IsWindowVisible(h)) {
            WCHAR t[64];
            if (!g_enabled) wcscpy(t, L"Boost apagado"); else swprintf(t, 64, L"Boost +%lu dB  (× %.1f)", g_db, mult(g_db));
            balloon(L"Fox Engine", t);
        }
        return 0;
    case WM_TIMER: if (wp == 7) { KillTimer(h, 7); g_toast[0] = 0; InvalidateRect(h, NULL, FALSE); } return 0;
    case WM_TRAY:
        if (LOWORD(lp) == WM_LBUTTONUP) { IsWindowVisible(h) ? (void)ShowWindow(h, SW_HIDE) : show_window(); }
        else if (LOWORD(lp) == WM_RBUTTONUP) {
            HMENU m = CreatePopupMenu();
            AppendMenuW(m, MF_STRING, 1, L"Abrir Fox Engine");
            AppendMenuW(m, MF_STRING | (g_enabled ? MF_CHECKED : 0), 2, L"Boost activado");
            AppendMenuW(m, MF_SEPARATOR, 0, NULL);
            AppendMenuW(m, MF_STRING, 3, L"Salir");
            POINT p; GetCursorPos(&p); SetForegroundWindow(h);
            int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY, p.x, p.y, 0, h, NULL);
            DestroyMenu(m);
            if (c == 1) show_window(); else if (c == 2) set_enabled(!g_enabled); else if (c == 3) DestroyWindow(h);
        }
        return 0;
    case WM_CLOSE:
        ShowWindow(h, SW_HIDE);
        if (!g_toldTray) { g_toldTray = TRUE; balloon(L"Fox Engine sigue activo", L"Está en la bandeja, junto al reloj. Clic derecho → Salir para cerrarlo."); }
        return 0;
    case WM_DESTROY:
        tray(NIM_DELETE); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR cmd, int) {
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    int argc; LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    // Modos elevados (los lanza la propia app)
    if (argc >= 3 && !wcscmp(argv[1], L"--install")) return do_install(argv[2], argc >= 4 ? _wtoi(argv[3]) : 6);
    if (argc >= 2 && !wcscmp(argv[1], L"--uninstall")) return do_uninstall();
    BOOL startHidden = argc >= 2 && !wcscmp(argv[1], L"--tray");

    HANDLE mtx = CreateMutexW(NULL, TRUE, L"Findekae.FoxEngine.App");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND other = FindWindowW(L"FindekaeFoxEngine", NULL);
        if (other) { ShowWindow(other, SW_SHOW); ShowWindow(other, SW_RESTORE); SetForegroundWindow(other); }
        return 0;
    }

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    ULONG_PTR gdiTok; GdiplusStartupInput gsi; GdiplusStartup(&gdiTok, &gsi, NULL);
    load_state();
    if (g_startup) set_startup(TRUE);   // mantiene la ruta al día

    g_iconBig = make_icon(48); g_iconSmall = make_icon(32);
    WNDCLASSEXW wc = { sizeof wc };
    wc.lpfnWndProc = wndproc; wc.hInstance = inst; wc.lpszClassName = L"FindekaeFoxEngine";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hIcon = g_iconBig; wc.hIconSm = g_iconSmall;
    RegisterClassExW(&wc);

    UINT dpi = GetDpiForSystem(); g_scale = dpi / 96.f;
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r = {0, 0, (LONG)(W_LOG * g_scale), (LONG)(H_LOG * g_scale)};
    AdjustWindowRectExForDpi(&r, style, FALSE, 0, dpi);
    int ww = r.right - r.left, wh = r.bottom - r.top;
    g_hwnd = CreateWindowExW(0, wc.lpszClassName, L"Fox Engine", style,
                             (GetSystemMetrics(SM_CXSCREEN) - ww) / 2, (GetSystemMetrics(SM_CYSCREEN) - wh) / 2,
                             ww, wh, NULL, NULL, inst, NULL);
    UINT wdpi = GetDpiForWindow(g_hwnd);
    if (wdpi && wdpi != dpi) {
        g_scale = wdpi / 96.f; RECT r2 = {0, 0, (LONG)(W_LOG * g_scale), (LONG)(H_LOG * g_scale)};
        AdjustWindowRectExForDpi(&r2, style, FALSE, 0, wdpi);
        SetWindowPos(g_hwnd, NULL, 0, 0, r2.right - r2.left, r2.bottom - r2.top, SWP_NOMOVE | SWP_NOZORDER);
    }
    BOOL dark = TRUE; DwmSetWindowAttribute(g_hwnd, 20, &dark, sizeof dark);
    COLORREF cap = RGB(17, 16, 20); DwmSetWindowAttribute(g_hwnd, 35, &cap, sizeof cap);
    DWORD corner = 2; DwmSetWindowAttribute(g_hwnd, 33, &corner, sizeof corner);

    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    tray(NIM_ADD);
    RegisterHotKey(g_hwnd, HK_UP, MOD_CONTROL | MOD_ALT, VK_UP);
    RegisterHotKey(g_hwnd, HK_DOWN, MOD_CONTROL | MOD_ALT, VK_DOWN);
    RegisterHotKey(g_hwnd, HK_TOGGLE, MOD_CONTROL | MOD_ALT, 'F');

    if (!startHidden) show_window();
    else g_toldTray = TRUE;

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); }
    GdiplusShutdown(gdiTok);
    CloseHandle(mtx);
    CoUninitialize();
    (void)cmd;
    return 0;
}
