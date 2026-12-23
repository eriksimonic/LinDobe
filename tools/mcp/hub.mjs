#!/usr/bin/env node
// hub.mjs: LinDobe's MCP server. It runs natively on Linux and gives an AI assistant the Adobe apps that run under Wine.
//   hub.mjs serve            every installed app behind a few tools (adobe_tools, adobe_call, …): little context, all apps
//   hub.mjs serve APP...     these apps' own tools, listed directly, plus LinDobe's
//   hub.mjs status [--json]  what is installed, set up and running
//   hub.mjs call APP TOOL [JSON]   one call from a terminal or a script
// The apps' tools come from community MCP servers written for Windows (servers.json), started unchanged behind
// windows.mjs, and from LinDobe's own adapters for the apps that had none (adapters/). Paths: the assistant sees and
// gives Linux paths; the apps get Windows ones. One call at a time per app. A dialog that waits for an answer is
// reported, never answered by itself.
import { spawn, execFile } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import readline from "node:readline";
import zlib from "node:zlib";
import { fileURLToPath } from "node:url";
import { DRIVE, drivesOf, toLinuxPath, toWindowsPath, argToWindows, codeToWindows, resultToLinux } from "./winlib.mjs";
import { recorder, watch } from "./watch.mjs";

const HERE = path.dirname(fileURLToPath(import.meta.url));
const SRC = path.resolve(HERE, "../..");
const VERSION = fs.readFileSync(path.join(SRC, "VERSION"), "utf8").trim();
const DATA = path.join(process.env.XDG_DATA_HOME || path.join(os.homedir(), ".local/share"), "lindobe/mcp");
const PREFIX = process.env.WINEPREFIX, LINDOBE = process.env.LINDOBE_BIN || path.join(SRC, "bin/lindobe");
const FLATPAK = fs.existsSync("/.flatpak-info");
const drives = drivesOf(PREFIX), C = path.join(PREFIX, "drive_c");
const wineUser = fs.existsSync(C + "/users") ? fs.readdirSync(C + "/users").find((u) => !/^(public|default)$/i.test(u)) : os.userInfo().username;
const TEMP = path.join(C, "users", wineUser, "AppData/Local/Temp");
const log = (...a) => process.stderr.write("[lindobe-mcp] " + a.join(" ") + "\n");
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const servers = JSON.parse(fs.readFileSync(path.join(HERE, "servers.json"), "utf8"));

// ---------- the installed apps (config/apps.txt has each one's folder; {year} is the newest installed)
const PF = path.join(C, "Program Files/Adobe");
const apps = {};
for (const line of fs.readFileSync(path.join(SRC, "config/apps.txt"), "utf8").split("\n")) {
  const [id, title, folder, program] = line.split("|");
  if (!servers[id]) continue;
  const re = new RegExp("^" + folder.replace("{year}", "20\\d\\d") + "$");
  const dir = (fs.existsSync(PF) ? fs.readdirSync(PF) : []).filter((d) => re.test(d) && fs.existsSync(path.join(PF, d, program))).sort().at(-1);
  apps[id] = { id, title, exe: path.posix.basename(program), file: dir && path.join(PF, dir, program), version: dir, spec: servers[id], chain: Promise.resolve(), pending: null };
}
const installed = () => Object.values(apps).filter((a) => a.file);
const isSetUp = (a) => a.spec.own ? true : a.spec.via ? fs.existsSync(path.join(DATA, "../ae-mcp/config.json")) : fs.existsSync(entryOf(a));
const homeOf = (a) => path.join(DATA, a.id, a.spec.dir || "");
const entryOf = (a) => path.join(homeOf(a), a.spec.entry);

