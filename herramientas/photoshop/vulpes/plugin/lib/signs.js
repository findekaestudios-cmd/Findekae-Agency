/* © 2026 Findekae Studios. Todos los derechos reservados. VULPES — software propietario. */
/* VULPES · firmas de IA en metadatos. */
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.VulpesSigns = factory();
})(this, function () {
  const SIGNS = [
    ["c2pa", "Content Credentials (C2PA)"],
    ["contentauth", "Content Credentials (C2PA)"],
    ["compositeWithTrainedAlgorithmicMedia", "Editada con IA (Relleno generativo)"],
    ["trainedAlgorithmicMedia", "Generada por IA (XMP)"],
    ["Firefly", "Adobe Firefly"],
    ["Midjourney", "Midjourney"],
    ["DALL-E", "OpenAI DALL·E"], ["DALL·E", "OpenAI DALL·E"],
    ["OpenAI", "OpenAI"], ["ChatGPT", "ChatGPT"],
    ["Gemini", "Google Gemini"], ["Imagen", "Google Imagen"], ["SynthID", "Google SynthID"],
    ["Stable Diffusion", "Stable Diffusion"], ["stability.ai", "Stability AI"],
    ["ComfyUI", "ComfyUI"], ["tEXtworkflow", "ComfyUI (workflow)"],
    ["tEXtparameters", "Automatic1111 / Forge (prompt)"],
    ["Leonardo", "Leonardo.ai"], ["Ideogram", "Ideogram"], ["black-forest-labs", "FLUX"],
    ["Runway", "Runway"], ["Krea", "Krea"], ["Grok", "xAI Grok"], ["Meta AI", "Meta AI"]
  ];

  function toLatin1(u8) {
    const chunks = [];
    for (let i = 0; i < u8.length; i += 32768) {
      chunks.push(String.fromCharCode.apply(null, u8.subarray(i, i + 32768)));
    }
    return chunks.join("");
  }

  function scan(text) {
    const found = [];
    for (const [needle, label] of SIGNS) {
      if (text.indexOf(needle) !== -1 && found.indexOf(label) === -1) found.push(label);
    }
    return found;
  }

  // Búsqueda directa sobre bytes, en una sola pasada (sin convertir el archivo a texto).
  const NEEDLES = SIGNS.map(([n, label]) => ({ bytes: Array.from(n, (ch) => ch.charCodeAt(0) & 0xff), label }));
  const FIRST = {};
  NEEDLES.forEach((nd, k) => { (FIRST[nd.bytes[0]] = FIRST[nd.bytes[0]] || []).push(k); });

  function scanRange(u8, from, to, hit) {
    for (let i = from; i < to; i++) {
      const cand = FIRST[u8[i]];
      if (!cand) continue;
      for (const k of cand) {
        if (hit[k]) continue;
        const b = NEEDLES[k].bytes;
        let j = 1;
        while (j < b.length && u8[i + j] === b[j]) j++;
        if (j === b.length) hit[k] = true;
      }
    }
  }

  function labels(hit) {
    const out = [];
    NEEDLES.forEach((nd, k) => { if (hit[k] && out.indexOf(nd.label) === -1) out.push(nd.label); });
    return out;
  }

  function scanBytes(u8) {
    const hit = [];
    scanRange(u8, 0, u8.length, hit);
    return labels(hit);
  }

  /** Igual que scanBytes pero cede el control cada 4 MB para no congelar Photoshop. */
  async function scanBytesAsync(u8, onProgress) {
    const hit = [], STEP = 4 * 1024 * 1024;
    for (let from = 0; from < u8.length; from += STEP) {
      scanRange(u8, from, Math.min(u8.length, from + STEP), hit);
      if (onProgress) onProgress(Math.min(1, (from + STEP) / u8.length));
      await new Promise((r) => setTimeout(r, 0));
    }
    return labels(hit);
  }

  return { scan, toLatin1, scanBytes, scanBytesAsync, SIGNS };
});
