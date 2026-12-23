// acrobat.mjs: Adobe Acrobat through its COM automation (AcroExch) and its JavaScript. Acrobat has to be open first
// (the hub starts it): its COM objects do not start it under Wine. JavaScript run through COM has no document as
// `this`, so the document is found by its path among app.activeDocs.
import fs from "node:fs";
import path from "node:path";
import { text, obj } from "./mailbox.mjs";
const ascii = (s) => s.replace(/[\u007f-\uffff]/g, (c) => "\\u" + c.charCodeAt(0).toString(16).padStart(4, "0"));
const file = { type: "string", description: "PDF file; default: the document in front" };
const FORMATS = { docx: "com.adobe.acrobat.docx", xlsx: "com.adobe.acrobat.xlsx", pptx: "com.adobe.acrobat.pptx", txt: "com.adobe.acrobat.accesstext", jpg: "com.adobe.acrobat.jpeg", png: "com.adobe.acrobat.png", tiff: "com.adobe.acrobat.tiff", html: "com.adobe.acrobat.html", rtf: "com.adobe.acrobat.rtf", xml: "com.adobe.acrobat.xml-1-00", ps: "com.adobe.acrobat.ps", eps: "com.adobe.acrobat.eps" };

export default function acrobat(ctx) {
  let n = 0;
  // body: VBScript with `doc` (AVDoc), `pd` (PDDoc) and `js` (the document's JavaScript object) at hand; Done "text" gives the result
  async function vbs(body, src, needsDoc = true) {
    const id = path.join(ctx.TEMP, `lindobe-acrobat-${process.pid}-${++n}`), q = (s) => `"${String(s).replace(/"/g, '""')}"`;
    const p = src && ctx.toWin(src), front = `If Not doc Is Nothing Then same = (LCase(JsPath(doc)) = LCase(p))`;
    if (src) {   // opened like a person would: a document opened through COM closes again with the script
      if (!fs.existsSync(ctx.toLinux(src))) throw new Error("no such file: " + src);
      const isFront = () => vbs(() => `same = False\np = ${q(p)}\n${front}\nDone CStr(CInt(same))`, null, false);
      if (await isFront() === "0") {
        ctx.launch(ctx.app, [ctx.toLinux(src)]);
        for (let i = 0; ; i++) { await ctx.sleep(500); if (await isFront().catch(() => "0") !== "0") break; if (i > 60) throw new Error("Acrobat did not open " + src + "; see adobe_screenshot"); }
      }
    }
    const s = `Set fso = CreateObject("Scripting.FileSystemObject")
Sub Fail(why)
  WScript.Echo "0" & why
  WScript.Quit
End Sub
Sub Done(t)
  WScript.Echo "1" & t
End Sub
Function JsPath(d)
  Dim s
  s = d.GetPDDoc().GetJSObject().path
  JsPath = Mid(s, 2, 1) & ":" & Replace(Mid(s, 3), "/", "\\")
End Function
Function Esc(t)
  Dim i
  For i = 1 To Len(t)
    Esc = Esc & "\\u" & Right("000" & Hex(AscW(Mid(t, i, 1)) And 65535), 4)
  Next
End Function
Function ReadAll(f)
  ReadAll = fso.OpenTextFile(f, 1).ReadAll
End Function
Set acro = CreateObject("AcroExch.App")
Set doc = acro.GetActiveDoc
${needsDoc ? `If doc Is Nothing Then Fail "no document is open"
Set pd = doc.GetPDDoc()
Set js = pd.GetJSObject()` : ""}
${body(q)}
`;
    fs.writeFileSync(id + ".vbs", "\ufeff" + s.replace(/\n/g, "\r\n"), "utf16le");
    try {
      const r = await ctx.pipe(["cscript", "//nologo", ctx.toWin(id + ".vbs")], { timeout: 0 });
      const out = r.stdout.replace(/\r/g, "").trimEnd();
      if (out[0] !== "1") throw new Error(out[0] === "0" ? out.slice(1) : (out + r.stderr).trim() || "no answer from Acrobat");
      return out.slice(1);
    } finally { fs.rmSync(id + ".vbs", { force: true }); }
  }
  async function js(code, src) {
    const f = path.join(ctx.TEMP, `lindobe-acrobat-${process.pid}-${++n}.js`);
    fs.writeFileSync(f, ascii(`(function () { var r, i, doc = null, all = app.activeDocs; for (i = 0; i < all.length; i++) if (all[i].path === "@PATH@") doc = all[i];
      if (!doc) return '0"the document is not open to scripts"'; return (function () { try { r = [1, eval(${JSON.stringify(ctx.codeToWindows(code))})]; } catch (e) { r = [0, String(e)]; }
      var s; try { s = JSON.stringify(r[1]); } catch (e) { s = JSON.stringify(String(r[1])); } if (s === undefined) s = "null";
      return r[0] + s.replace(/[\\u007f-\\uffff]/g, function (c) { return "\\\\u" + ("000" + c.charCodeAt(0).toString(16)).slice(-4); }); }).call(doc); })()`));
    try {
      const out = await vbs((q) => `Done js.eval(Replace(ReadAll(${q(ctx.toWin(f))}), "@PATH@", Esc(js.path)))`, src), v = JSON.parse(out.slice(1));
      if (out[0] === "0") throw new Error(v);
      return v;
    } finally { fs.rmSync(f, { force: true }); }
  }
  // Acrobat shares a document between its window and COM: closing it in a script would close the person's. So: a copy.
  async function copies(files, go) {
    const c = files.map((f) => { const t = path.join(ctx.TEMP, `lindobe-acrobat-${process.pid}-${++n}.pdf`); fs.copyFileSync(ctx.toLinux(f), t); return t; });
    try { return await go(c.map((t) => ctx.toWin(t))); } finally { for (const t of c) fs.rmSync(t, { force: true }); }
  }
  const parent = (p) => { fs.mkdirSync(path.dirname(ctx.toLinux(p)), { recursive: true }); return ctx.toWin(p); };
  return {
    tools: [
      { name: "acrobat_info", description: "A PDF's pages, sizes, title, author, form fields, comments, bookmarks and security. Opens it in Acrobat.", inputSchema: obj({ file }) },
      { name: "acrobat_text", description: "The text of a PDF's pages.", inputSchema: obj({ file, from: { type: "integer", minimum: 1, default: 1 }, to: { type: "integer", minimum: 1 } }) },
      { name: "acrobat_combine", description: "Combine PDFs into one new file, in this order.", inputSchema: obj({ files: { type: "array", items: { type: "string" }, minItems: 1 }, output: { type: "string" } }, ["files", "output"]) },
      { name: "acrobat_extract_pages", description: "Save a range of a PDF's pages as a new PDF.", inputSchema: obj({ file: { type: "string" }, from: { type: "integer", minimum: 1 }, to: { type: "integer", minimum: 1 }, output: { type: "string" } }, ["file", "from", "to", "output"]) },
      { name: "acrobat_comment", description: "Put a sticky note on a page. The document stays unsaved until acrobat_save.", inputSchema: obj({ file, page: { type: "integer", minimum: 1 }, text: { type: "string" }, x: { type: "number", description: "Points from the left" }, y: { type: "number", description: "Points from the bottom" }, author: { type: "string" } }, ["page", "text"]) },
      { name: "acrobat_watermark", description: "Put a text across the pages. The document stays unsaved until acrobat_save.", inputSchema: obj({ file, text: { type: "string" }, size: { type: "number", default: 60 }, opacity: { type: "number", default: 0.3 }, rotation: { type: "number", default: 45 }, color: { type: "string", pattern: "^#[0-9A-Fa-f]{6}$", default: "#000000", description: "#RRGGBB; a light one on dark pages" } }, ["text"]) },
      { name: "acrobat_fill_form", description: "Set form fields by name. The document stays unsaved until acrobat_save.", inputSchema: obj({ file, fields: { type: "object", additionalProperties: true } }, ["fields"]) },
      { name: "acrobat_save", description: "Save the document, in place or as a new PDF.", inputSchema: obj({ file, output: { type: "string", description: "New file; default: in place" } }) },
      { name: "acrobat_export", description: "Export a PDF to another format, taken from the output's extension: " + Object.keys(FORMATS).join(", ") + ". Pictures come out one file per page.", inputSchema: obj({ file, output: { type: "string" } }, ["output"]) },
      { name: "acrobat_run_javascript", description: "Run Acrobat JavaScript in the document (doc or this = the document); the last expression's value is returned.", inputSchema: obj({ code: { type: "string" }, file }, ["code"]) },
    ],
    async call(name, x) {
      const J = JSON.stringify;
      switch (name) {
        case "acrobat_run_javascript": return text(await js(x.code, x.file));
        case "acrobat_info": return text(await js(`(function (d) { var i, f = [], b = [], s = [], a = d.getAnnots() || [], k = d.bookmarkRoot && d.bookmarkRoot.children || [], r;
          for (i = 0; i < d.numFields && i < 300; i++) { var t = d.getField(d.getNthFieldName(i)); f.push({ name: t.name, type: t.type, value: String(t.value) }); }
          for (i = 0; i < k.length; i++) b.push(k[i].name); for (i = 0; i < d.numPages && i < 50; i++) { r = d.getPageBox("Crop", i); s.push(Math.round(r[2] - r[0]) + "x" + Math.round(r[1] - r[3])); }
          return { name: d.documentFileName, pages: d.numPages, sizesInPoints: s, title: d.info.Title || "", author: d.info.Author || "", unsaved: d.dirty, comments: a.length, bookmarks: b, fields: f, encrypted: !!d.securityHandler }; })(this)`, x.file));
        case "acrobat_text": return text(await js(`(function (d) { var o = [], p, i, n, w, t; for (p = ${(x.from || 1) - 1}; p < Math.min(d.numPages, ${x.to || 1e6}); p++) { n = d.getPageNumWords(p); t = ""; for (i = 0; i < n; i++) t += d.getPageNthWord(p, i, false); o.push({ page: p + 1, text: t.replace(/\\s+$/, "") }); } return o; })(this)`, x.file));
        case "acrobat_comment": return text(await js(`(function (d) { d.addAnnot({ page: ${x.page - 1}, type: "Text", point: [${x.x ?? 50}, ${x.y ?? 700}], contents: ${J(x.text)}, author: ${J(x.author || "")}, noteIcon: "Comment" }); return "added"; })(this)`, x.file));
        case "acrobat_watermark": return text(await js(`(function (d) { d.addWatermarkFromText({ cText: ${J(x.text)}, nFontSize: ${x.size ?? 60}, nOpacity: ${x.opacity ?? 0.3}, nRotation: ${x.rotation ?? 45}, aColor: ${J(["RGB", ...[1, 3, 5].map((i) => parseInt((x.color ?? "#000000").slice(i, i + 2), 16) / 255 || 0)])} }); return "added"; })(this)`, x.file));
        case "acrobat_fill_form": return text(await js(`(function (d) { var v = ${J(x.fields)}, k, f, no = []; for (k in v) { f = d.getField(k); if (f) f.value = v[k]; else no.push(k); } return { missing: no }; })(this)`, x.file));
        case "acrobat_combine": x.pages = +await copies(x.files, (files) => vbs((q) => `Set all = CreateObject("AcroExch.PDDoc")
If Not all.Create() Then Fail "no new document"
For Each f In Array(${files.map(q).join(", ")})
  Set one = CreateObject("AcroExch.PDDoc")
  If Not one.Open(f) Then Fail "could not open " & f
  If Not all.InsertPages(all.GetNumPages() - 1, one, 0, one.GetNumPages(), True) Then Fail "could not add " & f
  one.Close
Next
c = all.GetNumPages()
If Not all.Save(1, ${q(parent(x.output))}) Then Fail "could not save (is that file open in Acrobat?)"
all.Close
Done c`, null, false)); return text({ saved: x.output, pages: x.pages });
        case "acrobat_extract_pages": return text({ saved: x.output, pages: +await copies([x.file], ([f]) => vbs((q) => `Set one = CreateObject("AcroExch.PDDoc")
If Not one.Open(${q(f)}) Then Fail "could not open it"
Set part = CreateObject("AcroExch.PDDoc")
part.Create
If Not part.InsertPages(-1, one, ${x.from - 1}, ${x.to - x.from + 1}, False) Then Fail "no such pages"
c = part.GetNumPages()
If Not part.Save(1, ${q(parent(x.output))}) Then Fail "could not save (is that file open in Acrobat?)"
part.Close
one.Close
Done c`, null, false)) });
        case "acrobat_save": return text({ saved: await vbs((q) => `${x.output ? `If Not pd.Save(1, ${q(parent(x.output))}) Then Fail "could not save (is that file open in Acrobat?)"` : `If Not pd.Save(1, JsPath(doc)) Then Fail "could not save (is that file open in Acrobat?)"`}
Done ${q(x.output || x.file || "the document")}`, x.file) });
        case "acrobat_export": {
          const e = path.extname(x.output).slice(1).toLowerCase().replace("jpeg", "jpg").replace(/^tif$/, "tiff");
          if (!FORMATS[e]) throw new Error("formats: " + Object.keys(FORMATS).join(", "));
          const t0 = Date.now() - 1000, dir = path.dirname(ctx.toLinux(x.output)), base = path.basename(ctx.toLinux(x.output), path.extname(x.output));
          const why = await vbs((q) => `On Error Resume Next\njs.SaveAs ${q(parent(x.output))}, "${FORMATS[e]}"\nDone Err.Description`, x.file);
          const made = fs.readdirSync(dir).filter((f) => f.startsWith(base) && f.toLowerCase().endsWith("." + e.replace("tiff", "tif").slice(0, 3)) || f === path.basename(ctx.toLinux(x.output))).filter((f) => fs.statSync(path.join(dir, f)).mtimeMs >= t0);
          if (!made.length) throw new Error(why || "Acrobat wrote no file");   // it may report an error of its own after a good export
          return text({ exported: made.map((f) => path.join(dir, f)) });
        }
      }
    },
  };
}
