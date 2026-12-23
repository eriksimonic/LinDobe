// LinDobe's agent for an Adobe app without a scripting door of its own (Media Encoder, Bridge). It looks into a folder
// a few times a second, runs the scripts LinDobe's MCP server puts there and writes their results next to them.
// The folder is filled in by adapters/mailbox.mjs. (A comment must not begin with an at sign: that is a directive.) ES3: this runs in ExtendScript.
$.global.lindobeAgent = (function () {
  var root = "@ROOT@", busy = false, calls = 0;
  function esc(s) {
    return '"' + String(s).replace(/[\\"\x00-\x1f\x7f-\uffff]/g, function (c) {
      return c === '"' || c === "\\" ? "\\" + c : "\\u" + ("0000" + c.charCodeAt(0).toString(16)).slice(-4);
    }) + '"';
  }
  function json(v, depth) {
    var i, out = [], k, t = typeof v;
    if (v === null || v === undefined) return "null";
    if (t === "number") return isFinite(v) ? String(v) : "null";
    if (t === "boolean") return String(v);
    if (t === "string" || t === "function" || depth > 6) return esc(v);
    if (v instanceof Array) { for (i = 0; i < v.length; i++) out.push(json(v[i], depth + 1)); return "[" + out.join(",") + "]"; }
    if (v.constructor !== Object) return esc(v);
    for (k in v) if (v.hasOwnProperty(k)) out.push(esc(k) + ":" + json(v[k], depth + 1));
    return "{" + out.join(",") + "}";
  }
  function put(name, text) {
    var f = new File(root + "/" + name + ".tmp");
    f.encoding = "UTF-8"; f.lineFeed = "Unix"; f.open("w"); f.write(text); f.close(); f.rename(name);
  }
  function tick() {
    if (busy) return;
    busy = true;
    try {
      var list = new Folder(root).getFiles("*.jsx"), i, f, code, r, id;
      for (i = 0; i < list.length; i++) {
        f = list[i]; id = f.displayName.replace(/\.jsx$/, "");
        f.encoding = "UTF-8"; f.open("r"); code = f.read(); f.close(); f.remove();
        try { r = '{"ok":true,"result":' + json($.global.eval(code), 0) + "}"; }
        catch (e) { r = '{"ok":false,"error":' + esc(e) + ',"line":' + (Number(e.line) || 0) + "}"; }
        put(id + ".json", r); calls++;
      }
    } catch (e2) {}
    busy = false;
  }
  put("hello.json", '{"app":' + esc(typeof BridgeTalk === "undefined" ? app.name : BridgeTalk.appName) + ',"version":' + esc(app.version) + "}");
  return { tick: tick };
})();
$.global.lindobeAgent.task = app.scheduleTask("$.global.lindobeAgent.tick()", 200, true);
