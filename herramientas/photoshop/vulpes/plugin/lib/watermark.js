/* © 2026 Findekae Studios. Todos los derechos reservados. VULPES — software propietario. */
/* VULPES · detector de marca de agua invisible de Stable Diffusion.
 * Réplica del decodificador DWT-DCT de la librería invisible-watermark
 * (escala 36, bloque 4, canal U de YUV), que usan Stability AI y diffusers. */
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.VulpesWatermark = factory();
})(this, function () {
  function bytesToBits(str) {
    let bits = "";
    for (let i = 0; i < str.length; i++) bits += str.charCodeAt(i).toString(2).padStart(8, "0");
    return bits;
  }

  const MARKS = [
    { name: "Stable Diffusion XL / SD 3", bits: "101100111110110010010000011110111011000110011110" },
    { name: "Stable Diffusion 1.x", bits: bytesToBits("StableDiffusionV1") },
    { name: "Stable Diffusion 2.x", bits: bytesToBits("SDV2") }
  ];

  const MAX_BLOCKS = 12000;

  /** Filas de píxeles que hacen falta para leer MAX_BLOCKS bloques. */
  function rowsNeeded(width, height) {
    const bc = Math.max(1, Math.floor(width / 8));
    return Math.min(height, 8 * Math.ceil(MAX_BLOCKS / bc) + 8);
  }

  function clamp(v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

  function blockBit(blk) {
    let pos = 1, best = Math.abs(blk[1]);
    for (let k = 2; k < 16; k++) {
      const v = Math.abs(blk[k]);
      if (v > best) { best = v; pos = k; }
    }
    return (Math.abs(blk[pos]) % 36) > 18 ? 1 : 0;
  }

  /** data: píxeles 8 bits intercalados (RGB o RGBA). Devuelve bits por bloque en orden RGB y BGR. */
  function scores(data, width, height, comps) {
    const bc = Math.floor(Math.floor(width / 4) * 4 / 8);
    const br = Math.floor(Math.floor(height / 4) * 4 / 8);
    if (bc < 1 || br < 1) return null;
    const useRows = Math.min(br, Math.ceil(MAX_BLOCKS / bc));
    const a = [], b = [];
    const llA = new Float64Array(16), llB = new Float64Array(16);
    for (let bi = 0; bi < useRows; bi++) {
      for (let bj = 0; bj < bc; bj++) {
        for (let y = 0; y < 4; y++) {
          for (let x = 0; x < 4; x++) {
            let sA = 0, sB = 0;
            for (let dy = 0; dy < 2; dy++) {
              const py = bi * 8 + y * 2 + dy;
              for (let dx = 0; dx < 2; dx++) {
                const p = (py * width + bj * 8 + x * 2 + dx) * comps;
                const r = data[p], g = data[p + 1], bl = data[p + 2];
                const Y = 0.299 * r + 0.587 * g + 0.114 * bl;
                const Y2 = 0.299 * bl + 0.587 * g + 0.114 * r;
                sA += clamp(Math.round(0.492 * (bl - Y) + 128));
                sB += clamp(Math.round(0.492 * (r - Y2) + 128));
              }
            }
            llA[y * 4 + x] = sA / 2;
            llB[y * 4 + x] = sB / 2;
          }
        }
        a.push(blockBit(llA));
        b.push(blockBit(llB));
      }
    }
    return [a, b];
  }

  function match(seq, bits) {
    const L = bits.length, sum = new Float64Array(L), cnt = new Float64Array(L);
    for (let k = 0; k < seq.length; k++) { sum[k % L] += seq[k]; cnt[k % L]++; }
    let hit = 0, on = 0, nOn = 0, off = 0, nOff = 0;
    for (let k = 0; k < L; k++) {
      const avg = cnt[k] ? sum[k] / cnt[k] : 0;
      if ((avg * 255 > 127 ? "1" : "0") === bits[k]) hit++;
      if (bits[k] === "1") { on += avg; nOn++; } else { off += avg; nOff++; }
    }
    return { match: hit / L, margin: (nOn ? on / nOn : 0) - (nOff ? off / nOff : 0) };
  }

  function detect(data, width, height, comps = 3) {
    if (width * height < 256 * 256 && height >= width) return { found: [], tooSmall: true };
    const sc = scores(data, width, height, comps);
    const found = [];
    if (!sc) return { found, tooSmall: true };
    for (const mark of MARKS) {
      for (const seq of sc) {
        const m = match(seq, mark.bits);
        if (m.match >= 0.9 && m.margin >= 0.2) { found.push({ name: mark.name, confidence: Math.round(m.match * 100) }); break; }
      }
    }
    return { found, tooSmall: false };
  }

  return { detect, scores, match, rowsNeeded, MARKS };
});
