/* © 2026 Findekae Studios. Todos los derechos reservados. VULPES — software propietario. */
/* VULPES · codificación directa JPG / PNG desde píxeles.
 * Los archivos nacen limpios: solo cabecera, perfil sRGB e imagen. */
const jpegEncode = require("./vendor/jpeg-encoder.js");
const pako = require("./vendor/pako_deflate.min.js");
const SRGB_B64 = require("./srgb-icc.js");

function b64ToBytes(b64) {
  const map = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  const clean = b64.replace(/=+$/, "");
  const out = new Uint8Array(Math.floor(clean.length * 3 / 4));
  let buf = 0, bits = 0, o = 0;
  for (let i = 0; i < clean.length; i++) {
    buf = (buf << 6) | map.indexOf(clean[i]);
    bits += 6;
    if (bits >= 8) { bits -= 8; out[o++] = (buf >> bits) & 0xff; }
  }
  return out;
}
const SRGB_ICC = b64ToBytes(SRGB_B64);

/** Calidad de Photoshop (0–12) → calidad JPEG (0–100). */
function psQualityToJpeg(q) {
  return { 12: 97, 11: 94, 10: 90, 9: 86, 8: 82 }[q] || Math.max(40, Math.min(97, Math.round(q * 8)));
}

function jpg(data, width, height, comps, psQuality) {
  return jpegEncode({ data, width, height, components: comps, icc: SRGB_ICC }, psQualityToJpeg(psQuality)).data;
}

// --- PNG ---
const CRC_TABLE = (() => {
  const t = new Uint32Array(256);
  for (let n = 0; n < 256; n++) {
    let c = n;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    t[n] = c >>> 0;
  }
  return t;
})();

function crc32(bytes) {
  let c = 0xffffffff;
  for (let i = 0; i < bytes.length; i++) c = CRC_TABLE[(c ^ bytes[i]) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}

function chunk(type, body) {
  const out = new Uint8Array(12 + body.length);
  const dv = new DataView(out.buffer);
  dv.setUint32(0, body.length);
  for (let i = 0; i < 4; i++) out[4 + i] = type.charCodeAt(i);
  out.set(body, 8);
  dv.setUint32(8 + body.length, crc32(out.subarray(4, 8 + body.length)));
  return out;
}

function png(data, width, height, comps) {
  const stride = width * comps;
  // Filtro "Sub" por fila: buena compresión con coste mínimo.
  const raw = new Uint8Array((stride + 1) * height);
  for (let y = 0; y < height; y++) {
    const o = y * (stride + 1), s = y * stride;
    raw[o] = 1;
    for (let x = 0; x < stride; x++) {
      raw[o + 1 + x] = (data[s + x] - (x >= comps ? data[s + x - comps] : 0)) & 0xff;
    }
  }
  const ihdr = new Uint8Array(13);
  const dv = new DataView(ihdr.buffer);
  dv.setUint32(0, width); dv.setUint32(4, height);
  ihdr[8] = 8; ihdr[9] = comps === 4 ? 6 : 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
  const parts = [
    new Uint8Array([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    chunk("IHDR", ihdr),
    chunk("sRGB", new Uint8Array([0])),
    chunk("IDAT", pako.deflate(raw, { level: 6 })),
    chunk("IEND", new Uint8Array(0))
  ];
  let total = 0;
  for (const p of parts) total += p.length;
  const out = new Uint8Array(total);
  let o = 0;
  for (const p of parts) { out.set(p, o); o += p.length; }
  return out;
}

/** Coloca un bloque de píxeles recortado (Photoshop omite bordes vacíos) en un lienzo del tamaño pedido. */
function place(src, srcBounds, want, comps, fill) {
  const w = want.right - want.left, h = want.bottom - want.top;
  const sw = srcBounds.right - srcBounds.left, sh = srcBounds.bottom - srcBounds.top;
  if (srcBounds.left === want.left && srcBounds.top === want.top && sw === w && sh === h) return src;
  const out = new Uint8Array(w * h * comps);
  if (fill) out.fill(fill);
  const dx = srcBounds.left - want.left, dy = srcBounds.top - want.top;
  for (let y = 0; y < sh; y++) {
    const ty = y + dy;
    if (ty < 0 || ty >= h) continue;
    const x0 = Math.max(0, -dx), x1 = Math.min(sw, w - dx);
    if (x1 <= x0) continue;
    out.set(src.subarray((y * sw + x0) * comps, (y * sw + x1) * comps), (ty * w + x0 + dx) * comps);
  }
  return out;
}

module.exports = { jpg, png, place, psQualityToJpeg };
