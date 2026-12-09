# Findekae Export · Photoshop

Un solo panel para tres tareas: **exportar sin metadatos de IA**, **exportar carruseles por sectores** y **detectar rastros de IA**.

## Instalar (una vez)
1. Copia `Findekae-Export.jsx` en la carpeta de scripts de Photoshop:
   - **Mac:** `Aplicaciones/Adobe Photoshop 2026/Presets/Scripts/`
   - **Windows:** `C:\Program Files\Adobe\Adobe Photoshop 2026\Presets\Scripts\`
2. Reinicia Photoshop.
3. Ábrelo en **Archivo › Secuencias de comandos › Findekae-Export**.

Atajo recomendado: *Edición › Métodos abreviados de teclado › Menús de aplicación › Archivo › Secuencias de comandos* → asigna, por ejemplo, `Ctrl/Cmd + Alt + E`.

## Uso
| Opción | Qué hace |
|---|---|
| Imagen completa | Exporta el documento entero, limpio. |
| Carrusel por sectores | Detecta los sectores que creaste con la herramienta Sector y exporta cada uno como `nombre_01`, `nombre_02`… en orden de lectura. |
| Carrusel en partes iguales | Sin sectores: divide el lienzo en N slides (p. ej. 5400×1350 → 5 slides de 1080×1350). |
| JPG / PNG + calidad | Formato de salida. PNG conserva la transparencia. |
| Quitar metadatos de IA | Elimina C2PA/Content Credentials, XMP (incl. `DigitalSourceType` de IA), EXIF, IPTC, miniaturas y comentarios. Conserva solo el perfil de color. |
| Convertir a sRGB | Colores correctos en Instagram, TikTok y web. |
| Carpeta | Elige dónde guardar; recuerda la última que usaste. |

Al terminar, el script verifica cada archivo y te confirma que no quedan rastros.
Tu PSD original nunca se toca: trabaja sobre una copia.

## Detectar IA
Botón **Detectar IA…** (abajo a la izquierda). Analiza el documento abierto y su archivo original:

| Qué busca | Cómo |
|---|---|
| Metadatos de IA | C2PA / Content Credentials, XMP `trainedAlgorithmicMedia` (generada) y `compositeWithTrainedAlgorithmicMedia` (Relleno generativo), y firmas de Firefly, Midjourney, DALL·E/OpenAI, Gemini/Imagen, Stable Diffusion, ComfyUI, Automatic1111, Leonardo, Ideogram, FLUX, Runway, Krea, Grok y Meta AI. |
| Marca de agua invisible en píxeles | Decodifica la marca de Stable Diffusion 1.x, 2.x, SDXL y SD 3 (método DWT-DCT de Stability AI y diffusers). Funciona sin internet. |

**Lo que no puede detectar desde Photoshop** (son sistemas cerrados, con detector propio):
- **Google SynthID** (Gemini, Imagen, Nano Banana) → SynthID Detector de Google, o pregúntale a la app de Gemini.
- **Adobe TrustMark / credenciales duraderas** → Adobe Content Authenticity (Inspect).

La marca de Stable Diffusion es frágil: solo sobrevive en el PNG original y desaparece al recortar, redimensionar o guardar en JPEG. Si el resultado sale limpio, no está demostrado que la imagen sea 100 % humana.

## Límites
- Exportar limpio elimina **metadatos**. Las marcas de agua en píxeles no se tocan: el detector solo las señala.
- Algunas plataformas exigen declarar el contenido generado con IA aunque el archivo no lleve metadatos; esa etiqueta se marca al publicar.
