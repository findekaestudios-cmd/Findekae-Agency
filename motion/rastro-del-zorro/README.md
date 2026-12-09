# Findekae Studios — "Prepara tus redes para el 2027"

Reel navideño de motion graphics · 9:16 · 1080×1920 · 20 s · 30 fps

**Guion:** HOOK "TU COMPETENCIA YA ESTÁ LISTA PARA EL 2027" → "¿Y TÚ?" → Y EL AÑO NUEVO YA LLEGA 2026→2027 (barra de carga) → ¿TUS REDES ESTÁN LISTAS? → Iván: PREPARA TUS REDES PARA EL 2027 → SOMOS UNA AGENCIA CREATIVA → servicios → Iván sonriendo: ¡FELIZ 2027! → logo + AUDAZMENTE CREATIVOS + @findekaestudios

Una línea de luz naranja recorre toda la pieza y se convierte en cada servicio:
**corte de pantalla → barra de carga → aro de Iván → visor de cámara → curva bezier → línea de tiempo → teléfono → barrido → Iván → logo**.

## Archivos

| Archivo | Qué es |
|---|---|
| `index.html` | La animación + el reproductor (loop, reiniciar, barra de tiempo por escena, frame a frame, safe zones) |
| `export.mjs` | Exporta el MP4 a 1080×1920 (navegador headless + ffmpeg) |
| `findekae-prepara-2027.mp4` | Render mudo (master de imagen, 20 s) |
| `findekae-prepara-2027-audio.mp4` | **Final para publicar**: imagen + voz + música + SFX (20,8 s, AAC 192k, −14 LUFS objetivo) |
| `audio/` | Voz de Iván (`vo*.wav`, Higgsfield seed_audio), música (`music.mp3`, ElevenLabs) y efectos (`sfx_*.mp3`) |
| `mix-audio.sh` | Mezcla el audio sobre el MP4 mudo |
| `assets/ivan-anim/` | Animación de Iván generada con Higgsfield (Seedance 2.5, image-to-video sobre croma verde), recortada con chroma key a WebP con alfa: `intro/` (salta y saluda) y `outro/` (ríe y guiña) |
| `assets/` | `ivan.png` (intro), `ivan-happy.png` (cierre sonriendo), `logo-white.png` (cierre), `logo.png`, fuentes Anton y Space Grotesk locales |

## Ver la animación

Abre `index.html` en Chrome. Atajos: **Espacio** play/pausa · **← →** frame a frame · **R** reiniciar · **S** safe zones · **L** loop.
Haz clic en el nombre de una escena, sobre la barra, para saltar a ella.

## Exportar a MP4

Necesitas Node 18+ y ffmpeg.

```bash
npm i playwright && npx playwright install chromium
```

```bash
node export.mjs
```

Si prefieres Puppeteer (`npm i puppeteer`), el script lo usa automáticamente cuando no encuentra Playwright.
Opciones: `--out reel.mp4` cambia el nombre de salida, y `--frames 60,210,420` guarda solo esos PNG en `./frames` para revisarlos.

Cómo funciona: cada fotograma es una función pura del tiempo (`FDK.render(t)`). El script levanta un servidor local
(porque `file://` bloquea leer el canvas), renderiza los 600 frames uno por uno y los pasa por un pipe a ffmpeg. No graba la pantalla
en tiempo real, así que el video sale perfecto aunque la máquina sea lenta.

## Audio

```bash
./mix-audio.sh
```

Toma `findekae-prepara-2027.mp4` y genera `findekae-prepara-2027-audio.mp4`. Las listas `VO` y `SFX` del script definen recorte, velocidad y posición de cada clip. La música baja sola cuando habla Iván (sidechain), y el cartel final se sostiene 0,8 s para cerrar la última frase.

## Dónde ajustar

En `index.html`, todos los tiempos están en segundos dentro de cada función `sceneN()`. Los colores están en las constantes
`BG, V1, V2, LILA, OR`. Las cajas de texto respetan las safe zones de Instagram (150 px arriba, 250 px abajo y 60 px a los lados).
Actívalas con **S** para comprobarlo.
