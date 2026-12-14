#!/bin/sh
# Compila Fox Engine con MinGW-w64 (x86_64-w64-mingw32-g++).
set -e
cd "$(dirname "$0")"
x86_64-w64-mingw32-g++ -O2 -s -shared -static -static-libgcc -static-libstdc++ -fno-exceptions -o FoxEngine.dll FoxEngine.cpp FoxEngine.def -lole32 -ladvapi32 -luuid
x86_64-w64-mingw32-windres app.rc -O coff -o app.res
x86_64-w64-mingw32-g++ -O2 -s -municode -mwindows -static -static-libgcc -static-libstdc++ -o ../FoxEngine.exe FoxEngineApp.cpp app.res -lgdiplus -lole32 -ladvapi32 -luuid -lshell32 -ldwmapi -luser32 -lgdi32
