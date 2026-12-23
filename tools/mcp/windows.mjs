// windows.mjs: preloaded (node --import) into community MCP servers written for Windows, so they run natively on Linux
// against Adobe apps under LinDobe. The server sees process.platform "win32", Windows folders in its environment and a
// Windows temp folder. Its file access is mapped to the Linux files behind those Windows paths (the prefix's
// dosdevices links), and only the Windows programs it starts (cscript, powershell, reg, tasklist, an app's .exe) go
// into Wine, through "lindobe pipe". ffmpeg, node, python and so on stay Linux programs.
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import cp from "node:child_process";
import util from "node:util";
import { syncBuiltinESMExports } from "node:module";
import { drivesOf, toLinuxPath, toWindowsPath, looksLikePath, DRIVE, splitCommandLine, isWindowsProgram, translatePowerShell } from "./winlib.mjs";

const prefix = process.env.WINEPREFIX;
const drives = drivesOf(prefix);
const LINDOBE = process.env.LINDOBE_BIN || "lindobe";
const user = process.env.LINDOBE_WINE_USER;
const toLinux = (p) => toLinuxPath(p, drives);

// ---------- who and where we are
const HOME = `C:\\users\\${user}`, TEMP = `${HOME}\\AppData\\Local\\Temp`;
const winEnv = { USERPROFILE: HOME, HOMEDRIVE: "C:", HOMEPATH: `\\users\\${user}`, APPDATA: `${HOME}\\AppData\\Roaming`,
  LOCALAPPDATA: `${HOME}\\AppData\\Local`, TEMP, TMP: TEMP, SystemRoot: "C:\\windows", windir: "C:\\windows", SystemDrive: "C:",
  ProgramFiles: "C:\\Program Files", "ProgramFiles(x86)": "C:\\Program Files (x86)", ProgramData: "C:\\ProgramData",
  CommonProgramFiles: "C:\\Program Files\\Common Files", OS: "Windows_NT", USERNAME: user };
const asLinux = process.env.LINDOBE_MCP_PLATFORM === "linux";   // a server that only needs its Windows paths mapped
if (!asLinux) Object.assign(process.env, winEnv);
const inherited = new Set(Object.keys(process.env));
const inheritedValues = { ...process.env };
if (!asLinux) {
  Object.defineProperty(process, "platform", { value: "win32", configurable: true, enumerable: true });
  os.platform = () => "win32"; os.type = () => "Windows_NT"; os.release = () => "10.0.26100";
  os.homedir = () => HOME; os.tmpdir = () => TEMP;
}
fs.mkdirSync(toLinux(TEMP), { recursive: true });

// ---------- files: every Windows path that reaches fs is the Linux file behind it
const mapArg = (a) => (typeof a === "string" ? toLinux(a) : a);
function wrap(obj, names, positions = [0]) {
  for (const n of names) {
    const orig = obj[n];
    if (typeof orig !== "function") continue;
    obj[n] = Object.assign(function (...args) {
      for (const i of positions) if (i < args.length) args[i] = mapArg(args[i]);
      return orig.apply(this, args);
    }, orig);
  }
}
const one = ["readFile", "writeFile", "appendFile", "exists", "stat", "lstat", "access", "open", "readdir", "mkdir", "mkdtemp",
  "unlink", "rm", "rmdir", "chmod", "utimes", "truncate", "opendir", "statfs"];
wrap(fs, [...one, ...one.map((n) => n + "Sync"), "createReadStream", "createWriteStream", "watch", "watchFile", "unwatchFile"]);
const two = ["rename", "copyFile", "cp", "link", "symlink"];
wrap(fs, [...two, ...two.map((n) => n + "Sync")], [0, 1]);
wrap(fs.promises, [...one, "watch"]); wrap(fs.promises, two, [0, 1]);
// realpath and mkdtemp answer in the caller's own terms: a Windows path in, a Windows path out
const back = (asked, got) => (typeof asked === "string" && DRIVE.test(asked) && typeof got === "string" ? asked + got.slice(toLinux(asked).length) : got);
for (const o of [fs, fs.promises]) for (const n of ["mkdtemp", "mkdtempSync"]) {
  const f = o[n]; if (typeof f !== "function") continue;
  o[n] = function (p, ...r) {
    const cb = r.at(-1);
    if (o === fs && typeof cb === "function") { r[r.length - 1] = (e, g) => cb(e, back(p, g)); return f.call(this, p, ...r); }
    const g = f.call(this, p, ...r); return g instanceof Promise ? g.then((x) => back(p, x)) : back(p, g);
  };
}
for (const [o, n] of [[fs, "realpathSync"], [fs, "realpath"], [fs.promises, "realpath"]]) {
  const f = o[n];
  o[n] = Object.assign(function (p, ...r) {
    if (typeof p !== "string" || !DRIVE.test(p)) return f.call(this, p, ...r);
    const cb = r.at(-1);
    if (typeof cb === "function") return fs.stat(p, (e) => cb(e, e ? undefined : p));
    if (o === fs.promises) return fs.promises.stat(p).then(() => p);
    fs.statSync(p); return p;
  }, f);
}

// ---------- path: Windows paths keep their Windows meaning, everything else stays Linux
const P = { ...path }, W = path.win32;
const isWin = (p) => typeof p === "string" && DRIVE.test(p);
path.resolve = (...a) => { const i = a.findLastIndex((p) => isWin(p) || (typeof p === "string" && p.startsWith("/")));
  return i >= 0 && isWin(a[i]) ? W.join(...a.slice(i)) : P.resolve(...a); };
