/* © 2026 Findekae Studios. Todos los derechos reservados. VULPES — software propietario. */
/* VULPES · limpieza binaria de metadatos (JPG / PNG).
 * Lista blanca: solo sobreviven los bloques necesarios para ver la imagen
 * y su perfil de color. Todo lo demás (EXIF, XMP, IPTC, C2PA, comentarios,
 * miniaturas, prompts incrustados) se elimina. */
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.VulpesStrip = factory();
})(this, function () {
  function ascii(u8, at, len) {
    let s = "";
    for (let i = 0; i < len && at + i < u8.length; i++) s += String.fromCharCode(u8[at + i]);
    return s;
  }

  function concat(parts) {
    let total = 0;
    for (const p of parts) total += p.length;
    const out = new Uint8Array(total);
    let o = 0;
    for (const p of parts) { out.set(p, o); o += p.length; }
    return out;
  }

  function stripJPEG(u8, keepICC) {
    if (u8.length < 4 || u8[0] !== 0xff || u8[1] !== 0xd8) return null;
    const parts = [u8.subarray(0, 2)];
    let i = 2;
    while (i < u8.length) {
      if (u8[i] !== 0xff) return null;
      const m = u8[i + 1];
      if (m === 0xff) { i++; continue; }
      if (m === 0xda) { parts.push(u8.subarray(i)); break; }          // datos de imagen hasta el final
      if (m === 0xd9) { parts.push(u8.subarray(i, i + 2)); break; }
      if ((m >= 0xd0 && m <= 0xd7) || m === 0x01) { parts.push(u8.subarray(i, i + 2)); i += 2; continue; }
      const end = i + 2 + ((u8[i + 2] << 8) | u8[i + 3]);
      let keep = true;
      if (m >= 0xe0 && m <= 0xef) {
        if (m === 0xe0) keep = ascii(u8, i + 4, 5) === "JFIF\0";
        else if (m === 0xe2) keep = !!keepICC && ascii(u8, i + 4, 12) === "ICC_PROFILE\0";
        else if (m === 0xee) keep = ascii(u8, i + 4, 5) === "Adobe";
        else keep = false;                                              // APP1 EXIF/XMP, APP11 C2PA, APP13 IPTC…
      } else if (m === 0xfe) keep = false;                               // comentarios
      if (keep) parts.push(u8.subarray(i, end));
      i = end;
    }
    return concat(parts);
  }

  const PNG_KEEP = new Set(["IHDR", "PLTE", "IDAT", "IEND", "tRNS", "gAMA", "cHRM", "sRGB",
    "sBIT", "bKGD", "pHYs", "acTL", "fcTL", "fdAT"]);

  function stripPNG(u8, keepICC) {
    const sig = [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a];
    for (let k = 0; k < 8; k++) if (u8[k] !== sig[k]) return null;
    const parts = [u8.subarray(0, 8)];
    let i = 8;
    while (i + 8 <= u8.length) {
      const len = ((u8[i] << 24) >>> 0) + (u8[i + 1] << 16) + (u8[i + 2] << 8) + u8[i + 3];
      const type = ascii(u8, i + 4, 4);
      const end = i + 12 + len;
      if (PNG_KEEP.has(type) || (keepICC && type === "iCCP")) parts.push(u8.subarray(i, end));
      i = end;
      if (type === "IEND") break;
    }
    return concat(parts);
  }

  function strip(u8, ext, keepICC = true) {
    ext = String(ext).toLowerCase();
    if (ext === "png") return stripPNG(u8, keepICC);
    if (ext === "jpg" || ext === "jpeg") return stripJPEG(u8, keepICC);
    return null;
  }

  return { strip, stripJPEG, stripPNG };
});
