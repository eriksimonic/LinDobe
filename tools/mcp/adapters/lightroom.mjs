// lightroom.mjs: Adobe Lightroom (the cloud one) through its own controller channel, the one Adobe made for hardware
// consoles: a WebSocket on this computer. The person turns it on once (Preferences > Interface > Enable external
// controllers, then a restart) and accepts LinDobe in Lightroom's own question the first time.
// The protocol's description: github.com/synthet/lightroom-mcp, docs/controller-api.md.
import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import { text, obj } from "./mailbox.mjs";
const NAMES = { exposure: "Exposure2012", contrast: "Contrast2012", highlights: "Highlights2012", shadows: "Shadows2012", whites: "Whites2012", blacks: "Blacks2012", clarity: "Clarity2012", temperature: "Temperature", tint: "Tint", vibrance: "Vibrance", saturation: "Saturation", texture: "Texture", dehaze: "Dehaze" };
export default function lightroom(ctx) {
  const local = path.join(ctx.C, "users", ctx.wineUser, "AppData/Local/Adobe/Lightroom CC"), keep = path.join(ctx.PREFIX, "lindobe-lightroom-client.json");
  let ws = null; const open = new Map();
  function port() { try { return JSON.parse(fs.readFileSync(path.join(local, "Connections/connections.json"), "utf8")).port; } catch { return 7682; } }
  function ask(message, params = [], seconds = 60, object = null) {
    return new Promise((ok, no) => {
      const requestId = crypto.randomUUID(), t = setTimeout(() => { open.delete(requestId); no(new Error(message === "register" ? "Lightroom waits for you to accept LinDobe in its window (adobe_screenshot shows it); then call again" : "Lightroom did not answer " + message)); }, seconds * 1000);
      open.set(requestId, (m) => { clearTimeout(t); open.delete(requestId); m.success === false ? no(new Error(`${message}: ${JSON.stringify(m.error ?? m.response ?? "refused")}`)) : ok(m.response); });
      ws.send(JSON.stringify({ requestId, object, message, params }));
    });
  }
  async function connect() {
    if (ws?.readyState === 1) return;
    let s;
    for (let i = 0; ; i++) {
      s = new WebSocket(`ws://127.0.0.1:${port()}`);
      if (await new Promise((r) => { s.onopen = () => r(true); s.onerror = () => r(false); })) break;
      if (i >= 20) throw new Error("Lightroom's controller channel is off. In Lightroom: Edit > Preferences > Interface > Enable external controllers, then restart it. LinDobe cannot turn this on for you.");
      await ctx.sleep(1000);
    }
    s.onmessage = (e) => { let m; try { m = JSON.parse(e.data); } catch { return; } open.get(m.requestId)?.(m); };
    s.onclose = () => { if (ws === s) ws = null; };
    ws = s;
    let id; try { id = JSON.parse(fs.readFileSync(keep, "utf8")).id; } catch {}
    const r = await ask("register", ["LinDobe", "1.0", ...(id ? [id] : [])], 90).catch((e) => { s.close(); ws = null; throw e; });
    if (Array.isArray(r) && r[0]) fs.writeFileSync(keep, JSON.stringify({ id: r[0] }), { mode: 0o600 });
  }
  const one = (v) => Array.isArray(v) && v.length === 1 ? v[0] : v;
  const id = (k) => NAMES[k.toLowerCase()] || k;
  return {
    tools: [
      { name: "lightroom_get", description: "Read develop sliders of the photo in front (exposure, contrast, highlights, shadows, whites, blacks, temperature, tint, vibrance, saturation, texture, clarity, dehaze, or Camera Raw ids), each with its range. The scale is the controller's own; temperature is 0 to 100.", inputSchema: obj({ settings: { type: "array", items: { type: "string" } } }) },
      { name: "lightroom_set", description: "Move develop sliders of the photo in front, for example {\"exposure\": 0.5, \"shadows\": 30}. Read back afterwards.", inputSchema: obj({ settings: { type: "object", additionalProperties: { type: "number" } } }, ["settings"]) },
      { name: "lightroom_view", description: "Switch the view: loupe, square_grid, dynamic_grid, compare. Lightroom saves edits when it leaves the photo, for example to square_grid.", inputSchema: obj({ view: { enum: ["loupe", "square_grid", "dynamic_grid", "compare"] } }, ["view"]) },
      { name: "lightroom_next", description: "Go to the next or the previous photo.", inputSchema: obj({ direction: { enum: ["next", "previous"], default: "next" } }) },
      { name: "lightroom_render", description: "Lightroom's preview of the photo in front with its edits, as a JPEG file.", inputSchema: obj({ output: { type: "string", description: "Where to copy the picture" } }) },
      { name: "lightroom_undo", description: "Undo or redo the last step.", inputSchema: obj({ redo: { type: "boolean" } }) },
      { name: "lightroom_message", description: "Send any message of Lightroom's controller API, for example getPresetIDs, applyPreset, setRating, getRating, selectTool, renameMaskGroup, setAutoTone.", inputSchema: obj({ message: { type: "string" }, params: { type: "array", items: {} } }, ["message"]) },
    ],
    async call(name, x) {
      await connect();
      const read = async (keys) => { const o = {}; for (const k of keys) { try { const v = one(await ask("getValue", [id(k)])), r = await ask("getRange", [id(k)]); o[k] = { value: typeof v === "number" ? Math.round(v * 1000) / 1000 : v, range: Array.isArray(r) ? r.slice(0, 2) : r }; } catch (e) { o[k] = String(e.message); } } return o; };
      switch (name) {
        case "lightroom_get": return text(await read(x.settings?.length ? x.settings : Object.keys(NAMES)));
        case "lightroom_set": for (const [k, v] of Object.entries(x.settings)) await ask("setValue", [id(k), v]); return text(await read(Object.keys(x.settings)));
        case "lightroom_view": await ask("showView", [x.view]); return text("showing " + x.view);
        case "lightroom_next": await ask(x.direction === "previous" ? "previousPhoto" : "nextPhoto"); return text("moved");
        case "lightroom_undo": await ask(x.redo ? "redo" : "undo"); return text("done");
        case "lightroom_message": return text((await ask(x.message, x.params || [])) ?? "done");
        case "lightroom_render": {
          const r = one(await ask("renderImage", ["base64"], 120)), b = typeof r === "string" ? r.replace(/^data:[^,]*,/, "") : null;
          if (!b) return text(r);
          if (x.output) { x.output = ctx.toLinux(x.output); fs.mkdirSync(path.dirname(x.output), { recursive: true }); fs.writeFileSync(x.output, Buffer.from(b, "base64")); }
          return { content: [...(x.output ? [{ type: "text", text: x.output }] : []), { type: "image", data: b, mimeType: "image/jpeg" }] };
        }
      }
    },
    stop() { ws?.close(); },
  };
}
