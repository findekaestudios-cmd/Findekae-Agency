// Pruebas de las librerías de VULPES (node tests/test-lib.js <carpeta-fixtures>)
const fs = require("fs"), path = require("path"), assert = require("assert");
const L = (f) => require(path.join(__dirname, "../plugin/lib", f));
const Strip = L("strip.js"), Signs = L("signs.js"), WM = L("watermark.js"), Grid = L("grid.js");
const fx = process.argv[2];

// Limpieza
for (const f of ["in.jpg", "in.png"]) {
  const u8 = new Uint8Array(fs.readFileSync(path.join(fx, "meta", f)));
  const before = Signs.scan(Signs.toLatin1(u8));
  const clean = Strip.strip(u8, f.split(".").pop());
  const after = Signs.scan(Signs.toLatin1(clean));
  assert(before.length > 0 && after.length === 0, f);
  fs.writeFileSync(path.join(fx, "meta", "vulpes_" + f), clean);
  console.log("limpieza", f, before.join(" | "), "->", after.length, "rastros");
}

// Marca de agua
for (const f of fs.readdirSync(path.join(fx, "wm")).filter((n) => n.endsWith(".raw")).sort()) {
  const [w, h] = fs.readFileSync(path.join(fx, "wm", f.replace(".raw", ".dim")), "utf8").split(" ").map(Number);
  const data = new Uint8Array(fs.readFileSync(path.join(fx, "wm", f)));
  const r = WM.detect(data, w, WM.rowsNeeded(w, h), 3);
  const expect = f.startsWith("clean") || f.includes("q90") ? 0 : 1;
  assert.strictEqual(r.found.length, expect, f);
  console.log("marca", f.padEnd(24), r.found.map((x) => x.name + " " + x.confidence + "%").join(", ") || "—");
}

// Rejilla
const g = Grid.grid(10800, 1350, 10, 10);
assert.strictEqual(g.length, 100);
assert.deepStrictEqual(g[0], { left: 0, right: 1080, top: 0, bottom: 135, row: 1, col: 1 });
assert.strictEqual(g[99].right, 10800); assert.strictEqual(g[99].bottom, 1350);
const odd = Grid.grid(1081, 1001, 3, 7);
for (let r = 0; r < 3; r++) for (let c = 0; c < 6; c++) assert.strictEqual(odd[r * 7 + c].right, odd[r * 7 + c + 1].left);
assert.deepStrictEqual(Grid.names("Carrusel.psd", g, "jpg", 10, 10).slice(0, 2), ["Carrusel_F01-C01.jpg", "Carrusel_F01-C02.jpg"]);
assert.deepStrictEqual(Grid.names("Carrusel", Grid.grid(100, 10, 1, 10), "png", 1, 10)[9], "Carrusel_10.png");
console.log("rejilla ok · sin huecos · nombres ok");
console.log("TODAS LAS PRUEBAS PASAN");
