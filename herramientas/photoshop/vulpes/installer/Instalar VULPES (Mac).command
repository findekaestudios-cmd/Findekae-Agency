#!/bin/bash
# VULPES · Instalador para macOS · Creado por Findekae Studios
cd "$(dirname "$0")"
clear
echo ""
echo "  =========================================================="
echo "    V U L P E S   ·   Creado por Findekae Studios"
echo "    Instalador para Adobe Photoshop"
echo "  =========================================================="
echo ""
CCX=$(ls VULPES-*.ccx 2>/dev/null | tail -1)
UPIA="/Library/Application Support/Adobe/Adobe Desktop Common/RemoteComponents/UPI/UnifiedPluginInstallerAgent/UnifiedPluginInstallerAgent.app/Contents/MacOS/UnifiedPluginInstallerAgent"
if [ -z "$CCX" ]; then echo "  [X] No encuentro VULPES-x.x.x.ccx junto al instalador."; read -n 1 -s -r -p "  Pulsa una tecla para cerrar."; exit 1; fi
if [ ! -x "$UPIA" ]; then echo "  [X] No encuentro el instalador de Adobe. Instala o actualiza Creative Cloud."; read -n 1 -s -r -p "  Pulsa una tecla para cerrar."; exit 1; fi
while pgrep -xq "Adobe Photoshop" || pgrep -fq "Adobe Photoshop.*\.app/Contents/MacOS"; do
  echo "  [!] Photoshop está abierto. Ciérralo y pulsa una tecla..."; read -n 1 -s -r
done
"$UPIA" --remove "VULPES" >/dev/null 2>&1
OUT=$("$UPIA" --install "$PWD/$CCX" 2>&1); RC=$?
echo "$OUT"; echo ""
if [ $RC -eq 0 ] || echo "$OUT" | grep -qi "success"; then
  echo "  [OK] VULPES instalado. Abre Photoshop > menú Plugins > VULPES."
else
  echo "  [X] La instalación no se completó (código $RC). Envía una captura a Findekae Studios."
fi
echo ""; read -n 1 -s -r -p "  Pulsa una tecla para cerrar."
