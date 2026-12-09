//@target photoshop
//@script "Findekae Export"
/*
 * FINDEKAE EXPORT  ·  v1.1
 * Findekae Studios — Audaz y creativo.
 *
 * Tres herramientas en un solo panel:
 *   1. Exportar limpio  -> guarda la imagen sin metadatos (IA, C2PA / Content
 *      Credentials, XMP, EXIF, IPTC, miniaturas, comentarios).
 *   2. Carrusel         -> detecta los sectores (Slices) del documento y
 *      exporta cada uno numerado (_01, _02...). Si no hay sectores, puede
 *      dividir el lienzo en N partes iguales.
 *   3. Detectar IA      -> busca firmas de IA en metadatos y decodifica la marca
 *      de agua invisible de Stable Diffusion / SDXL en los píxeles.
 *
 * Instalación: copiar este archivo a  Photoshop/Presets/Scripts/  y reiniciar.
 * Uso: Archivo > Secuencias de comandos > Findekae-Export
 *
 * El documento original nunca se modifica: todo se hace sobre una copia.
 */

// ---------------------------------------------------------------------------
// LIMPIEZA BINARIA DE METADATOS
// Trabaja byte a byte sobre el archivo ya guardado: lo que no está en la lista
// blanca de bloques de imagen, se elimina. No depende de opciones de Photoshop.
// ---------------------------------------------------------------------------

function fkStripJPEG(s, keepICC) {
    if (s.length < 4 || s.charCodeAt(0) !== 0xFF || s.charCodeAt(1) !== 0xD8) return null;
    var out = ["\xFF\xD8"];
    var i = 2, n = s.length;
    while (i < n) {
        if (s.charCodeAt(i) !== 0xFF) return null;
        var m = s.charCodeAt(i + 1);
        if (m === 0xFF) { i++; continue; }                         // relleno
        if (m === 0xDA) { out.push(s.substring(i)); break; }       // inicio de escaneo: resto = imagen
        if (m === 0xD9) { out.push(s.substr(i, 2)); break; }       // fin de imagen
        if ((m >= 0xD0 && m <= 0xD7) || m === 0x01) { out.push(s.substr(i, 2)); i += 2; continue; }
        var len = s.charCodeAt(i + 2) * 256 + s.charCodeAt(i + 3);
        var seg = s.substr(i, 2 + len);
        var keep = true;
        if (m >= 0xE0 && m <= 0xEF) {
            if (m === 0xE0) keep = seg.substr(4, 5) === "JFIF\x00";                       // cabecera básica
            else if (m === 0xE2) keep = !!keepICC && seg.substr(4, 12) === "ICC_PROFILE\x00"; // perfil de color
            else if (m === 0xEE) keep = seg.substr(4, 5) === "Adobe";                    // transformación de color
            else keep = false;                // APP1 EXIF/XMP, APP11 C2PA, APP13 IPTC/Photoshop...
        } else if (m === 0xFE) {
            keep = false;                     // comentarios
        }
        if (keep) out.push(seg);
        i += 2 + len;
    }
    return out.join("");
}

var FK_PNG_KEEP = {
    "IHDR": 1, "PLTE": 1, "IDAT": 1, "IEND": 1, "tRNS": 1, "gAMA": 1, "cHRM": 1,
    "sRGB": 1, "sBIT": 1, "bKGD": 1, "pHYs": 1, "acTL": 1, "fcTL": 1, "fdAT": 1
};

function fkStripPNG(s, keepICC) {
    var sig = "\x89PNG\r\n\x1A\n";
    if (s.substr(0, 8) !== sig) return null;
    var out = [sig];
    var i = 8, n = s.length;
    while (i + 8 <= n) {
        var len = s.charCodeAt(i) * 16777216 + s.charCodeAt(i + 1) * 65536 +
                  s.charCodeAt(i + 2) * 256 + s.charCodeAt(i + 3);
        var type = s.substr(i + 4, 4);
        var total = 12 + len;
        if (FK_PNG_KEEP[type] === 1 || (keepICC && type === "iCCP")) out.push(s.substr(i, total));
        i += total;                           // tEXt, iTXt, zTXt, eXIf, tIME, caBX (C2PA)... fuera
        if (type === "IEND") break;
    }
    return out.join("");
}

