#!/bin/bash
# Empaqueta VULPES: .ccx + ZIP con instalador de doble clic para Windows y Mac.
set -e
cd "$(dirname "$0")"
V=$(python3 -c "import json;print(json.load(open('plugin/manifest.json'))['version'])")
rm -f dist/*.ccx dist/*.zip
(cd plugin && zip -qr -X "../dist/VULPES-$V.ccx" . -x ".*")
T=$(mktemp -d)
mkdir -p "$T/VULPES-$V-Windows" "$T/VULPES-$V-Mac"
cp "dist/VULPES-$V.ccx" installer/*.bat installer/LEEME.txt "$T/VULPES-$V-Windows/"
cp "dist/VULPES-$V.ccx" "installer/Instalar VULPES (Mac).command" installer/LEEME.txt "$T/VULPES-$V-Mac/"
(cd "$T" && zip -qr "$OLDPWD/dist/VULPES-$V-Windows.zip" "VULPES-$V-Windows" && zip -qr "$OLDPWD/dist/VULPES-$V-Mac.zip" "VULPES-$V-Mac")
# Paquete único: Windows + Mac
U="$T/VULPES-$V"
mkdir -p "$U/Windows" "$U/Mac"
cp "dist/VULPES-$V.ccx" installer/*.bat "$U/Windows/"
cp "dist/VULPES-$V.ccx" "installer/Instalar VULPES (Mac).command" "$U/Mac/"
cp installer/LEEME.txt plugin/LICENSE.txt "$U/"
(cd "$T" && zip -qr "$OLDPWD/dist/VULPES-$V.zip" "VULPES-$V")
rm -rf "$T"
echo "VULPES $V empaquetado en dist/"