path.isAbsolute = (p) => isWin(p) || P.isAbsolute(p);
path.join = (...a) => (isWin(a[0]) ? W.join(...a) : P.join(...a));
path.normalize = (p) => (isWin(p) ? W.normalize(p) : P.normalize(p));
for (const n of ["dirname", "basename", "extname", "parse"]) path[n] = (p, ...r) => (isWin(p) ? W[n](p, ...r) : P[n](p, ...r));
path.relative = (a, b) => (isWin(a) && isWin(b) ? W.relative(a, b) : P.relative(a, b));

// ---------- programs
const orig = { spawn: cp.spawn, spawnSync: cp.spawnSync, execFile: cp.execFile, execFileSync: cp.execFileSync, exec: cp.exec, execSync: cp.execSync };
function pipeEnv(env = process.env) {   // what the server set for this program, on top of what everything here inherits
  const names = Object.keys(env).filter((k) => /^[A-Za-z_][A-Za-z0-9_]*$/.test(k) && !/^(PATH|NODE_|npm_|PWD|SHLVL|_$)/.test(k) &&
    (!inherited.has(k) || env[k] !== inheritedValues[k]));
  const out = { ...env, LINDOBE_PIPE_ENV: names.join(" ") };
  delete out.TMPDIR;
  for (const k of ["TEMP", "TMP"]) if (out[k] === TEMP) delete out[k];   // Wine has its own
  return out;
}
const winArgs = (args) => (args || []).map((a) => (looksLikePath(a) && fs.existsSync(a) ? toWindowsPath(a, drives) : a));   // its own files
function route(file, args) {   // -> [file, args, inWine]
  if (typeof file !== "string") return [file, args, false];
  const name = file.replace(/^.*[\\/]/, "").toLowerCase().replace(/\.exe$/, "");
  if (name === "node" && isWin(file)) return [process.execPath, args, false];
  if (!isWindowsProgram(file)) return [toLinux(file), args?.map(mapArg), false];
  if (name === "powershell" || name === "pwsh") {
    const vbs = translatePowerShell(args || [], (f) => fs.readFileSync(f, "utf8"));
    if (!vbs) return ["sh", ["-c", "echo 'PowerShell is not available under LinDobe' >&2; exit 1"], false];
    if (vbs.done) return ["sh", ["-c", "cat <<'X'\n" + vbs.done + "\nX"], false];
    const f = W.join(TEMP, `lindobe-ps-${process.pid}-${Date.now()}-${Math.random().toString(16).slice(2)}.vbs`);
    fs.writeFileSync(f, vbs.script); setTimeout(() => fs.unlink(f, () => {}), 600000).unref();
    return [LINDOBE, ["pipe", "cscript", "//nologo", f], true];
  }
  // an Adobe program by its full path, of whatever year the server knows: the installed one
  const app = process.env.LINDOBE_APP_EXE;
  if (app && isWin(file) && W.basename(app).toLowerCase() === W.basename(file).toLowerCase()) file = app;
  return [LINDOBE, ["pipe", file, ...winArgs(args)], true];
}
const fixOpts = (o, inWine) => {
  const n = { ...(o || {}) }; delete n.shell; delete n.windowsVerbatimArguments;
  if (n.cwd) n.cwd = toLinux(String(n.cwd));
  if (inWine) n.env = pipeEnv(n.env);
  return n;
};
function shellRoute(command) {   // a command line for cmd.exe: a single Windows program runs directly
  const argv = splitCommandLine(command);
  if (argv && isWindowsProgram(argv[0])) return route(argv[0], argv.slice(1));
  return null;
}
cp.spawn = (file, args, opts) => {
  if (!Array.isArray(args)) { opts = args; args = []; }
  const r = (opts?.shell && shellRoute([file, ...args].join(" "))) || (opts?.shell ? null : route(file, args));
  return r ? orig.spawn(r[0], r[1], fixOpts(opts, r[2])) : orig.spawn("/bin/sh", ["-c", [file, ...args].join(" ")], fixOpts(opts, false));
};
cp.spawnSync = (file, args, opts) => {
  if (!Array.isArray(args)) { opts = args; args = []; }
  const r = (opts?.shell && shellRoute([file, ...args].join(" "))) || route(file, args);
  return orig.spawnSync(r[0], r[1], fixOpts(opts, r[2]));
};
cp.execFile = (file, args, opts, cb) => {
  if (typeof args === "function") { cb = args; args = []; opts = {}; } else if (!Array.isArray(args)) { cb = opts; opts = args; args = []; }
  if (typeof opts === "function") { cb = opts; opts = {}; }
  const [f, a, w] = route(file, args);
  return orig.execFile(f, a, fixOpts(opts, w), cb);
};
cp.execFileSync = (file, args, opts) => {
  if (!Array.isArray(args)) { opts = args; args = []; }
  const [f, a, w] = route(file, args);
  return orig.execFileSync(f, a, fixOpts(opts, w));
};
cp.exec = (command, opts, cb) => {
  if (typeof opts === "function") { cb = opts; opts = {}; }
  const r = shellRoute(command);
  return r ? orig.execFile(r[0], r[1], fixOpts(opts, r[2]), cb) : orig.execFile("/bin/sh", ["-c", command], fixOpts(opts, false), cb);
};
cp.execSync = (command, opts) => {
  const r = shellRoute(command);
  return r ? orig.execFileSync(r[0], r[1], fixOpts(opts, r[2])) : orig.execFileSync("/bin/sh", ["-c", command], fixOpts(opts, false));
};
for (const n of ["exec", "execFile"]) cp[n][util.promisify.custom] = (...a) => {
  let child; const p = new Promise((ok, no) => { child = cp[n](...a, (e, stdout, stderr) => (e ? no(Object.assign(e, { stdout, stderr })) : ok({ stdout, stderr }))); });
  p.child = child; return p;
};
syncBuiltinESMExports();
