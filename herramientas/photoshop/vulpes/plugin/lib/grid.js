/* © 2026 Findekae Studios. Todos los derechos reservados. VULPES — software propietario. */
/* VULPES · geometría de cortes y nombres de archivo. */
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.VulpesGrid = factory();
})(this, function () {
  /** Rejilla filas × columnas en orden de lectura. Reparte el resto de píxeles sin huecos. */
  function grid(width, height, rows, cols) {
    const out = [];
    for (let r = 0; r < rows; r++) {
      for (let c = 0; c < cols; c++) {
        out.push({
          left: Math.round(width * c / cols), right: Math.round(width * (c + 1) / cols),
          top: Math.round(height * r / rows), bottom: Math.round(height * (r + 1) / rows),
          row: r + 1, col: c + 1
        });
      }
    }
    return out;
  }

  /** Ordena sectores en lectura: filas de arriba abajo, cada fila de izquierda a derecha. */
  function readingOrder(rects) {
    return rects.slice().sort((a, b) => (Math.abs(a.top - b.top) > 10 ? a.top - b.top : a.left - b.left));
  }

  function safeName(name) {
    return String(name || "").replace(/\.[^.]+$/, "").replace(/[\\/:*?"<>|]/g, "-").trim() || "vulpes";
  }

  function pad(n, w) { return String(n).padStart(w, "0"); }

  /** Nombres: base_01… o, en rejilla 2D, base_F01-C01 (fila-columna) para maquetación editorial. */
  function names(base, rects, ext, rows, cols) {
    base = safeName(base);
    if (rects.length === 1) return [`${base}.${ext}`];
    if (rows > 1 && cols > 1) {
      const wr = Math.max(2, String(rows).length), wc = Math.max(2, String(cols).length);
      return rects.map((r) => `${base}_F${pad(r.row, wr)}-C${pad(r.col, wc)}.${ext}`);
    }
    const w = Math.max(2, String(rects.length).length);
    return rects.map((_, i) => `${base}_${pad(i + 1, w)}.${ext}`);
  }

  /** Coordenadas de guías interiores para una rejilla. */
  function guides(width, height, rows, cols) {
    const v = [], h = [];
    for (let c = 1; c < cols; c++) v.push(width * c / cols);
    for (let r = 1; r < rows; r++) h.push(height * r / rows);
    return { vertical: v, horizontal: h };
  }

  return { grid, readingOrder, safeName, names, guides };
});