// ---------- Windows programs
function pipe(args, { timeout = 30000, input, env } = {}) {
  return new Promise((ok) => {
    const p = execFile(LINDOBE, ["pipe", ...args], { timeout, killSignal: "SIGKILL", maxBuffer: 1 << 28, env: { ...process.env, ...env } },
      (e, stdout, stderr) => ok({ code: e ? e.code ?? 1 : 0, killed: !!e?.killed, stdout, stderr }));
    p.stdin.on("error", () => {}); p.stdin.end(input || "");
  });
}
async function running(a) {
  if (!FLATPAK) {   // our own processes tell faster than Wine does
    const real = fs.realpathSync(PREFIX);
    for (const pid of fs.readdirSync("/proc")) if (/^\d+$/.test(pid)) try {
      const argv = fs.readFileSync(`/proc/${pid}/cmdline`, "utf8").split("\0")[0];
      if (argv.split(/[\\/]/).pop().toLowerCase() !== a.exe.toLowerCase() || !/adobe/i.test(argv)) continue;
      const pre = /(?:^|\0)WINEPREFIX=([^\0]*)/.exec(fs.readFileSync(`/proc/${pid}/environ`, "utf8"))?.[1];
      if (pre && fs.realpathSync(pre) === real) return true;
    } catch {}
    return false;
  }
  return (await pipe(["tasklist", "/fo", "csv", "/nh"])).stdout.toLowerCase().includes(`"${a.exe.toLowerCase()}"`);
}
const LOOK = [path.join(SRC, "lib/winlook.exe"), path.join(process.env.LINDOBE_HOME || "", "winlook.exe")].find((f) => fs.existsSync(f));
async function windowsOf(a) {
  if (!LOOK || !(await running(a))) return [];
  const { stdout } = await pipe([LOOK, "list", a.exe], { timeout: 15000 });
  return stdout.split(/\r?\n/).filter((l) => l && l[0] !== "#").map((l) => {
    const [handle, kind, rect, cls, title, ...rest] = l.split("\t");
    return { handle, kind, rect: rect?.split(",").map(Number), class: cls, title, text: rest.filter((r) => r.startsWith("text:")).map((r) => r.slice(5)).filter((r) => !/^OS_\w+$/.test(r)).slice(0, 40),
      buttons: rest.filter((r) => r.startsWith("button:")).map((r) => r.slice(7)) };
  });
}
const dialogsOf = async (a) => (await windowsOf(a)).filter((w) => w.kind === "dialog");
const describe = (ds) => ds.map((d) => `"${d.title || d.class}" (window ${d.handle})${d.text.length ? ": " + d.text.join(" / ") : ""}${d.buttons.length ? " [buttons: " + d.buttons.join(", ") + "]" : ""}`).join("\n");
async function picture(handle) {   // PNG of one window
  const bmp = path.join(TEMP, `lindobe-shot-${process.pid}.bmp`);
  const r = await pipe([LOOK, "shot", handle, toWindowsPath(bmp, drives)]);
  if (r.code || !fs.existsSync(bmp)) throw new Error("no picture of window " + handle + ": " + (r.stdout + r.stderr).trim());
  const b = fs.readFileSync(bmp); fs.unlinkSync(bmp);
  const w = b.readInt32LE(18), h = Math.abs(b.readInt32LE(22)), off = b.readUInt32LE(10), raw = Buffer.alloc((w * 3 + 1) * h);
  for (let y = 0; y < h; y++) for (let x = 0, o = y * (w * 3 + 1) + 1, i = off + y * w * 4; x < w; x++, i += 4, o += 3) { raw[o] = b[i + 2]; raw[o + 1] = b[i + 1]; raw[o + 2] = b[i]; }
  const chunk = (t, d) => { const c = Buffer.concat([Buffer.from(t), d]), n = Buffer.alloc(4), crc = Buffer.alloc(4); n.writeUInt32BE(d.length); crc.writeUInt32BE(zlib.crc32(c)); return Buffer.concat([n, c, crc]); };
  const head = Buffer.alloc(13); head.writeUInt32BE(w, 0); head.writeUInt32BE(h, 4); head[8] = 8; head[9] = 2;
  return Buffer.concat([Buffer.from("89504e470d0a1a0a", "hex"), chunk("IHDR", head), chunk("IDAT", zlib.deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]);
}

// ---------- starting and closing an app
function launch(a, args) {
  const [cmd, argv] = FLATPAK ? ["flatpak-spawn", ["--host", "flatpak", "run", "--command=lindobe", process.env.FLATPAK_ID || "io.github.le_birnes.LinDobe", a.id, ...args]] : [LINDOBE, [a.id, ...args]];
  spawn(cmd, argv, { detached: true, stdio: "ignore", env: process.env }).unref();
}
async function startApp(a, args = []) {
  if (await running(a)) { if (!args.length) return "already running"; launch(a, args); return "already running; opening " + args.length + " file(s)"; }   // a second start hands its files to the open app
  if (a.own?.startArgs) args = [...(await a.own.startArgs()), ...args];
  launch(a, args);
  for (let i = 0; i < 120; i++) { await sleep(500); if (await running(a)) break; }
  if (!(await running(a))) throw new Error(`${a.title} did not start; see the newest ${a.id}-*.log in ${process.env.LINDOBE_HOME}/logs`);
  for (let i = 0; i < 180; i++) {   // up: its main window is there, or a dialog wants an answer
    const w = await windowsOf(a);
    if (w.some((x) => x.kind === "dialog" && (x.buttons.length || x.text.length))) return "started, but a dialog is open:\n" + describe(w.filter((x) => x.kind === "dialog"));
    if (w.some((x) => x.kind === "main" && x.rect[2] > 600 && x.rect[3] > 400)) { await sleep(3000); return "started"; }
    await sleep(1000);
  }
  return "started, but no main window after 3 minutes";
}
async function quitApp(a) {
  if (!(await running(a))) return "not running";
  await pipe([LOOK, "close", a.exe]);
  for (let i = 0; i < 60; i++) {
    await sleep(1000);
    if (!(await running(a))) return "closed";
    const d = i > 2 ? await dialogsOf(a) : [];
    if (d.length) return "it asks before closing:\n" + describe(d);
  }
  return "still closing after a minute";
}

// ---------- an app's MCP server
class Child {
  constructor(a) { this.a = a; this.pending = new Map(); this.n = 0; this.tools = []; }
  command() {
    const { a } = this, s = a.spec;
    if (s.via) return [[path.join(DATA, "../ae-mcp/lindobe-ae-mcp.mjs")], { AE_MCP_ENABLE_EVAL: process.env.AE_MCP_ENABLE_EVAL ?? "1" }];   // adobe_script, as in the other apps
    const env = { LINDOBE_BIN: LINDOBE, LINDOBE_WINE_USER: wineUser, LINDOBE_APP_EXE: toWindowsPath(a.file, drives) };
    for (const [k, v] of Object.entries(s.env)) env[k] = v.replace("{temp}", TEMP).replace("{data}", DATA).replace("{home}", path.join(C, "users", wineUser));
    if (s.exeEnv) env[s.exeEnv] = env.LINDOBE_APP_EXE;
    if (s.platform) env.LINDOBE_MCP_PLATFORM = s.platform;
    return [["--import", path.join(HERE, "windows.mjs"), entryOf(a)], env];
  }
  async stop() {
    const p = this.proc; if (!p || p.exitCode !== null || p.signalCode) return;
    const ended = new Promise((ok) => p.once("exit", ok)); p.kill();
    if (await Promise.race([ended, sleep(4000).then(() => "late")]) === "late") { p.kill("SIGKILL"); await ended; }
  }
  start() {
    return this.ready ??= (async () => {
      this.tools = [];
      if (!isSetUp(this.a)) throw new Error(`${this.a.title}: not set up yet; run: lindobe mcp setup ${this.a.id}`);
      const [argv, env] = this.command();
      this.proc = spawn(process.execPath, argv, { cwd: os.homedir(), env: { ...process.env, ...env }, stdio: ["pipe", "pipe", "pipe"] });
      this.proc.stdin.on("error", () => {});
      const gone = (why) => { this.ready = null; for (const p of this.pending.values()) p.no(new Error(why)); this.pending.clear(); };
      this.proc.on("error", (e) => gone(e.message));
      this.proc.on("exit", (code) => gone(`${this.a.title}'s MCP server ended (${code})` + (this.last ? ": " + this.last : "")));
      readline.createInterface({ input: this.proc.stdout }).on("line", (line) => {
        let m; try { m = JSON.parse(line); } catch { return; }
        if (m.method && m.id !== undefined) return this.send({ id: m.id, ...(m.method === "ping" ? { result: {} } : { error: { code: -32601, message: "not supported" } }) });
        const p = this.pending.get(m.id); if (!p) return;
        this.pending.delete(m.id); m.error ? p.no(new Error(m.error.message)) : p.ok(m.result);
      });
      readline.createInterface({ input: this.proc.stderr }).on("line", (l) => { if (l.trim()) this.last = l; if (process.env.LINDOBE_MCP_DEBUG) log(this.a.id + ": " + l); });
      await this.request("initialize", { protocolVersion: "2025-06-18", capabilities: {}, clientInfo: { name: "lindobe", version: VERSION } });
      this.send({ method: "notifications/initialized" });
      for (let cursor; ;) { const r = await this.request("tools/list", cursor ? { cursor } : {}); this.tools.push(...r.tools); if (!(cursor = r.nextCursor)) break; }
      this.tools = this.tools.filter((t) => !this.a.spec.hide?.includes(t.name));
    })().catch((e) => { this.ready = null; throw e; });
  }
  send(m) { this.proc.stdin.write(JSON.stringify({ jsonrpc: "2.0", ...m }) + "\n"); }
  request(method, params) { const id = ++this.n; return new Promise((ok, no) => { this.pending.set(id, { ok, no }); this.send({ id, method, params }); }); }
  call(name, args) { return this.request("tools/call", { name, arguments: args }); }
}
const ctx = { pipe, running, startApp, launch, sleep, TEMP, PREFIX, C, drives, wineUser, toWin: (p) => DRIVE.test(p) ? p : toWindowsPath(path.resolve(p), drives), toLinux: (p) => DRIVE.test(p) ? toLinuxPath(p, drives) : path.resolve(p), codeToWindows: (c) => codeToWindows(c, drives), log };
async function serverOf(a) {
  if (!a.server) {
    if (a.spec.own) { a.own = (await import(`./adapters/${a.spec.own}.mjs`)).default({ ...ctx, app: a }); a.server = { tools: a.own.tools, start: async () => {}, call: async (n, x) => a.own.call(n, x) }; }
    else a.server = new Child(a);
  }
  await a.server.start(); return a.server;
}

// ---------- one call
const note = recorder(DATA);   // lindobe mcp watch shows it
const text = (t, isError = false) => ({ content: [{ type: "text", text: typeof t === "string" ? t : JSON.stringify(t, null, 1) }], ...(isError && { isError }) });
const NO_START = /(_status|_version|_info|_reference|_guide|_help|list_commands|_capabilities)$/;
const APP_GONE = /The remote server machine does not exist or is unavailable|RPC server is unavailable/i;
async function callApp(a, tool, args = {}, own) {
  if (!a?.file) return text(`${a ? a.title + " is not installed" : "no such app"}. Installed: ${installed().map((x) => x.id).join(", ")}`, true);
  const server = await serverOf(a);
  if (!own && !server.tools.some((t) => t.name === tool)) {
    const near = server.tools.map((t) => t.name).filter((n) => tool.split(/[_-]/).some((w) => w.length > 3 && n.includes(w))).slice(0, 12);
    return text(`${a.title} has no tool "${tool}".${near.length ? " Similar: " + near.join(", ") : ""} Look with adobe_tools.`, true);
  }
  if (a.pending) return text(`${a.title} is still working on "${a.pending}"; adobe_wait gives its result.${describeOpen(await dialogsOf(a))}`, true);
  const run = async () => {
    a.pending = tool; const end = note(a.id, tool, args);
    try {
      const r = await work(), t = r?.content?.find((c) => c.type === "text")?.text; end(!r?.isError && !/^\s*\{\s*"(success|ok)"\s*:\s*false\b/.test(t), t); return r;
    } catch (e) { end(false, e.message); return text(`${a.title}: ${e.message}`, true); } finally { a.pending = null; }
  };
  const work = async () => {
      if (!NO_START.test(tool) && !a.own?.noStart?.(tool)) { const s = await startApp(a); if (s.includes("dialog is open")) return text(`${a.title}: ${s}`, true); }
      if (a.spec.warm && !server.warm && tool !== a.spec.warm) { server.warm = true; await server.call(a.spec.warm, {}).catch(() => {}); }
      if (own) return await own();
      const r = await server.call(tool, argToWindows(args, drives));
      if (!r?.isError || !APP_GONE.test(r.content?.find((c) => c.type === "text")?.text)) return r;
      // the server still holds the app that was open before this one: nothing ran. A fresh server finds the new one.
      await server.stop?.(); await server.start(); return await server.call(tool, argToWindows(args, drives));
  };
  a.job = (a.chain = a.chain.then(run, run)); a.jobName = tool;
  return waitFor(a);
}
const PATIENCE = Number(process.env.LINDOBE_MCP_PATIENCE || 240);   // seconds before a long call hands back control
async function waitFor(a) {
  const job = a.job, tool = a.jobName;
  // while it works, look for a dialog: the app waits for a person then, and so would the assistant, forever
  let done = false; job.finally(() => { done = true; });
  let seen = "";
  for (let t = 0; !done;) {
    await Promise.race([job, sleep(1000)]); t++;
    if (!done && t >= PATIENCE) return text(`${a.title} is still working on "${tool}". Get its result with adobe_wait.`);
    if (done || t < 15 || t % 10) continue;
    const d = describe(await dialogsOf(a));
    if (!done && d && d === seen) return text(`${a.title} shows a dialog and waits:\n${d}\nThe call "${tool}" is still open. Look with adobe_screenshot; answer with adobe_dialog only when it is clear what it does, else ask the user.`, true);
    seen = d;
  }
  const r = await job; a.job = null;
  for (const c of r?.content || []) if (c.type === "text") c.text = resultToLinux(c.text, drives);
  if (r?.structuredContent) r.structuredContent = JSON.parse(resultToLinux(JSON.stringify(r.structuredContent), drives));
  return r;
}
const describeOpen = (d) => (d.length ? "\nOpen dialog:\n" + describe(d) : "");

// ---------- LinDobe's own tools
const SCRIPT = {   // the tool of each server that runs code, and its argument
  photoshop: ["photoshop_execute_script", "code", true], indesign: ["script_run", "code"], premiere: ["execute_extendscript", "code", "__result"],
  aftereffects: ["ae_do", null, true], audition: ["audition_run_script", "code"], animate: ["run_custom_jsfl", "code"], encoder: ["encoder_run_script", "code"],
  bridge: ["bridge_run_script", "code"], acrobat: ["acrobat_run_javascript", "code"] };
// ExtendScript over COM for an app whose server has no tool for it: the result comes back as UTF-8 in a file
async function comScript(a, code) {
  const id = `lindobe-com-${process.pid}-${Date.now()}`, f = (e) => path.join(TEMP, id + e), w = (e) => toWindowsPath(f(e), drives);
  fs.writeFileSync(f(".jsx"), "\ufeff" + `(function () { var r, ok = true; try { r = eval(${JSON.stringify(codeToWindows(code, drives))}); r = r === undefined ? "" : String(r); } catch (e) { ok = false; r = e + (e.line ? " (line " + e.line + ")" : ""); }
  var o = new File(${JSON.stringify(w(".txt").replace(/\\/g, "/"))}); o.encoding = "UTF-8"; o.open("w"); o.write((ok ? "1" : "0") + r); o.close(); })();`);
  fs.writeFileSync(f(".vbs"), `On Error Resume Next\r\nSet a = CreateObject("${a.spec.com}")\r\na.DoJavaScriptFile "${w(".jsx")}"\r\nIf Err.Number <> 0 Then WScript.Echo Err.Description\r\n`);
  try {
    const r = await pipe(["cscript", "//nologo", w(".vbs")], { timeout: 0 });
    if (!fs.existsSync(f(".txt"))) throw new Error("the script did not run: " + (r.stdout + r.stderr).trim());
    const out = fs.readFileSync(f(".txt"), "utf8"); return text(out.slice(1), out[0] === "0");
  } finally { for (const e of [".jsx", ".vbs", ".txt"]) fs.rmSync(f(e), { force: true }); }
}
const appArg = { type: "string", enum: installed().map((a) => a.id), description: "The app" };
const obj = (properties, required = []) => ({ type: "object", properties, required, additionalProperties: false });
const LOCAL = [
  { name: "adobe_status", description: "The Adobe apps on this Linux computer (they run under Wine through LinDobe): version, whether set up for MCP, whether running, open dialogs. Start here.", inputSchema: obj({}) },
  { name: "adobe_start", description: "Start an app and wait until its window is up. Calls to an app start it by themselves; use this to start one early, or with files to open.", inputSchema: obj({ app: appArg, files: { type: "array", items: { type: "string" }, description: "Linux paths of files to open" } }, ["app"]) },
  { name: "adobe_quit", description: "Close an app like its window's X does. Unsaved documents make it ask; the question is returned, not answered.", inputSchema: obj({ app: appArg }, ["app"]) },
  { name: "adobe_screenshot", description: "A picture of an app's window, or of one of its dialogs.", inputSchema: obj({ app: appArg, window: { type: "string", description: "A window handle from adobe_windows; default: an open dialog, else the main window" } }, ["app"]) },
  { name: "adobe_windows", description: "The app's open windows: dialogs with their text and buttons, panels, the main window.", inputSchema: obj({ app: appArg }, ["app"]) },
  { name: "adobe_wait", description: "Wait for the call an app is still working on (a render, an export, or one that a dialog held up) and get its result.", inputSchema: obj({ app: appArg }, ["app"]) },
  { name: "adobe_dialog", description: "Answer a dialog: press one of its buttons by its text, click at a point of its picture (adobe_screenshot; Adobe draws most buttons itself), or send Esc. Look at it first. Terms, licences, payments, sign-ins and deletions are the user's to answer.", inputSchema: obj({ app: appArg, window: { type: "string" }, button: { type: "string", description: "The button's text" }, x: { type: "integer", description: "Point in the dialog's picture, in pixels" }, y: { type: "integer" } }, ["app", "window"]) },
];
const FACADE = [
  { name: "adobe_tools", description: "Find an app's tools. Without a query: their names. With a query (words, or an exact name): the matching tools with their arguments. The apps have 20 to 450 tools each.", inputSchema: obj({ app: appArg, query: { type: "string" } }, ["app"]) },
  { name: "adobe_call", description: "Call one of an app's tools (see adobe_tools). Give Linux paths. The app is started when needed.", inputSchema: obj({ app: appArg, tool: { type: "string" }, arguments: { type: "object", additionalProperties: true } }, ["app", "tool"]) },
  { name: "adobe_script", description: "Run a script in an app, in its own language (start it with a // comment in a few words: the person at the computer sees it): ExtendScript (Photoshop, Illustrator, InDesign, After Effects, Premiere, Audition, Media Encoder, Bridge), JSFL (Animate), Acrobat JavaScript. Linux paths in string literals work. Returns the script's result.", inputSchema: obj({ app: appArg, code: { type: "string" } }, ["app", "code"]) },
];
// "Media Encoder", "mediaencoder", "Adobe Premiere Pro" and "premiere" all name an app
const appId = (n) => { const k = (t) => String(t).toLowerCase().replace(/[^a-z]/g, "").replace(/^adobe/, ""); return !n || apps[n] ? n : Object.values(apps).find((a) => k(a.title) === k(n) || k(a.id) === k(n))?.id ?? n; };
async function local(name, x) {
  x = { ...x, app: appId(x.app) };
  const a = apps[x.app];
  if (a?.file && /_(start|quit|screenshot|dialog)$/.test(name)) { const end = note(a.id, name, { ...x, app: undefined, window: undefined }); try { const r = await localCall(name, x, a); end(!r?.isError); return r; } catch (e) { end(false, e.message); throw e; } }
  return localCall(name, x, a);
}
async function localCall(name, x, a) {
  if (name !== "adobe_status" && !a?.file) return text("no such app here. Installed: " + installed().map((i) => i.id).join(", "), true);
  switch (name) {
    case "adobe_status": return text(await Promise.all(installed().map(async (i) => { const up = await running(i), d = up ? await dialogsOf(i) : [];
      return { app: i.id, version: i.version, ready: isSetUp(i) || `run: lindobe mcp setup ${i.id}`, running: up, ...(i.pending && { workingOn: i.pending }), ...(d.length && { dialogs: describe(d) }) }; })));
    case "adobe_start": { await serverOf(a).catch(() => {}); const s = await startApp(a, (x.files || []).map((f) => path.resolve(f))); if (s === "already running" && x.files?.length) spawn(LINDOBE, [a.id, ...x.files], { detached: true, stdio: "ignore" }).unref(); return text(`${a.title}: ${s}`); }
    case "adobe_quit": return text(`${a.title}: ${await quitApp(a)}`);
    case "adobe_wait": return a.job ? waitFor(a) : text(`${a.title} has no open call`);
    case "adobe_windows": return text(await windowsOf(a));
    case "adobe_screenshot": { const w = await windowsOf(a); const h = x.window || (w.find((i) => i.kind === "dialog") || w.filter((i) => i.kind === "main").sort((p, q) => q.rect[2] * q.rect[3] - p.rect[2] * p.rect[3])[0])?.handle;
      return h ? { content: [{ type: "image", data: (await picture(h)).toString("base64"), mimeType: "image/png" }] } : text("no window open", true); }
    case "adobe_dialog": return text((await pipe(x.button ? [LOOK, "press", x.window, x.button] : x.x !== undefined ? [LOOK, "click", x.window, `${x.x},${x.y}`] : [LOOK, "key", x.window, "esc"])).stdout.trim());
    case "adobe_tools": { const s = await serverOf(a), q = (x.query || "").toLowerCase().trim();
      if (!q) return text(`${a.title}: ${s.tools.length} tools\n` + s.tools.map((t) => t.name).join(", "));
      const exact = s.tools.filter((t) => t.name.toLowerCase() === q); if (exact.length) return text(exact);
      const words = q.split(/[\s_-]+/), hit = s.tools.map((t) => [words.reduce((n, w) => n + (t.name.toLowerCase().includes(w) ? 3 : 0) + ((t.description || "").toLowerCase().includes(w) ? 1 : 0), 0), t]).filter((h) => h[0]).sort((p, r) => r[0] - p[0]).slice(0, 8);
      return text(hit.map(([, t]) => ({ name: t.name, description: (t.description || "").slice(0, 600), inputSchema: t.inputSchema }))); }
    case "adobe_call": return callApp(a, x.tool, x.arguments);
    case "adobe_script": { if (a.spec.com) return callApp(a, "adobe_script", { code: x.code }, () => comScript(a, x.code));
      const s = SCRIPT[a.id]; if (!s) return text(`${a.title} has no scripting; use adobe_tools`, true);
      // the servers run code inside a function: hand back the value of its last expression, unless it returns one itself
      const code = !s[2] || /(^|[\n;}])\s*return\b/.test(x.code) ? x.code : `return ${s[2] === true ? "" : s[2]}(eval(${JSON.stringify(codeToWindows(x.code, drives)).replace(/[\u007f-\uffff]/g, (c) => "\\u" + c.charCodeAt(0).toString(16).padStart(4, "0"))}));`;
      return callApp(a, s[0], s[1] ? { [s[1]]: code } : { operation: "eval.run", args: { code } }); }
  }
}

// ---------- MCP over stdio
async function serve(only) {
  const direct = only.map((id) => apps[id] || (log("unknown app: " + id), null)).filter(Boolean);
  const table = new Map();
  const list = async () => {
    const out = [...LOCAL, ...(direct.length ? [] : FACADE)]; table.clear();
    for (const a of direct) try { for (const t of (await serverOf(a)).tools) if (!table.has(t.name)) { table.set(t.name, a); out.push(t); } } catch (e) { log(e.message); }
    return out;
  };
  const send = (m) => process.stdout.write(JSON.stringify({ jsonrpc: "2.0", ...m }) + "\n");
  const handle = async (m) => {
    const { id, method, params } = m;
    if (id === undefined) return;
    try {
      if (method === "initialize") return send({ id, result: { protocolVersion: params?.protocolVersion || "2025-06-18", capabilities: { tools: {} }, serverInfo: { name: "lindobe", version: VERSION },
        instructions: "Adobe apps running on Linux through LinDobe. Give and expect Linux paths. Start with adobe_status" + (direct.length ? "." : "; find tools with adobe_tools and run them with adobe_call; adobe_script runs code in an app.") + " One call at a time per app. If a call reports a dialog, look at it with adobe_screenshot before answering it; terms, payments, sign-ins and deletions are for the user. Work on copies or save under new names unless told otherwise." } });
      if (method === "ping") return send({ id, result: {} });
      if (method === "tools/list") return send({ id, result: { tools: await list() } });
      if (method === "tools/call") {
        const { name, arguments: x = {} } = params, own = LOCAL.concat(FACADE).some((t) => t.name === name);
        if (!own && !table.size) await list();
        return send({ id, result: own ? await local(name, x) : table.has(name) ? await callApp(table.get(name), name, x) : text(`no tool "${name}"`, true) });
      }
      send({ id, error: { code: -32601, message: "method not found: " + method } });
    } catch (e) { send(method === "tools/call" ? { id, result: text(e.message, true) } : { id, error: { code: -32000, message: e.message } }); }
  };
  const rl = readline.createInterface({ input: process.stdin });
  rl.on("line", (l) => { let m; try { m = JSON.parse(l); } catch { return; } for (const x of [].concat(m)) handle(x); });
  rl.on("close", () => stop());
}
const stop = (code = 0) => { for (const a of Object.values(apps)) { a.server?.proc?.kill(); a.own?.stop?.(); } process.exit(code); };
process.on("SIGTERM", () => stop()); process.on("SIGINT", () => stop());

const [cmd, ...rest] = process.argv.slice(2);
if (cmd === "serve") serve(rest);
else if (cmd === "watch") watch(DATA, { all: rest.includes("--all") });
else if (cmd === "status") {
  const s = JSON.parse((await local("adobe_status", {})).content[0].text);
  console.log(rest[0] === "--json" ? JSON.stringify(s) : s.map((i) => `${i.version.padEnd(26)} ${i.ready === true ? "ready" : i.ready}${i.running ? ", running" : ""}${i.dialogs ? "\n  " + i.dialogs : ""}`).join("\n") || "no Adobe app found in " + PREFIX);
  stop();
} else if (cmd === "call") {
  const [app, tool, json] = rest, own = LOCAL.concat(FACADE).some((t) => t.name === app);
  const r = await (own ? local(app, JSON.parse(tool || "{}")) : callApp(apps[app], tool, JSON.parse(json === "-" ? fs.readFileSync(0, "utf8") : json || "{}")));
  for (const c of r.content) if (c.type === "text") console.log(c.text); else { const f = path.join(os.tmpdir(), `lindobe-mcp-${Date.now()}.${c.mimeType?.split("/")[1] || "bin"}`); fs.writeFileSync(f, Buffer.from(c.data || "", "base64")); console.log(f); }
  stop(r.isError ? 1 : 0);
} else { console.error("usage: hub.mjs serve [APP...] | status [--json] | call APP TOOL [JSON]"); process.exit(2); }
