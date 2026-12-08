# Findekae Studios — "El rastro del zorro"

Reel de motion graphics · 9:16 · 1080×1920 · 15 s · 30 fps

Una línea de luz naranja recorre toda la pieza y se convierte en cada servicio:
**corte de pantalla → visor de cámara → curva bezier → línea de tiempo → teléfono → barrido → Iván → logo**.

## Archivos

| Archivo | Qué es |
|---|---|
| `index.html` | La animación + el reproductor (loop, reiniciar, barra de tiempo por escena, frame a frame, safe zones) |
| `export.mjs` | Exporta el MP4 a 1080×1920 (navegador headless + ffmpeg) |
| `rastro-del-zorro.mp4` | Render final (H.264, yuv420p, faststart) |
| `assets/` | `ivan.png`, `ivan-happy.png` (parpadeo), `logo-white.png` (cierre), `logo.png`, fuentes Anton y Space Grotesk locales |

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
(porque `file://` bloquea leer el canvas), renderiza los 450 frames uno por uno y los pasa por un pipe a ffmpeg. No graba la pantalla
en tiempo real, así que el video sale perfecto aunque la máquina sea lenta.

## Dónde ajustar

En `index.html`, todos los tiempos están en segundos dentro de cada función `sceneN()`. Los colores están en las constantes
`BG, V1, V2, LILA, OR`. Las cajas de texto respetan las safe zones de Instagram (150 px arriba, 250 px abajo y 60 px a los lados).
Actívalas con **S** para comprobarlo.
