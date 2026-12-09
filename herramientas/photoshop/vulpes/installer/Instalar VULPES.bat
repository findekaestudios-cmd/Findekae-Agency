@echo off
chcp 65001 >nul
setlocal EnableExtensions
title VULPES · Instalador · Findekae Studios
color 0F

echo.
echo   ==========================================================
echo     V U L P E S   ·   Creado por Findekae Studios
echo     Instalador para Adobe Photoshop
echo   ==========================================================
echo.

rem --- 1. Buscar el plugin (.ccx) junto a este archivo ---
set "CCX="
for %%F in ("%~dp0VULPES-*.ccx") do set "CCX=%%~fF"
if not defined CCX (
  echo   [X] No encuentro el archivo VULPES-x.x.x.ccx junto al instalador.
  echo.
  echo       Si abriste el ZIP con doble clic, primero extraelo:
  echo       clic derecho sobre el ZIP ^> "Extraer todo..." y vuelve a abrir
  echo       "Instalar VULPES" desde la carpeta extraida.
  goto :fin
)

rem --- 2. Buscar el instalador oficial de Adobe (viene con Creative Cloud) ---
set "UPIA="
set "SUB=Adobe\Adobe Desktop Common\RemoteComponents\UPI\UnifiedPluginInstallerAgent\UnifiedPluginInstallerAgent.exe"
if exist "%ProgramFiles%\Common Files\%SUB%" set "UPIA=%ProgramFiles%\Common Files\%SUB%"
if not defined UPIA if exist "%CommonProgramW6432%\%SUB%" set "UPIA=%CommonProgramW6432%\%SUB%"
if not defined UPIA if exist "%CommonProgramFiles%\%SUB%" set "UPIA=%CommonProgramFiles%\%SUB%"
if not defined UPIA (
  echo   [X] No encuentro el instalador de plugins de Adobe.
  echo       Instala o actualiza la app Creative Cloud y vuelve a intentarlo.
  goto :fin
)

rem --- 3. Photoshop debe estar cerrado ---
:check_ps
tasklist /FI "IMAGENAME eq Photoshop.exe" 2>nul | find /I "Photoshop.exe" >nul
if not errorlevel 1 (
  echo   [!] Photoshop esta abierto. Cierralo y pulsa una tecla para continuar...
  pause >nul
  goto :check_ps
)

rem --- 4. Quitar versiones anteriores e instalar ---
echo   Instalando VULPES...
echo   Plugin: %CCX%
echo.
"%UPIA%" /remove "VULPES" >nul 2>&1
set "LOG=%TEMP%\vulpes_install.log"
"%UPIA%" /install "%CCX%" > "%LOG%" 2>&1
set "RC=%ERRORLEVEL%"
type "%LOG%"
echo.

findstr /I /C:"fail" /C:"not installed" "%LOG%" >nul
if not errorlevel 1 goto :err
findstr /I /C:"Successful" /C:"Success" /C:"correctamente" "%LOG%" >nul
if not errorlevel 1 goto :ok
if "%RC%"=="0" goto :ok

echo.
:err
echo   [X] La instalacion no se completo (codigo %RC%).
echo       Abre Photoshop ^> Plugins: si VULPES aparece, ya esta instalado.
echo       Si no aparece, envia una captura de esta ventana a Findekae Studios.
goto :fin

:ok
echo   ==========================================================
echo     [OK] VULPES instalado.
echo.
echo     Abre Photoshop  ^>  menu Plugins  ^>  VULPES
echo     Arrastra el panel a la barra lateral para dejarlo fijo.
echo   ==========================================================

:fin
echo.
echo   Pulsa una tecla para cerrar.
pause >nul
endlocal
