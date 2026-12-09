# VULPES · Creado por Findekae Studios
**Corta. Limpia. Verifica.** Panel para Photoshop: exporta carruseles y retículas editoriales sin metadatos de IA.

© 2026 Findekae Studios. Todos los derechos reservados. Software propietario: ver `plugin/LICENSE.txt`.

## Instalar
**Opción A, instalador:** haz doble clic en `dist/VULPES-1.1.1.ccx`. Creative Cloud lo instala y avisa de que no viene del Marketplace: acepta.
**Opción B, si el doble clic falla:** abre *UXP Developer Tool* (desde Creative Cloud), pulsa **Add Plugin**, elige `plugin/manifest.json` y luego **Load**.

Después, en Photoshop: **Plugins › VULPES**. Arrastra el panel a la barra lateral y queda fijo.
Requisito: Photoshop 2023 (v24.4) o posterior, incluida la Beta.

## Qué hace
| Función | Detalle |
|---|---|
| **Sectores** | Detecta los sectores del PSD y exporta cada uno en orden de lectura (`nombre_01…`). |
| **Cuadrícula** | Filas × columnas (hasta 50×50). Atajos 1×3, 1×5, 1×10, 3×3, 10×10 y ⇄ para girar. Nombres `nombre_F01-C01` (fila-columna) para maquetación editorial. Sin huecos: si la medida no divide exacta, reparte el píxel sobrante. |
| **Marcar guías** | Dibuja la cuadrícula como guías en el documento. Con *Sectores a partir de guías* de Photoshop la conviertes en sectores. |
| **Completa** | La imagen entera, limpia. |
| **Limpieza total** | Borra C2PA / Content Credentials, XMP (incluidas las etiquetas de IA), EXIF, IPTC, miniaturas, comentarios y prompts. Conserva solo el perfil de color. Los píxeles quedan idénticos. Verifica cada archivo al terminar. |
| **Detectar IA** | Firmas de IA en metadatos (Firefly, ChatGPT/DALL·E, Gemini/Imagen, Midjourney, Stable Diffusion, ComfyUI, FLUX…). Marca de agua invisible de Stable Diffusion en píxeles. Lista los objetos inteligentes, posible origen. |
| **Limpiar archivos** | Limpia JPG/PNG sueltos sin abrirlos, por ejemplo un logo hecho con IA *antes* de colocarlo en el PSD. |

El documento original nunca se modifica. La carpeta de destino y las preferencias se recuerdan.

**Motor rápido (v1.1):** con *sRGB para redes* activado, VULPES lee los píxeles de cada pieza directamente del documento y codifica el JPG/PNG dentro del plugin. No duplica, aplana ni recorta el PSD, y los archivos nacen sin metadatos (solo cabecera y perfil sRGB). Unas 10 veces más rápido. Con sRGB desactivado, o en piezas de más de 50 MP, usa el método clásico de Photoshop y limpia después.
El botón de exportar se convierte en **CANCELAR** mientras trabaja.

Componentes de terceros: codificador JPEG basado en *jpeg-js* (BSD-3-Clause) y compresión *pako* (MIT/Zlib). Licencias en `plugin/lib/vendor/`.

## Cómo funciona la limpieza
Los metadatos son del **archivo**, no de una capa. Si colocas en el PSD un logo generado con IA, el documento entero hereda su rastro. Al exportar, VULPES descarta todo lo que no sea imagen: el archivo final sale limpio, lo detecte el análisis o no.
**Recomendado:** pasa los assets de IA por *Limpiar archivos* antes de colocarlos, y el PSD tampoco quedará marcado.

**Límite:** Google SynthID y Adobe TrustMark viven en los píxeles. Ningún plugin las lee: solo el detector de su fabricante. Limpiar metadatos no las toca.

## Desarrollo
- `plugin/`: código del panel (UXP, sin dependencias).
- `tests/test-lib.js`: pruebas de limpieza, marca de agua y cuadrícula.
- `dev/preview.html`: vista previa del panel en el navegador.
- Reempaquetar: `cd plugin && zip -qr -X ../dist/VULPES-x.y.z.ccx . -x ".*"`
