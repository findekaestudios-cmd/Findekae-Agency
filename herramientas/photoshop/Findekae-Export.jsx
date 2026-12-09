//@target photoshop
//@script "Findekae Export"
/*
 * FINDEKAE EXPORT  ·  v1.0
 * Findekae Studios — Audaz y creativo.
 *
 * Dos herramientas en un solo panel:
 *   1. Exportar limpio  -> guarda la imagen sin metadatos (IA, C2PA / Content
 *      Credentials, XMP, EXIF, IPTC, miniaturas, comentarios).
 *   2. Carrusel         -> detecta los sectores (Slices) del documento y
 *      exporta cada uno numerado (_01, _02...). Si no hay sectores, puede
 *      dividir el lienzo en N partes iguales.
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
    gB.alignment = ["right", "top"];
    gB.add("button", undefined, "Cancelar", { name: "cancel" });
    var bGo = gB.add("button", undefined, "Exportar", { name: "ok" });

    if (w.show() !== 1) return;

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
