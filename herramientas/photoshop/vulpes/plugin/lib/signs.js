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

  return { scan, toLatin1, SIGNS };
});
