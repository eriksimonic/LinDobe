// bridge.mjs: Adobe Bridge. Its Startup Scripts folder loads LinDobe's agent at every start.
import fs from "node:fs";
import path from "node:path";
import mailbox, { text, obj } from "./mailbox.mjs";
export default function bridge(ctx) {
  const box = mailbox(ctx, "bridge"), J = JSON.stringify, fsPath = (p) => J(p);
  return {
    startArgs: async () => {
      const base = path.join(ctx.C, "users", ctx.wineUser, "AppData/Roaming/Adobe", ctx.app.version.replace("Adobe ", ""), "Startup Scripts");
      fs.mkdirSync(base, { recursive: true }); fs.copyFileSync(box.write(), path.join(base, "lindobe-agent.jsx")); return [];
    },
    tools: [
      { name: "bridge_list", description: "List a folder's files as Bridge sees them: name, rating, label, keywords, size, dates.", inputSchema: obj({ folder: { type: "string" } }, ["folder"]) },
      { name: "bridge_show", description: "Show a folder in Bridge's window, and select files in it.", inputSchema: obj({ folder: { type: "string" }, select: { type: "array", items: { type: "string" } } }, ["folder"]) },
      { name: "bridge_set_metadata", description: "Set rating (0-5), label, keywords, title, description or author of files.", inputSchema: obj({ files: { type: "array", items: { type: "string" } }, rating: { type: "integer", minimum: 0, maximum: 5 }, label: { type: "string" }, keywords: { type: "array", items: { type: "string" } }, title: { type: "string" }, description: { type: "string" }, author: { type: "string" } }, ["files"]) },
      { name: "bridge_run_script", description: "Run ExtendScript in Bridge; the last expression's value is returned.", inputSchema: obj({ code: { type: "string" } }, ["code"]) },
    ],
    async call(name, x) {
      if (name === "bridge_run_script") return text(await box.run(x.code));
      // not app.bringToFront(): Bridge ends up in its menu bar, and no script runs until somebody clicks
      if (name === "bridge_show") return text(await box.run(`(function () { var d = app.document || app.browseTo(${fsPath(x.folder)}); app.document.thumbnail = new Thumbnail(new Folder(${fsPath(x.folder)}));
        var s = ${J(x.select || [])}, i, t, n = 0; if (s.length) { app.document.deselectAll(); for (i = 0; i < s.length; i++) { t = new Thumbnail(new File(s[i])); if (app.document.select(t)) n++; } } return { folder: ${J(x.folder)}, selected: n }; })();`));
      if (name === "bridge_list") return text(await box.run(`(function () { var l = new Folder(${fsPath(x.folder)}).getFiles(), o = [], i, f, t, k; if (!l) throw new Error("no such folder");
        for (i = 0; i < l.length && o.length < 500; i++) { f = l[i]; if (f instanceof Folder) { o.push({ name: decodeURI(f.name), folder: true }); continue; }
          t = null; k = "";
          if (/\\.(jpe?g|png|tiff?|psd|psb|ai|indd|pdf|dng|cr[23]|nef|arw|raf|orf|rw2|heic|webp|gif)$/i.test(f.name)) try { t = new Thumbnail(f); k = t.synchronousMetadata.read("http://purl.org/dc/elements/1.1/", "subject"); k = k ? String(k) : ""; } catch (e) {}
          o.push({ name: decodeURI(f.name), path: f.fsName, rating: t && t.rating || 0, label: t && t.label || "", keywords: k, bytes: f.length, modified: String(f.modified) }); } return o; })();`));
      if (name === "bridge_set_metadata") return text(await box.run(`(function () { if (ExternalObject.AdobeXMPScript === undefined) ExternalObject.AdobeXMPScript = new ExternalObject("lib:AdobeXMPScript");
        var a = ${J(x)}, i, j, t, m, xmp, DC = XMPConst.NS_DC, XMP = XMPConst.NS_XMP, done = [];
        function alt(n, v) { xmp.deleteProperty(DC, n); xmp.setLocalizedText(DC, n, "", "x-default", v); }
        function list(n, v, kind) { xmp.deleteProperty(DC, n); for (var q = 0; q < v.length; q++) xmp.appendArrayItem(DC, n, v[q], 0, kind); }
        for (i = 0; i < a.files.length; i++) { t = new Thumbnail(new File(a.files[i])); m = t.synchronousMetadata; xmp = new XMPMeta(m.serialize());
          if (a.rating !== undefined) xmp.setProperty(XMP, "Rating", a.rating); if (a.label !== undefined) xmp.setProperty(XMP, "Label", a.label);
          if (a.title) alt("title", a.title); if (a.description) alt("description", a.description);
          if (a.keywords) list("subject", a.keywords, XMPConst.PROP_IS_ARRAY); if (a.author) list("creator", [a.author], XMPConst.ARRAY_IS_ORDERED);
          t.metadata = new Metadata(xmp.serialize(XMPConst.SERIALIZE_OMIT_PACKET_WRAPPER | XMPConst.SERIALIZE_USE_COMPACT_FORMAT)); done.push(t.name); } return { written: done }; })();`));
    },
  };
}
