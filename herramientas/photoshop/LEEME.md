# Findekae Export · Photoshop

Un solo panel para dos tareas: **exportar sin metadatos de IA** y **exportar carruseles por sectores**.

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

## Límites
- Elimina **metadatos**. No elimina marcas de agua invisibles incrustadas en los píxeles (algunos generadores las usan).
- Algunas plataformas exigen declarar el contenido generado con IA aunque el archivo no lleve metadatos; esa etiqueta se marca al publicar.
