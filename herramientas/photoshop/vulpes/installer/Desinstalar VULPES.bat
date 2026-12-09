@echo off
chcp 65001 >nul
title VULPES · Desinstalador · Findekae Studios
set "SUB=Adobe\Adobe Desktop Common\RemoteComponents\UPI\UnifiedPluginInstallerAgent\UnifiedPluginInstallerAgent.exe"
set "UPIA=%ProgramFiles%\Common Files\%SUB%"
if not exist "%UPIA%" set "UPIA=%CommonProgramFiles%\%SUB%"
echo.
echo   Desinstalando VULPES...
echo.
"%UPIA%" /remove "VULPES"
echo.
echo   Listo. Pulsa una tecla para cerrar.
pause >nul
