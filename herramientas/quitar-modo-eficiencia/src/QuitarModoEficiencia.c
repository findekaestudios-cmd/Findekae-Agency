/*
 * Findekae Studios · Quitar Modo Eficiencia (Windows 11)
 *
 *   QuitarModoEficiencia.exe                 -> todos los procesos, vigilando cada 5 s
 *   QuitarModoEficiencia.exe --una-vez       -> todos los procesos, una sola pasada
 *   QuitarModoEficiencia.exe Photoshop Opera -> solo esas apps + sus subprocesos (WebView2...)
 *   QuitarModoEficiencia.exe --intervalo 10  -> cambia la frecuencia de vigilancia
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <wchar.h>

typedef struct { ULONG Version, ControlMask, StateMask; } PPTS;
typedef BOOL (WINAPI *SetProcInfoFn)(HANDLE, int, LPVOID, DWORD);
static SetProcInfoFn pSetProcessInformation;

#define MAXP 8192
static DWORD pid[MAXP], ppid[MAXP];
static WCHAR name[MAXP][MAX_PATH];
static BOOL sel[MAXP];
static int np;

static int disable_eco(DWORD id) {
    HANDLE h = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
    if (!h) return -1;
    PPTS s = { 1, 0x1 /*EXECUTION_SPEED*/, 0 /*apagado*/ };
    int r = pSetProcessInformation(h, 4 /*ProcessPowerThrottling*/, &s, sizeof s) ? 0 : -1;
    if (r == 0 && GetPriorityClass(h) == IDLE_PRIORITY_CLASS) {
        SetPriorityClass(h, NORMAL_PRIORITY_CLASS);
        r = 1;
    }
    CloseHandle(h);
    return r;
}

static void snapshot(void) {
    np = 0;
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W e = { sizeof e };
    if (Process32FirstW(s, &e)) do {
        if (np >= MAXP) break;
        pid[np] = e.th32ProcessID; ppid[np] = e.th32ParentProcessID;
        wcsncpy(name[np], e.szExeFile, MAX_PATH - 1);
        np++;
    } while (Process32NextW(s, &e));
    CloseHandle(s);
}

static void select_targets(int nf, WCHAR **filters) {
    for (int i = 0; i < np; i++) {
        sel[i] = nf == 0 && pid[i] > 4;
        for (int f = 0; f < nf && !sel[i]; f++) {
            WCHAR a[MAX_PATH], b[MAX_PATH];
            wcscpy(a, name[i]); _wcslwr(a);
            wcsncpy(b, filters[f], MAX_PATH - 1); b[MAX_PATH-1] = 0; _wcslwr(b);
            if (wcsstr(a, b)) sel[i] = TRUE;
        }
    }
    if (nf == 0) return;
    for (BOOL added = TRUE; added;) {            /* arrastra descendientes */
        added = FALSE;
        for (int i = 0; i < np; i++) if (!sel[i])
            for (int j = 0; j < np; j++)
                if (sel[j] && pid[j] == ppid[i] && pid[i] != ppid[i]) { sel[i] = added = TRUE; break; }
    }
}

static void pass(int nf, WCHAR **filters, BOOL quiet) {
    int fixed = 0, ok = 0, denied = 0;
    snapshot();
    select_targets(nf, filters);
    for (int i = 0; i < np; i++) if (sel[i]) {
        int r = disable_eco(pid[i]);
        if (r == 1) { fixed++; wprintf(L"  [hoja quitada] %ls (PID %lu)\n", name[i], pid[i]); }
        else if (r == 0) ok++; else denied++;
    }
    if (!quiet || fixed) {
        SYSTEMTIME t; GetLocalTime(&t);
        wprintf(L"%02d:%02d:%02d  Quitados: %d | Aplicados: %d | Sin acceso: %d\n",
                t.wHour, t.wMinute, t.wSecond, fixed, ok, denied);
    }
}

int wmain(int argc, WCHAR **argv) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleTitleW(L"Findekae Studios · Quitar Modo Eficiencia");
    pSetProcessInformation = (SetProcInfoFn)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetProcessInformation");
    if (!pSetProcessInformation) { wprintf(L"Esta versión de Windows no es compatible.\n"); system("pause"); return 1; }

    BOOL once = FALSE; int interval = 5, nf = 0;
    WCHAR *filters[64];
    for (int i = 1; i < argc; i++) {
        if (!_wcsicmp(argv[i], L"--una-vez")) once = TRUE;
        else if (!_wcsicmp(argv[i], L"--intervalo") && i + 1 < argc) interval = _wtoi(argv[++i]);
        else if (nf < 64) filters[nf++] = argv[i];
    }
    if (interval < 1) interval = 5;

    wprintf(L"\n  FINDEKAE STUDIOS · Quitar Modo Eficiencia\n\n");
    if (nf) { wprintf(L"  Objetivo:"); for (int f = 0; f < nf; f++) wprintf(L" %ls", filters[f]); wprintf(L" + subprocesos\n\n"); }
    else wprintf(L"  Objetivo: todos los procesos\n\n");

    pass(nf, filters, FALSE);
    if (once) { system("pause"); return 0; }

    wprintf(L"\n  Vigilando cada %d s. Cierra esta ventana para detener.\n\n", interval);
    for (;;) { Sleep(interval * 1000); pass(nf, filters, TRUE); }
}
