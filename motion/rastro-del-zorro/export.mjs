#!/usr/bin/env node
/**
 * Exporta "El rastro del zorro" a MP4 1080x1920 · 30 fps · H.264.
 *
 *   node export.mjs                       → findekae-prepara-2027.mp4
 *   node export.mjs --out reel.mp4
 *   node export.mjs --frames 60,120,300   → solo PNGs sueltos en ./frames (revisión rápida)
 *
 * Requiere ffmpeg en el PATH y Playwright (npm i playwright && npx playwright install chromium)
 * o Puppeteer (npm i puppeteer). Usa el que encuentre.
 */
import http from "node:http";
import fs from "node:fs";
import path from "node:path";
import { spawn } from "node:child_process";
import { fileURLToPath } from "node:url";
import { createRequire } from "node:module";

const ROOT = path.dirname(fileURLToPath(import.meta.url));
const args = Object.fromEntries(process.argv.slice(2).reduce((a, v, i, arr) => (v.startsWith("--") ? a.concat([[v.slice(2), arr[i + 1]?.startsWith("--") ? true : arr[i + 1] ?? true]]) : a), []));
const OUT = path.resolve(args.out || path.join(ROOT, "findekae-prepara-2027.mp4"));

/* servidor estático: el canvas no puede leerse con toDataURL si se abre por file:// */
const MIME = { ".html": "text/html", ".png": "image/png", ".woff2": "font/woff2", ".js": "text/javascript", ".css": "text/css" };
const server = http.createServer((req, res) => {
  const p = path.join(ROOT, decodeURIComponent(new URL(req.url, "http://x").pathname));
  if (!p.startsWith(ROOT) || !fs.existsSync(p) || fs.statSync(p).isDirectory()) { res.writeHead(404); return res.end(); }
  res.writeHead(200, { "Content-Type": MIME[path.extname(p)] || "application/octet-stream" });
  fs.createReadStream(p).pipe(res);
});
await new Promise(r => server.listen(0, "127.0.0.1", r));
const url = `http://127.0.0.1:${server.address().port}/index.html?export=1`;

/* navegador: Playwright o Puppeteer */
const require = createRequire(import.meta.url);
let browser, page;
try {
  const { chromium } = require("playwright");
  browser = await chromium.launch(process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : {});
  page = await browser.newPage({ viewport: { width: 1080, height: 1920 }, deviceScaleFactor: 1 });
} catch {
  const puppeteer = require("puppeteer");
  browser = await puppeteer.launch({ headless: true, args: ["--no-sandbox"], ...(process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : {}) });
  page = await browser.newPage();
  await page.setViewport({ width: 1080, height: 1920, deviceScaleFactor: 1 });
}
await page.goto(url);
await page.evaluate(() => window.FDK.ready);
const { FRAMES, FPS } = await page.evaluate(() => ({ FRAMES: window.FDK.FRAMES, FPS: window.FDK.FPS }));
const grab = async i => Buffer.from((await page.evaluate(i => window.FDK.frame(i), i)).split(",")[1], "base64");

if (args.frames) {
  const dir = path.join(ROOT, "frames"); fs.mkdirSync(dir, { recursive: true });
  for (const i of String(args.frames).split(",").map(Number)) {
    fs.writeFileSync(path.join(dir, `f${String(i).padStart(3, "0")}.png`), await grab(i));
    console.log("frame", i);
  }
} else {
  const ff = spawn("ffmpeg", ["-y", "-loglevel", "error", "-f", "image2pipe", "-framerate", String(FPS), "-c:v", "png", "-i", "-",
    "-c:v", "libx264", "-preset", "slow", "-crf", "19", "-tune", "grain", "-pix_fmt", "yuv420p", "-r", String(FPS),
    "-movflags", "+faststart", "-color_primaries", "bt709", "-color_trc", "bt709", "-colorspace", "bt709", OUT], { stdio: ["pipe", "inherit", "inherit"] });
  const t0 = Date.now();
  for (let i = 0; i < FRAMES; i++) {
    const buf = await grab(i);
    if (!ff.stdin.write(buf)) await new Promise(r => ff.stdin.once("drain", r));
    if (i % 30 === 0) process.stdout.write(`\r  frame ${i}/${FRAMES}`);
  }
  ff.stdin.end();
  await new Promise((r, j) => ff.on("close", c => c === 0 ? r() : j(new Error("ffmpeg salió con código " + c))));
  console.log(`\r  ${FRAMES} frames → ${OUT}  (${((Date.now() - t0) / 1000).toFixed(1)} s)`);
}
await browser.close();
server.close();