// Huellas que delatan metadatos de IA / procedencia. Se usa para verificar.
var FK_TRACES = ["c2pa", "jumb", "trainedAlgorithmic", "compositeWithTrained", "xmpmeta",
                 "Exif\x00", "Photoshop 3.0", "contentauth", "Firefly", "DigitalSourceType"];

function fkCountTraces(s) {
    var found = [];
    for (var k = 0; k < FK_TRACES.length; k++) {
        if (s.indexOf(FK_TRACES[k]) !== -1) found.push(FK_TRACES[k].replace("\x00", ""));
    }
    return found;
}

function fkCleanFile(file, keepICC) {
    file.encoding = "BINARY";
    if (!file.open("r")) return { ok: false, traces: [] };
    var data = file.read();
    file.close();
    var ext = file.name.split(".").pop().toLowerCase();
    var clean = (ext === "png") ? fkStripPNG(data, keepICC) : fkStripJPEG(data, keepICC);
    if (clean === null) return { ok: false, traces: fkCountTraces(data) };
    file.encoding = "BINARY";
    file.open("w");
    file.write(clean);
    file.close();
    return { ok: true, traces: fkCountTraces(clean), before: data.length, after: clean.length };
}

// ---------------------------------------------------------------------------
// SECTORES (SLICES)
// ---------------------------------------------------------------------------

function fkNum(d, key) {
    var t = d.getType(key);
    if (t === DescValueType.UNITDOUBLE) return d.getUnitDoubleValue(key);
    if (t === DescValueType.DOUBLETYPE) return d.getDouble(key);
    return d.getInteger(key);
}

function fkGetSlices() {
    var s = stringIDToTypeID, result = [];
    try {
        var ref = new ActionReference();
        ref.putProperty(charIDToTypeID("Prpr"), s("slices"));
        ref.putEnumerated(charIDToTypeID("Dcmn"), charIDToTypeID("Ordn"), charIDToTypeID("Trgt"));
        var desc = executeActionGet(ref);
        if (!desc.hasKey(s("slices"))) return result;
        var list = desc.getObjectValue(s("slices")).getList(s("slices"));
        for (var i = 0; i < list.count; i++) {
            var d = list.getObjectValue(i);
            if (d.hasKey(s("origin")) &&
                typeIDToStringID(d.getEnumerationValue(s("origin"))) === "autoGenerated") continue;
            if (!d.hasKey(s("bounds"))) continue;
            var b = d.getObjectValue(s("bounds"));
            var r = {
                left: Math.round(fkNum(b, s("left"))), top: Math.round(fkNum(b, s("top"))),
                right: Math.round(fkNum(b, s("right"))), bottom: Math.round(fkNum(b, s("bottom")))
            };
            if (r.right - r.left > 1 && r.bottom - r.top > 1) result.push(r);
        }
    } catch (e) { }
    // Orden de lectura: filas de arriba a abajo, y dentro de cada fila de izquierda a derecha.
    result.sort(function (a, b) {
        if (Math.abs(a.top - b.top) > 10) return a.top - b.top;
        return a.left - b.left;
    });
    return result;
}

function fkEqualParts(doc, n) {
    var w = doc.width.as("px"), h = doc.height.as("px"), parts = [];
    for (var i = 0; i < n; i++) {
        parts.push({ left: Math.round(w * i / n), right: Math.round(w * (i + 1) / n), top: 0, bottom: h });
    }
    return parts;
}

// ---------------------------------------------------------------------------
// EXPORTACIÓN
// ---------------------------------------------------------------------------

function fkPad(n) { return n < 10 ? "0" + n : "" + n; }

