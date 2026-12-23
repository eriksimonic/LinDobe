// lindobe mcp watch: what the assistant is doing in the Adobe apps, live in a terminal. The hub writes one line per
// call to activity.jsonl in the user's data folder; nothing leaves the computer. --all shows the whole file first.
import fs from "node:fs"; import path from "node:path";

const MAX = 2e6;   // bytes of history kept
export const fileIn = (data) => path.join(data, "activity.jsonl");
/** a call's arguments in a few words: the values a person would recognise */
export function gist(args) {
  const out = [], short = (s) => { s = String(s).replace(/\s+/g, " ").trim(); return s.length > 56 ? s.slice(0, 55) + "…" : s; };
  const visit = (k, v) => {
    if (v === null || v === undefined || v === "" || typeof v === "boolean") return;
    if (Array.isArray(v)) return v.length <= 3 ? v.forEach((x) => visit(k, x)) : void out.push(`${k} ×${v.length}`);
    if (typeof v === "object") return Object.entries(v).forEach(([a, b]) => visit(a, b));
    if (typeof v === "string" && /^(\/|[A-Za-z]:\\)/.test(v) && v.length < 1000 && !v.includes("\n")) return void out.push(path.basename(v.replaceAll("\\", "/")));
    if (/^(code|script|jsx)$/.test(k)) {   // a script: the comment it opens with says best what it does, else its first real line
      const w = /^return \w*\(eval\(("[\s\S]*")\)\);?\s*$/.exec(v); if (w) try { v = JSON.parse(w[1]); } catch { /* as it is */ }   // the hub's own wrapping
      const l = String(v).split("\n").map((x) => x.trim()).filter(Boolean), c = /^(?:\/\/|\/\*+)\s*(.+?)\s*(?:\*\/)?$/.exec(l[0] || "");
      v = c ? c[1] : l.find((x) => !/^(\/\/|\/\*|\*|try\b|\(function|var \w+;?$)/.test(x)) || v;
    }
    out.push(typeof v === "number" ? `${k} ${Math.round(v * 100) / 100}` : short(v));
  };
  visit("", args); return out.slice(0, 5).join("  ");
}
/** the reason in an error reply, which may be JSON */
function reason(t) {
  try { const o = JSON.parse(t), m = o.message || o.error?.message || o.error; if (typeof m === "string") t = m; } catch { /* plain text */ }
  return String(t).split("\n").find((l) => l.trim())?.trim().slice(0, 160) || "";
}
export function recorder(data) {
  const f = fileIn(data); let n = 0;
  const put = (o) => { try { fs.mkdirSync(data, { recursive: true });
    if (fs.existsSync(f) && fs.statSync(f).size > MAX) fs.writeFileSync(f, fs.readFileSync(f, "utf8").slice(-MAX / 2).replace(/^[^\n]*\n/, ""), { mode: 0o600 });
    fs.appendFileSync(f, JSON.stringify(o) + "\n", { mode: 0o600 }); } catch { /* a full disk must not stop the work */ } };
  /** note a call; returns the function that notes its end */
  return (app, tool, args) => {
    const id = `${process.pid}-${++n}`, t = Date.now(); put({ t, id, app, tool, what: gist(args) });
    return (ok, why = "") => put({ t: Date.now(), id, app, done: true, ok, ms: Date.now() - t, ...(!ok && { why: reason(why) }) });
  };
}

const BADGE = { photoshop: ["Ps", "49;168;255"], illustrator: ["Ai", "255;154;0"], indesign: ["Id", "255;51;102"], premiere: ["Pr", "153;153;255"], aftereffects: ["Ae", "153;153;255"],
  audition: ["Au", "0;228;187"], animate: ["An", "255;140;40"], encoder: ["Me", "153;153;255"], bridge: ["Br", "232;160;60"], acrobat: ["Ac", "255;60;50"], lightroom: ["Lr", "49;168;255"], lightroomclassic: ["LrC", "175;200;225"] };
const paint = (c, s) => `\x1b[${c}m${s}\x1b[0m`, SPIN = "⠋⠙⠹⠸⠼⠴⠦⠧⠇⠏";
export function watch(data, { all = false, out = process.stdout } = {}) {
  const f = fileIn(data), open = new Map(); let at = 0, rest = "", live = 0, tick = 0;
  const width = () => (out.columns || 100) - 1;
  const line = (e, end) => {
    const [b, rgb] = BADGE[e.app] || ["··", "200;200;200"], tool = e.tool.replace(new RegExp(`^(${e.app}|adobe|ae|acrobat|encoder|bridge|lightroom)_`), "").replaceAll("_", " ");
    const mark = !end ? paint("38;2;255;180;60", SPIN[tick % 10]) : end.ok ? paint("38;2;90;220;130", "✓") : paint("38;2;255;90;80", "✗");
    const time = ((end ? end.ms : Date.now() - e.t) / 1000).toFixed(1) + " s", note = end && !end.ok ? end.why : e.what || "", room = Math.max(0, width() - 10 - tool.length - time.length - 4);
    return ` ${mark} ${paint(`1;38;2;${rgb}`, b.padEnd(4))}${paint("1", tool)}  ${paint(end && !end.ok ? "38;2;255;150;140" : "38;2;150;160;170", note.length > room ? note.slice(0, Math.max(0, room - 1)) + "…" : note)}  ${paint("2", time)}`;
  };
  const wipe = () => { if (live && out.isTTY) out.write(`\x1b[${live}A\x1b[J`); live = 0; };
  const draw = () => { if (!out.isTTY) return; for (const e of open.values()) out.write(line(e) + "\n"); live = open.size; };
  const read = () => {
    let size; try { size = fs.statSync(f).size; } catch { return; }
    if (size < at) { at = 0; rest = ""; }
    if (size === at) return;
    const fd = fs.openSync(f), b = Buffer.alloc(size - at); fs.readSync(fd, b, 0, b.length, at); fs.closeSync(fd); at = size;
    const rows = (rest + b.toString("utf8")).split("\n"); rest = rows.pop();
    for (const r of rows) { let e; try { e = JSON.parse(r); } catch { continue; }
      if (!e.done) open.set(e.id, e); else if (open.has(e.id)) { out.write(line(open.get(e.id), e) + "\n"); open.delete(e.id); } }
  };
  if (!all) try { at = fs.statSync(f).size; } catch { /* no call yet */ }
  if (out.isTTY) out.write("\x1b]0;LinDobe: assistant at work\x07" + paint("1", " LinDobe") + paint("2", "  the assistant's calls to the Adobe apps, live · Ctrl+C ends") + "\n\n");
  const step = () => { tick++; wipe(); read(); for (const [k, e] of open) if (Date.now() - e.t > 6 * 3600e3) open.delete(k); draw(); };
  step(); return setInterval(step, 120);
}
