@echo off
:: Mantiene Photoshop (y sus WebView2) fuera del modo eficiencia mientras esta ventana siga abierta.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0QuitarModoEficiencia.ps1" -Name Photoshop -Watch