function fkSafeName(name) {
    return name.replace(/\.[^\.]+$/, "").replace(/[\\\/:\*\?"<>\|]/g, "-").replace(/^\s+|\s+$/g, "") || "export";
}

function fkExportOne(doc, rect, file, o) {
    app.activeDocument = doc;
    var dup = doc.duplicate("fk_tmp", true);              // copia con capas visibles fusionadas
    try {
        if (rect) dup.crop([rect.left, rect.top, rect.right, rect.bottom]);
        if (dup.bitsPerChannel !== BitsPerChannelType.EIGHT) dup.bitsPerChannel = BitsPerChannelType.EIGHT;
        if (dup.mode !== DocumentMode.RGB) dup.changeMode(ChangeMode.RGB);
        if (o.srgb) {
            try { dup.convertProfile("sRGB IEC61966-2.1", Intent.RELATIVECOLORIMETRIC, true, false); } catch (e1) { }
        }
        try { dup.info.keywords = []; dup.info.caption = ""; dup.info.author = ""; } catch (e2) { }
        var opts;
        if (o.format === "png") {
            opts = new PNGSaveOptions();
            opts.compression = 6;
            opts.interlaced = false;
        } else {
            dup.flatten();
            opts = new JPEGSaveOptions();
            opts.quality = o.quality;
            opts.embedColorProfile = true;
            opts.formatOptions = FormatOptions.STANDARDBASELINE;
            opts.matte = MatteType.NONE;
        }
        dup.saveAs(file, opts, true, Extension.LOWERCASE);
    } finally {
        dup.close(SaveOptions.DONOTSAVECHANGES);
        app.activeDocument = doc;
    }
    if (o.strip) return fkCleanFile(file, true);
    return { ok: true, traces: [] };
}

// ---------------------------------------------------------------------------
// DETECTOR DE IA
//  A) Firmas en metadatos (C2PA, XMP de IA, nombres de generadores).
//  B) Marca de agua invisible en píxeles de Stable Diffusion / SDXL
//     (método DWT-DCT de la librería invisible-watermark, que Stability AI y
//     diffusers usan por defecto). Se decodifica aquí mismo, sin internet.
// ---------------------------------------------------------------------------

var FK_SIGNS = [
    ["c2pa", "Content Credentials (C2PA)"],
    ["contentauth", "Content Credentials (C2PA)"],
    ["compositeWithTrainedAlgorithmicMedia", "XMP: editada con IA (p. ej. Relleno generativo)"],
    ["trainedAlgorithmicMedia", "XMP: imagen generada por IA"],
    ["Firefly", "Adobe Firefly"],
    ["Midjourney", "Midjourney"],
    ["DALL-E", "OpenAI DALL·E"], ["DALL\xB7E", "OpenAI DALL·E"],
    ["OpenAI", "OpenAI"], ["ChatGPT", "ChatGPT"],
    ["Gemini", "Google Gemini"], ["Imagen", "Google Imagen"], ["SynthID", "Google SynthID"],
    ["Stable Diffusion", "Stable Diffusion"], ["stability.ai", "Stability AI"],
    ["ComfyUI", "ComfyUI"], ["tEXtworkflow", "ComfyUI (workflow incrustado)"],
    ["tEXtparameters", "Automatic1111 / Forge (prompt incrustado)"],
    ["Leonardo", "Leonardo.ai"], ["Ideogram", "Ideogram"], ["black-forest-labs", "FLUX"],
    ["Runway", "Runway"], ["Krea", "Krea"], ["Grok", "xAI Grok"], ["Meta AI", "Meta AI"]
];

function fkScanSigns(s) {
    var found = [], seen = {};
    for (var k = 0; k < FK_SIGNS.length; k++) {
        if (s.indexOf(FK_SIGNS[k][0]) !== -1 && !seen[FK_SIGNS[k][1]]) {
            seen[FK_SIGNS[k][1]] = 1;
            found.push(FK_SIGNS[k][1]);
        }
    }
    return found;
}

function fkBytesToBits(str) {
    var bits = "";
    for (var i = 0; i < str.length; i++) {
        var c = str.charCodeAt(i);
        for (var b = 7; b >= 0; b--) bits += (c >> b) & 1;
    }
    return bits;
}

var FK_WATERMARKS = [
    { name: "Stable Diffusion XL / SD 3 (Stability AI)", bits: "101100111110110010010000011110111011000110011110" },
    { name: "Stable Diffusion 1.x", bits: fkBytesToBits("StableDiffusionV1") },
    { name: "Stable Diffusion 2.x", bits: fkBytesToBits("SDV2") }
];

// raw: cadena binaria RGB intercalado, 8 bits. Devuelve la secuencia de bits
// leída bloque a bloque en las dos ordenaciones de canal (RGB y BGR).
function fkWmScores(raw, w, h, maxBlocks) {
    var rows4 = Math.floor(h / 4) * 4, cols4 = Math.floor(w / 4) * 4;
    var bc = Math.floor(cols4 / 2 / 4), br = Math.floor(rows4 / 2 / 4);
    if (bc < 1 || br < 1) return null;
    var useRows = Math.min(br, Math.ceil(maxBlocks / bc));
    var sA = [], sB = [];
    var llA = [], llB = [];
    for (var bi = 0; bi < useRows; bi++) {
        for (var bj = 0; bj < bc; bj++) {
            // bloque 4x4 de la banda LL (Haar) = 8x8 píxeles
            for (var y = 0; y < 4; y++) {
                for (var x = 0; x < 4; x++) {
                    var sumA = 0, sumB = 0;
                    for (var dy = 0; dy < 2; dy++) {
                        var py = bi * 8 + y * 2 + dy;
                        for (var dx = 0; dx < 2; dx++) {
                            var p = (py * w + bj * 8 + x * 2 + dx) * 3;
                            var r = raw.charCodeAt(p), g = raw.charCodeAt(p + 1), b = raw.charCodeAt(p + 2);
                            var Y = 0.299 * r + 0.587 * g + 0.114 * b;
                            var uA = Math.round(0.492 * (b - Y) + 128);
                            var Y2 = 0.299 * b + 0.587 * g + 0.114 * r;
                            var uB = Math.round(0.492 * (r - Y2) + 128);
                            sumA += uA < 0 ? 0 : (uA > 255 ? 255 : uA);
                            sumB += uB < 0 ? 0 : (uB > 255 ? 255 : uB);
                        }
                    }
                    llA[y * 4 + x] = sumA / 2;
                    llB[y * 4 + x] = sumB / 2;
                }
            }
            sA.push(fkWmBit(llA));
            sB.push(fkWmBit(llB));
        }
    }
    return [sA, sB];
}

function fkWmBit(blk) {
    var pos = 1, best = Math.abs(blk[1]);
    for (var k = 2; k < 16; k++) {
        var v = Math.abs(blk[k]);
        if (v > best) { best = v; pos = k; }
    }
    return (Math.abs(blk[pos]) % 36) > 18 ? 1 : 0;
}

function fkWmMatch(scores, bits) {
    var L = bits.length, sum = [], cnt = [], k;
    for (k = 0; k < L; k++) { sum[k] = 0; cnt[k] = 0; }
    for (k = 0; k < scores.length; k++) { sum[k % L] += scores[k]; cnt[k % L]++; }
    var hit = 0, on = 0, nOn = 0, off = 0, nOff = 0;
    for (k = 0; k < L; k++) {
        var avg = cnt[k] ? sum[k] / cnt[k] : 0;
        var bit = avg * 255 > 127 ? "1" : "0";
        if (bit === bits.charAt(k)) hit++;
        if (bits.charAt(k) === "1") { on += avg; nOn++; } else { off += avg; nOff++; }
    }
    return { match: hit / L, margin: (nOn ? on / nOn : 0) - (nOff ? off / nOff : 0) };
}

function fkWmDetect(raw, w, h) {
    var sc = fkWmScores(raw, w, h, 12000), found = [];
    if (!sc) return found;
    for (var i = 0; i < FK_WATERMARKS.length; i++) {
        for (var o = 0; o < 2; o++) {
            var m = fkWmMatch(sc[o], FK_WATERMARKS[i].bits);
            if (m.match >= 0.9 && m.margin >= 0.2) {
                found.push({ name: FK_WATERMARKS[i].name, confidence: Math.round(m.match * 100) });
                break;
            }
        }
    }
    return found;
}

function fkReadBinary(file, maxBytes) {
    file.encoding = "BINARY";
    if (!file.open("r")) return "";
    var s = file.read(maxBytes || file.length);
    file.close();
    return s;
}

function fkAnalyze(doc) {
    var lines = [], signs = [];
    // A) metadatos del documento abierto y del archivo original en disco
    try { signs = fkScanSigns(doc.xmpMetadata.rawData); } catch (e0) { }
    var src = null;
    try { src = doc.fullName; } catch (e1) { }
    if (src && src.exists) {
        var fileSigns = fkScanSigns(fkReadBinary(src, Math.min(src.length, 64 * 1024 * 1024)));
        for (var i = 0; i < fileSigns.length; i++) {
            var dup = false;
            for (var j = 0; j < signs.length; j++) if (signs[j] === fileSigns[i]) dup = true;
            if (!dup) signs.push(fileSigns[i]);
        }
    }

    // B) marca de agua en píxeles
    var wm = [], wmError = "";
    var oldUnits = app.preferences.rulerUnits;
    app.preferences.rulerUnits = Units.PIXELS;
    var tmp = new File(Folder.temp.fsName + "/fk_wm_scan.raw");
    var w = 0, h = 0;
    try {
        var d = doc.duplicate("fk_scan", true);
        try {
            d.flatten();
            if (d.bitsPerChannel !== BitsPerChannelType.EIGHT) d.bitsPerChannel = BitsPerChannelType.EIGHT;
            if (d.mode !== DocumentMode.RGB) d.changeMode(ChangeMode.RGB);
            w = Math.round(d.width.as("px")); h = Math.round(d.height.as("px"));
            var ro = new RawSaveOptions();
            ro.alphaChannels = false;
            ro.spotColors = false;
            d.saveAs(tmp, ro, true);
        } finally {
            d.close(SaveOptions.DONOTSAVECHANGES);
            app.activeDocument = doc;
        }
        var rows = Math.min(h, 8 * Math.ceil(12000 / Math.max(1, Math.floor(w / 8))) + 8);
        var raw = fkReadBinary(tmp, w * rows * 3);
        tmp.remove();
        if (w * h < 256 * 256) wmError = "imagen demasiado pequeña para leer la marca";
        else wm = fkWmDetect(raw, w, rows);
    } catch (e2) {
        wmError = e2.message;
    } finally {
        app.preferences.rulerUnits = oldUnits;
    }

    lines.push("METADATOS");
    if (signs.length) lines.push("  ● Encontrado: " + signs.join(" · "));
    else lines.push("  ○ Sin firmas de IA en los metadatos.");
    lines.push("");
    lines.push("MARCA DE AGUA INVISIBLE (píxeles)");
    if (wmError) lines.push("  ? No se pudo analizar: " + wmError);
    else if (wm.length) {
        for (var k = 0; k < wm.length; k++) lines.push("  ● " + wm[k].name + "  — coincidencia " + wm[k].confidence + "%");
        lines.push("  Esta marca vive en los píxeles: exportar limpio NO la quita.");
    } else lines.push("  ○ No se detecta marca de Stable Diffusion / SDXL.");
    lines.push("");
    lines.push("NO DETECTABLE DESDE PHOTOSHOP");
    lines.push("  · Google SynthID (Gemini, Imagen, Nano Banana): verificar en el");
    lines.push("    SynthID Detector de Google o preguntando en la app de Gemini.");
    lines.push("  · Adobe TrustMark / credenciales duraderas: verificar con");
    lines.push("    Adobe Content Authenticity (Inspect).");
    lines.push("  · La marca de Stable Diffusion solo sobrevive en el PNG original:");
    lines.push("    se pierde al recortar, redimensionar o comprimir en JPEG. Un");
    lines.push("    resultado limpio no prueba que la imagen sea 100% humana.");

    var verdict = (signs.length || wm.length) ? "Se detectó rastro de IA" : "Sin rastros detectables";
    var r = new Window("dialog", "Findekae · Detector de IA");
    r.alignChildren = ["fill", "top"];
    r.margins = 18;
    var t = r.add("statictext", undefined, verdict.toUpperCase());
    try { t.graphics.font = ScriptUI.newFont("dialog", "BOLD", 15); } catch (e3) { }
    var body = r.add("edittext", undefined, lines.join("\n"), { multiline: true, readonly: true, scrolling: true });
    body.preferredSize = [460, 300];
    r.add("button", undefined, "Volver", { name: "ok" });
    r.show();
}

// ---------------------------------------------------------------------------
// PREFERENCIAS (recuerda la última configuración)
// ---------------------------------------------------------------------------

var FK_PREFS_ID = "findekaeExport_v1";

function fkLoadPrefs() {
    var p = { folder: "", format: 0, quality: 11, strip: true, srgb: true, open: true, parts: 5 };
    try {
        var d = app.getCustomOptions(FK_PREFS_ID), s = stringIDToTypeID;
        p.folder = d.getString(s("folder"));
        p.format = d.getInteger(s("format"));
        p.quality = d.getInteger(s("quality"));
        p.strip = d.getBoolean(s("strip"));
        p.srgb = d.getBoolean(s("srgb"));
        p.open = d.getBoolean(s("open"));
        p.parts = d.getInteger(s("parts"));
    } catch (e) { }
    return p;
}

function fkSavePrefs(p) {
    try {
        var d = new ActionDescriptor(), s = stringIDToTypeID;
        d.putString(s("folder"), p.folder);
        d.putInteger(s("format"), p.format);
        d.putInteger(s("quality"), p.quality);
        d.putBoolean(s("strip"), p.strip);
        d.putBoolean(s("srgb"), p.srgb);
        d.putBoolean(s("open"), p.open);
        d.putInteger(s("parts"), p.parts);
        app.putCustomOptions(FK_PREFS_ID, d, true);
    } catch (e) { }
}

// ---------------------------------------------------------------------------
// INTERFAZ
// ---------------------------------------------------------------------------

function fkMain() {
    if (!app.documents.length) { alert("Abre un documento primero.", "Findekae Export"); return; }
    var doc = app.activeDocument;
    var prefs = fkLoadPrefs();
    var slices = fkGetSlices();

    var startFolder = prefs.folder;
    if (!startFolder) { try { startFolder = doc.path.fsName; } catch (e) { startFolder = Folder.desktop.fsName; } }

    var w = new Window("dialog", "Findekae Export");
    w.orientation = "column";
    w.alignChildren = ["fill", "top"];
    w.spacing = 12;
    w.margins = 18;

    var head = w.add("statictext", undefined, "FINDEKAE  ·  EXPORT LIMPIO");
    try { head.graphics.font = ScriptUI.newFont("dialog", "BOLD", 15); } catch (e) { }

    // -- Qué exportar
    var pMode = w.add("panel", undefined, "Qué exportar");
    pMode.alignChildren = ["left", "top"];
    pMode.margins = [14, 16, 14, 12];
    var rFull = pMode.add("radiobutton", undefined, "Imagen completa");
    var sliceLabel = slices.length
        ? "Carrusel por sectores  (" + slices.length + " detectados)"
        : "Carrusel por sectores  (no hay sectores en este documento)";
    var rSlices = pMode.add("radiobutton", undefined, sliceLabel);
    var gParts = pMode.add("group");
    var rParts = gParts.add("radiobutton", undefined, "Carrusel en partes iguales:");
    var eParts = gParts.add("edittext", undefined, String(prefs.parts));
    eParts.characters = 3;
    gParts.add("statictext", undefined, "slides");
    rSlices.enabled = slices.length > 0;
    // ScriptUI agrupa radios solo dentro del mismo contenedor: se sincronizan a mano.
    function pick(r) { rFull.value = r === rFull; rSlices.value = r === rSlices; rParts.value = r === rParts; }
    rFull.onClick = function () { pick(rFull); };
    rSlices.onClick = function () { pick(rSlices); };
    rParts.onClick = function () { pick(rParts); };
    pick(slices.length ? rSlices : rFull);

    // -- Formato
    var pFmt = w.add("panel", undefined, "Formato");
    pFmt.alignChildren = ["left", "center"];
    pFmt.margins = [14, 16, 14, 12];
    var gF = pFmt.add("group");
    var ddFmt = gF.add("dropdownlist", undefined, ["JPG", "PNG"]);
    ddFmt.selection = prefs.format;
    gF.add("statictext", undefined, "Calidad:");
    var sQ = gF.add("slider", undefined, prefs.quality, 1, 12);
    sQ.preferredSize.width = 120;
    var tQ = gF.add("statictext", undefined, String(prefs.quality));
    tQ.characters = 3;
    sQ.onChanging = function () { tQ.text = String(Math.round(sQ.value)); };
    ddFmt.onChange = function () { sQ.enabled = tQ.enabled = ddFmt.selection.index === 0; };
    ddFmt.onChange();
    var gN = pFmt.add("group");
    gN.add("statictext", undefined, "Nombre:");
    var eName = gN.add("edittext", undefined, fkSafeName(doc.name));
    eName.characters = 28;

    // -- Limpieza
    var pClean = w.add("panel", undefined, "Limpieza");
    pClean.alignChildren = ["left", "top"];
    pClean.margins = [14, 16, 14, 12];
    var cStrip = pClean.add("checkbox", undefined, "Quitar metadatos de IA (C2PA, XMP, EXIF, IPTC)");
    cStrip.value = prefs.strip;
    var cSrgb = pClean.add("checkbox", undefined, "Convertir a sRGB (recomendado para redes)");
    cSrgb.value = prefs.srgb;

    // -- Carpeta
    var pOut = w.add("panel", undefined, "Carpeta de destino");
    pOut.alignChildren = ["fill", "center"];
    pOut.margins = [14, 16, 14, 12];
    var gO = pOut.add("group");
    gO.alignChildren = ["fill", "center"];
    var eFolder = gO.add("edittext", undefined, startFolder);
    eFolder.characters = 30;
    var bBrowse = gO.add("button", undefined, "Elegir…");
    bBrowse.onClick = function () {
        var f = Folder.selectDialog("Elige la carpeta de exportación", new Folder(eFolder.text));
        if (f) eFolder.text = f.fsName;
    };
    var cOpen = pOut.add("checkbox", undefined, "Abrir la carpeta al terminar");
    cOpen.value = prefs.open;

    var gB = w.add("group");
    gB.alignment = ["fill", "top"];
    var bScan = gB.add("button", undefined, "Detectar IA…");
    bScan.helpTip = "Busca metadatos de IA y marcas de agua invisibles en los píxeles";
    bScan.onClick = function () { w.close(3); };
    var gSp = gB.add("group");
    gSp.alignment = ["fill", "center"];
    gB.add("button", undefined, "Cancelar", { name: "cancel" });
    gB.add("button", undefined, "Exportar", { name: "ok" });

    var action = w.show();
    if (action === 3) { fkAnalyze(doc); fkMain(); return; }
    if (action !== 1) return;

    // -- Recoger opciones
    var o = {
        format: ddFmt.selection.index === 1 ? "png" : "jpg",
        quality: Math.round(sQ.value),
        strip: cStrip.value,
        srgb: cSrgb.value
    };
    var folder = new Folder(eFolder.text);
    if (!folder.exists && !folder.create()) { alert("No se pudo usar la carpeta:\n" + eFolder.text); return; }
    var base = fkSafeName(eName.text);
    var nParts = parseInt(eParts.text, 10);
    if (isNaN(nParts) || nParts < 1) nParts = 1;
    if (nParts > 20) nParts = 20;

    fkSavePrefs({
        folder: folder.fsName, format: ddFmt.selection.index, quality: o.quality,
        strip: o.strip, srgb: o.srgb, open: cOpen.value, parts: nParts
    });

    var rects;
    if (rSlices.value) rects = slices;
    else if (rParts.value) rects = fkEqualParts(doc, nParts);
    else rects = [null];

    // -- Exportar
    var oldUnits = app.preferences.rulerUnits, oldDialogs = app.displayDialogs;
    app.preferences.rulerUnits = Units.PIXELS;
    app.displayDialogs = DialogModes.NO;
    var done = 0, dirty = [], errors = [];
    try {
        for (var i = 0; i < rects.length; i++) {
            var fname = base + (rects.length > 1 ? "_" + fkPad(i + 1) : "") + "." + o.format;
            var file = new File(folder.fsName + "/" + fname);
            try {
                var res = fkExportOne(doc, rects[i], file, o);
                done++;
                if (o.strip && (!res.ok || res.traces.length)) dirty.push(fname + "  [" + res.traces.join(", ") + "]");
            } catch (err) {
                errors.push(fname + ": " + err.message);
            }
        }
    } finally {
        app.preferences.rulerUnits = oldUnits;
        app.displayDialogs = oldDialogs;
    }

    var msg = done + " archivo(s) exportado(s) en:\n" + folder.fsName;
    if (o.strip) msg += dirty.length
        ? "\n\n⚠ Revisar, aún tienen rastros:\n" + dirty.join("\n")
        : "\n\n✓ Verificado: sin metadatos de IA ni EXIF/XMP.";
    if (errors.length) msg += "\n\nErrores:\n" + errors.join("\n");
    alert(msg, "Findekae Export");
    if (cOpen.value && done) folder.execute();
}

// Solo se ejecuta dentro de Photoshop (permite probar la limpieza fuera de él).
if (typeof app !== "undefined" && typeof BridgeTalk !== "undefined") {
    fkMain();
}
