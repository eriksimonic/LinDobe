// winlib.mjs: the pure parts of LinDobe's MCP support (paths, command lines, PowerShell), tested by test.mjs
import fs from "node:fs";
import path from "node:path";

export const DRIVE = /^([A-Za-z]):[\\/]/;

export function drivesOf(prefix) {   // {c: "/…/drive_c", z: "/"} from the prefix's dosdevices links
  const out = {};
  try {
    const dir = path.posix.join(prefix, "dosdevices");
    for (const d of fs.readdirSync(dir)) if (/^[a-z]:$/i.test(d)) try { out[d[0].toLowerCase()] = fs.realpathSync(path.posix.join(dir, d)); } catch {}
  } catch {}
  out.z ??= "/";
  return out;
}
export function toLinuxPath(p, drives) {
  const m = typeof p === "string" && DRIVE.exec(p), root = m && drives[m[1].toLowerCase()];
  return root ? path.posix.join(root, p.slice(3).replace(/\\/g, "/")) : p;
}
export function toWindowsPath(p, drives) {   // the shortest drive that holds it: C: inside the prefix, else Z:
  if (drives.c && (p === drives.c || p.startsWith(drives.c + "/"))) return "C:\\" + p.slice(drives.c.length + 1).replace(/\//g, "\\");
  return "Z:" + p.replace(/\//g, "\\");
}

// Is this text a Linux path the assistant means? Absolute, one line, and its first folder exists on this computer.
const ROOTS = new Set(["home", "mnt", "media", "run", "tmp", "srv", "opt", "var", "usr"]);
try { for (const d of fs.readdirSync("/")) ROOTS.add(d); } catch {}
export function looksLikePath(s) {
  if (typeof s !== "string" || s.length < 3 || s.length > 4096 || s[0] !== "/" || s[1] === "/" || /[\n\r\0*?"<>|]/.test(s)) return false;
  const first = s.split("/")[1];
  return ROOTS.has(first) && s.length > first.length + 1;
}
const forward = (p) => p.replace(/\\/g, "/");

// Arguments: whole-string paths and file:// URLs become Windows paths; in script code only string literals that are
// paths change, with forward slashes (ExtendScript, JSFL and Acrobat JavaScript all take "Z:/home/…").
export function argToWindows(v, drives, key = "") {
  if (Array.isArray(v)) return v.map((x) => argToWindows(x, drives, key));
  if (v && typeof v === "object") return Object.fromEntries(Object.entries(v).map(([k, x]) => [k, argToWindows(x, drives, k)]));
  if (typeof v !== "string") return v;
  if (looksLikePath(v)) return toWindowsPath(v, drives);
  if (/^file:\/\/\//.test(v)) { let p; try { p = decodeURIComponent(v.slice(7)); } catch { return v; } return looksLikePath(p) ? "file:///" + encodeURI(forward(toWindowsPath(p, drives))) : v; }
  if (/^(code|script|jsx|jsfl|source|expression|javascript|js|command)$/i.test(key) || /[;{}]\s*\n|\bnew File\(|\bapp\.|\bfl\./.test(v)) return codeToWindows(v, drives);
  return v;
}
export function codeToWindows(code, drives) {
  return code.replace(/(["'])((?:file:\/\/)?\/(?:\\.|(?!\1)[^\\\n])*)\1/g, (all, q, s) => {
    const url = s.startsWith("file://"), p = url ? s.slice(7) : s;
    if (!looksLikePath(p)) return all;
    const w = forward(toWindowsPath(p, drives));
    return q + (url ? "file:///" : "") + w + q;
  });
}
// Results: every Windows path shown to the assistant is the Linux path it can open
export function resultToLinux(text, drives) {
  const fix = (s) => s.replace(/(file:\/\/\/)?\b([A-Za-z])(?::|\|)[\\/]((?:[^\\/:*?"<>|\r\n]+[\\/]?)*)/g, (m, url, d, rest) => {
    const root = drives[d.toLowerCase()];
    return root ? (url ? "file://" : "") + path.posix.join(root, rest.replace(/\\/g, "/")) : m;
  });
  const walk = (v) => Array.isArray(v) ? v.map(walk) : v && typeof v === "object" ? Object.fromEntries(Object.entries(v).map(([k, x]) => [k, walk(x)])) : typeof v !== "string" ? v : /^\s*[[{]/.test(v) ? resultToLinux(v, drives) : fix(v);
  try { const v = JSON.parse(text); if (v && (typeof v === "object" || typeof v === "string")) return JSON.stringify(walk(v), null, 1); } catch {}
  return fix(text.replace(/([A-Za-z]):\\\\(?=[^\\])/g, "$1:\\").replace(/(?<=[^\\])\\\\(?=[^\\])/g, "\\"));
}

// ---------- programs
const KNOWN = new Set("cscript wscript powershell pwsh tasklist taskkill reg cmd where start explorer wmic regsvr32 rundll32 msiexec".split(" "));
export function isWindowsProgram(file) {
  if (typeof file !== "string" || !file) return false;
  const base = file.replace(/^.*[\\/]/, "").toLowerCase();
  return /\.(exe|com|bat|cmd|msi)$/.test(base) || (!/[\\/]/.test(file) && KNOWN.has(base));
}
// "C:\a b\x.exe" -f "y" > the words of one simple Windows command line; null when it needs a real shell
export function splitCommandLine(s) {
  const out = []; let cur = "", has = false, q = false;
  for (let i = 0; i < s.length; i++) {
    const c = s[i];
    if (c === "\\" && s[i + 1] === '"') { cur += '"'; has = true; i++; }
    else if (c === '"') { q = !q; has = true; }
    else if (!q && /\s/.test(c)) { if (has) out.push(cur); cur = ""; has = false; }
    else if (!q && /[|&<>^]/.test(c)) { if (/^2>(nul|\/dev\/null|&1)\b/i.test(s.slice(i - 1)) && cur === "2") { cur = ""; has = false; i += /^>(nul|\/dev\/null|&1)/i.exec(s.slice(i))[0].length - 1; } else return null; }
    else { cur += c; has = true; }
  }
  if (q) return null;
  if (has) out.push(cur);
  return out.length ? out : null;
}

// Wine has no PowerShell. The community servers use it for one thing we can do exactly: create an app's COM object and
// call DoJavaScript/DoJavaScriptFile/DoScript on it. That becomes the same calls in VBScript. Returns {script}, or null.
export function translatePowerShell(args, read) {
  let src = null;
  for (let i = 0; i < args.length; i++) {
    if (/^-(f|file)$/i.test(args[i])) src = read(args[i + 1]);
    else if (/^-(c|command)$/i.test(args[i])) src = args.slice(i + 1).join(" ");
    else if (/^-(e|ec|enc|encodedcommand)$/i.test(args[i])) src = Buffer.from(args[i + 1] || "", "base64").toString("utf16le");
  }
  if (!src) return null;
  if (/\$PSVersionTable/i.test(src) && src.length < 80) return { done: "5.1" };
  const com = /New-Object\s+-ComObject\s+["']?([A-Za-z]+\.Application(?:\.[\w.]+)?)["']?/i.exec(src);
  if (!com) return null;
  const v = (/(\$\w+)\s*=\s*(?:\[[^\]]+\]\s*)?New-Object\s+-ComObject\s+["']?[A-Za-z]+\.Application/i.exec(src) || [])[1];
  const lines = [];
  const call = new RegExp((v || "\\$\\w+").replace("$", "\\$") + "\\.(DoJavaScriptFile|DoJavaScript|DoScript)\\(\\s*(\"(?:`.|[^\"`])*\"|'(?:''|[^'])*')\\s*(?:,\\s*(\\d+)\\s*)?\\)", "g");
  for (const m of src.matchAll(call)) {
    const s = m[2][0] === '"' ? m[2].slice(1, -1).replace(/`(.)/g, "$1") : m[2].slice(1, -1).replace(/''/g, "'");
    const lit = '"' + s.replace(/"/g, '""') + '"';
    lines.push(m[1] === "DoScript" ? `r = a.DoScript(${lit}, ${m[3] || 1246973031})` : `r = a.${m[1]}(${lit})`);
  }
  if (!lines.length) return null;
  return { script: ["On Error Resume Next", "Dim a, r", `Set a = CreateObject("${com[1]}")`,
    'If Err.Number <> 0 Then WScript.StdErr.WriteLine "COM automation failed: " & Err.Description : WScript.Quit 1',
    ...lines.flatMap((l) => [l, 'If Err.Number <> 0 Then WScript.StdErr.WriteLine "COM automation failed: " & Err.Description : WScript.Quit 1']),
    'If VarType(r) = 8 Then WScript.Echo r'].join("\r\n") + "\r\n" };
}
