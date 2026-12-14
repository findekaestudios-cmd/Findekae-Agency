@echo off
:: Doble clic = quitar el modo eficiencia a TODO, una vez.
:: Tambien acepta argumentos:  QuitarModoEficiencia.bat -Name Photoshop -Watch
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0QuitarModoEficiencia.ps1" %*
pause
