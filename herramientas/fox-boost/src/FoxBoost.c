/*
 * Findekae Studios · FOX BOOST
 * Sube el volumen de TODO Windows por encima del 100 % usando el motor Equalizer APO.
 * Teclas:  + / -  = ±1 dB   |   0 = apagar   |   Q = salir (el boost se queda activo)
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <conio.h>
#include <wchar.h>

#define MAX_DB 15
static WCHAR cfgDir[MAX_PATH], boostFile[MAX_PATH], mainFile[MAX_PATH];

static BOOL find_apo(void) {
    DWORD n = sizeof cfgDir;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\EqualizerAPO", L"ConfigPath",
                     RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, NULL, cfgDir, &n) != ERROR_SUCCESS) {
        wcscpy(cfgDir, L"C:\\Program Files\\EqualizerAPO\\config");
    }
    swprintf(boostFile, MAX_PATH, L"%ls\\fox-boost.txt", cfgDir);
    swprintf(mainFile, MAX_PATH, L"%ls\\config.txt", cfgDir);
    return GetFileAttributesW(cfgDir) != INVALID_FILE_ATTRIBUTES;
}

static BOOL write_utf8(const WCHAR *path, const char *txt, BOOL append) {
    FILE *f = _wfopen(path, append ? L"ab" : L"wb");
    if (!f) return FALSE;
    fputs(txt, f); fclose(f); return TRUE;
}

static void ensure_include(void) {   /* añade nuestra línea sin tocar la config del usuario */
    FILE *f = _wfopen(mainFile, L"rb");
    char buf[65536] = {0};
    if (f) { fread(buf, 1, sizeof buf - 1, f); fclose(f); }
    if (!strstr(buf, "fox-boost.txt"))
        write_utf8(mainFile, "\r\n# Findekae Fox Boost\r\nInclude: fox-boost.txt\r\n", TRUE);
}

static int read_db(void) {
    FILE *f = _wfopen(boostFile, L"rb"); int db = 0; char line[256];
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) if (sscanf(line, "Preamp: %d", &db) == 1) break;
    fclose(f); return db;
}

static BOOL set_db(int db) {
    char txt[128];
    snprintf(txt, sizeof txt, "# Findekae Fox Boost\r\nPreamp: %d dB\r\n", db);
    return write_utf8(boostFile, txt, FALSE);
}

static float pow10f_approx(int db) { float r = 1; for (int i = 0; i < db; i++) r *= 1.122018f; return r; }
static void draw(int db) {
    int pct = (int)(100.0 * pow10f_approx(db) + 0.5);
    wprintf(L"\r  BOOST  [");
    for (int i = 0; i < MAX_DB; i++) wprintf(i < db ? L"█" : L"·");
    wprintf(L"]  +%2d dB  (~%3d %% de volumen)   ", db, pct);
}

int wmain(void) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleTitleW(L"Findekae Studios · Fox Boost");
    wprintf(L"\n  FINDEKAE STUDIOS · FOX BOOST\n  Volumen por encima del 100 %% en todo Windows\n\n");

    if (!find_apo()) {
        wprintf(L"  Falta el motor de audio gratuito \"Equalizer APO\".\n"
                L"  1) Se abrirá la página de descarga. Instálalo.\n"
                L"  2) En el instalador, marca tu salida de audio (Realtek / altavoces / NVIDIA HDMI).\n"
                L"  3) Reinicia Windows y vuelve a abrir Fox Boost.\n\n");
        ShellExecuteW(NULL, L"open", L"https://sourceforge.net/projects/equalizerapo/", NULL, NULL, SW_SHOWNORMAL);
        system("pause"); return 1;
    }

    ensure_include();
    int db = read_db();
    if (!set_db(db)) { wprintf(L"  No pude escribir la configuración. Ejecuta como administrador.\n"); system("pause"); return 1; }

    wprintf(L"  [+] subir   [-] bajar   [0] apagar   [Q] salir (el boost queda activo)\n"
            L"  Consejo: +6 dB ya es el doble de potencia percibida. Más de +10 puede distorsionar.\n\n");
    draw(db);
    for (;;) {
        int c = _getwch();
        if (c == L'+' || c == L'=' || c == 0xE0 + 0x48) { if (db < MAX_DB) db++; }
        else if (c == L'-' || c == L'_') { if (db > 0) db--; }
        else if (c == L'0') db = 0;
        else if (c == L'q' || c == L'Q' || c == 27) break;
        else continue;
        set_db(db); draw(db);
    }
    wprintf(L"\n\n  Listo. Boost fijado en +%d dB.\n", db);
    Sleep(1200);
    return 0;
}
