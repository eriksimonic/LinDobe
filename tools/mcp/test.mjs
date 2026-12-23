// node --test tools/mcp/test.mjs: the parts that need no Wine
import test from "node:test";
import assert from "node:assert/strict";
import { toLinuxPath, toWindowsPath, argToWindows, resultToLinux, splitCommandLine, isWindowsProgram, translatePowerShell, looksLikePath } from "./winlib.mjs";
const d = { c: "/p/drive_c", z: "/" };
test("paths", () => {
  assert.equal(toWindowsPath("/home/a/b.psd", d), "Z:\\home\\a\\b.psd");
  assert.equal(toWindowsPath("/p/drive_c/x", d), "C:\\x");
  assert.equal(toLinuxPath("C:\\a b\\c", d), "/p/drive_c/a b/c");
  assert.equal(toLinuxPath("Z:/tmp/x", d), "/tmp/x");
  assert.ok(!looksLikePath("/hello")); assert.ok(looksLikePath("/tmp/x")); assert.ok(!looksLikePath("/nowhere/x"));
});
test("arguments", () => {
  assert.deepEqual(argToWindows({ path: "/home/a.psd", text: "/ hello", n: 3, list: ["/tmp/a"] }, d), { path: "Z:\\home\\a.psd", text: "/ hello", n: 3, list: ["Z:\\tmp\\a"] });
  assert.equal(argToWindows({ code: 'app.open(new File("/home/x/y.psd")); s = "/x/"; r = /home\\/x/;' }, d).code, 'app.open(new File("Z:/home/x/y.psd")); s = "/x/"; r = /home\\/x/;');
  assert.equal(argToWindows({ code: "fl.openDocument('file:///tmp/a.fla')" }, d).code, "fl.openDocument('file:///Z:/tmp/a.fla')");
});
test("results", () => {
  assert.equal(resultToLinux("saved Z:\\home\\a\\b.psd ok", d), "saved /home/a/b.psd ok");
  assert.deepEqual(JSON.parse(resultToLinux('{"p":"Z:\\\\home\\\\a b\\\\c.psd","u":"file:///Z|/tmp/x.fla","r":"16:9"}', d)), { p: "/home/a b/c.psd", u: "file:///tmp/x.fla", r: "16:9" });
  assert.deepEqual(JSON.parse(JSON.parse(resultToLinux(JSON.stringify({ s: JSON.stringify({ p: "Z:\\tmp\\a.pdf", f: "pdf" }) }), d)).s), { p: "/tmp/a.pdf", f: "pdf" });
});
test("commands", () => {
  assert.deepEqual(splitCommandLine('cscript //nologo "C:\\a b\\x.vbs"'), ["cscript", "//nologo", "C:\\a b\\x.vbs"]);
  assert.deepEqual(splitCommandLine('reg query "HKLM\\X" /s 2>nul'), ["reg", "query", "HKLM\\X", "/s"]);
  assert.equal(splitCommandLine("a | b"), null);
  assert.ok(isWindowsProgram("C:\\x\\Animate.exe")); assert.ok(isWindowsProgram("cscript")); assert.ok(!isWindowsProgram("ffmpeg")); assert.ok(!isWindowsProgram("/usr/bin/reg"));
});
test("PowerShell", () => {
  const s = translatePowerShell(["-File", "x"], () => `$ai = New-Object -ComObject "Illustrator.Application"\n$ai.DoJavaScript("$.evalFile(new File('C:/t.jsx'))")`).script;
  assert.match(s, /CreateObject\("Illustrator\.Application"\)/); assert.match(s, /r = a\.DoJavaScript\("\$\.evalFile\(new File\('C:\/t\.jsx'\)\)"\)/);
  assert.equal(translatePowerShell(["-Command", "Get-Process"]), null);
});
