#!/usr/bin/env bash
# Mezcla voz (Higgsfield seed_audio) + música (ElevenLabs) + SFX sobre el MP4 mudo.
# Uso: ./mix-audio.sh [entrada.mp4] [salida.mp4]
set -euo pipefail
cd "$(dirname "$0")"
IN=${1:-findekae-prepara-2027.mp4}; OUT=${2:-findekae-prepara-2027-audio.mp4}; A=audio
# vo: archivo  inicio-recorte  fin-recorte  tempo  posición(s)
VO=(
 "vo0.wav 0.10 2.75 1.40 0.00"   # Tu competencia ya está lista para el 2027
 "vo0.wav 3.52 3.92 1.00 1.90"   # ¿y tú?
 "vo1.wav 0.35 3.38 1.12 2.30"   # El 2027 ya viene. ¿Tus redes están listas?
 "vo2.wav 0.00 1.60 1.00 5.10"   # ¡Prepáralas desde ya!
 "vo3.wav 0.00 1.72 1.15 6.75"   # Somos Findekae Studios,
 "vo3.wav 2.30 3.58 1.15 8.30"   # una agencia creativa.
 "vo4.wav 0.30 1.60 1.00 9.45"   # Producción audiovisual.
 "vo5.wav 1.10 1.64 1.00 11.00"  # Branding.
 "vo6.wav 0.36 1.93 1.00 12.70"  # Animación 2D.
 "vo7.wav 0.37 1.80 1.00 14.60"  # Y contenido que vende.
 "vo8.wav 0.19 2.20 1.15 16.40"  # ¡Feliz 2027!
 "vo9.wav 0.43 1.83 1.18 18.10"  # Findekae Studios.
 "vo9.wav 2.61 3.70 1.18 19.40"  # Audazmente creativos.
)
# sfx: archivo  posición  volumen
SFX=(
 "sfx_slam.mp3 0.00 0.9" "sfx_slam.mp3 0.30 0.8" "sfx_slam.mp3 0.62 0.8"
 "sfx_laser.mp3 1.20 0.7" "sfx_slam.mp3 1.36 1.0" "sfx_whip.mp3 2.15 0.6"
 "sfx_tick.mp3 3.55 0.7" "sfx_whip.mp3 4.85 0.5" "sfx_pop.mp3 4.96 0.8"
 "sfx_whip.mp3 6.95 0.6" "sfx_whip.mp3 10.55 0.5" "sfx_whip.mp3 12.45 0.5"
 "sfx_whip.mp3 14.35 0.5" "sfx_pop.mp3 16.42 0.8" "sfx_sparkle.mp3 17.95 0.8"
)
DUR=20.8   # 20 s de imagen + 0.8 s de cartel final sostenido para cerrar la voz
args=(-y -i "$IN" -i "$A/music.mp3"); fc=""; n=2; vl=""; sl=""
for e in "${VO[@]}"; do set -- $e
  args+=(-i "$A/$1"); ms=$(awk "BEGIN{print int($5*1000)}")
  fc+="[$n:a]atrim=$2:$3,asetpts=N/SR/TB,atempo=$4,afade=t=in:d=0.02,areverse,afade=t=in:d=0.04,areverse,aformat=sample_rates=48000:channel_layouts=stereo,adelay=$ms:all=1[v$n];"
  vl+="[v$n]"; n=$((n+1)); done
for e in "${SFX[@]}"; do set -- $e
  args+=(-i "$A/$1"); ms=$(awk "BEGIN{print int($2*1000)}")
  fc+="[$n:a]aformat=sample_rates=48000:channel_layouts=stereo,volume=$3,adelay=$ms:all=1[s$n];"
  sl+="[s$n]"; n=$((n+1)); done
nv=${#VO[@]}; ns=${#SFX[@]}
fc+="${vl}amix=inputs=$nv:normalize=0,highpass=f=80,acompressor=threshold=-18dB:ratio=3:attack=5:release=80,volume=1.6,apad,asplit=2[vo][key];"
fc+="${sl}amix=inputs=$ns:normalize=0,apad[sfx];"
fc+="[1:a]aformat=sample_rates=48000:channel_layouts=stereo,volume=0.55,apad,atrim=0:$DUR,afade=t=out:st=$(awk "BEGIN{print $DUR-1.2}"):d=1.2[mus];"
fc+="[mus][key]sidechaincompress=threshold=0.03:ratio=6:attack=15:release=250[duck];"
fc+="[duck][vo][sfx]amix=inputs=3:normalize=0:duration=first,atrim=0:$DUR,loudnorm=I=-14:TP=-1:LRA=9[a];"
fc+="[0:v]tpad=stop_mode=clone:stop_duration=0.8[v]"
ffmpeg "${args[@]}" -filter_complex "$fc" -map "[v]" -map "[a]" \
  -c:v libx264 -preset slow -crf 17 -tune grain -pix_fmt yuv420p -r 30 \
  -c:a aac -b:a 192k -ar 48000 -movflags +faststart -t $DUR "$OUT"
echo "OK -> $OUT"
