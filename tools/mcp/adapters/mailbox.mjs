// mailbox.mjs: talk to agent/agent.jsx running inside an app
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
const HERE = path.dirname(fileURLToPath(import.meta.url));

export default function mailbox(ctx, id) {
  const dir = path.join(ctx.TEMP, "lindobe-" + id), agent = path.join(ctx.TEMP, `lindobe-${id}-agent.jsx`);
  let n = 0;
  return {
    agent, dir,
    write() {   // the agent for this start of the app
      fs.rmSync(dir, { recursive: true, force: true }); fs.mkdirSync(dir, { recursive: true, mode: 0o700 });
      fs.writeFileSync(agent, fs.readFileSync(path.join(HERE, "../agent/agent.jsx"), "utf8").replace('"@ROOT@"', JSON.stringify(ctx.toWin(dir).replace(/\\/g, "/"))));
      return agent;
    },
    async ready(seconds) { for (let i = 0; i < seconds * 5; i++) { if (fs.existsSync(path.join(dir, "hello.json"))) return true; await ctx.sleep(200); } return false; },
    async run(code, seconds = 3600) {
      if (!(await this.ready(60))) throw new Error(`${ctx.app.title} was started without LinDobe's agent. Close it and call again: LinDobe starts it with the agent.`);
      const name = `${process.pid}-${++n}`, out = path.join(dir, name + ".json"), tmp = path.join(dir, name + ".tmp");
      fs.writeFileSync(tmp, code); fs.renameSync(tmp, path.join(dir, name + ".jsx"));
      for (let i = 0; i < seconds * 10; i++) {
        if (fs.existsSync(out)) { const r = JSON.parse(fs.readFileSync(out, "utf8")); fs.unlinkSync(out); if (!r.ok) throw new Error(r.error + (r.line ? ` (line ${r.line})` : "")); return r.result; }
        if (i % 50 === 49 && !(await ctx.running(ctx.app))) throw new Error(`${ctx.app.title} closed while it ran this`);
        await ctx.sleep(100);
      }
      throw new Error("no answer after " + seconds + " s");
    },
  };
}
export const text = (v, isError = false) => ({ content: [{ type: "text", text: typeof v === "string" ? v : JSON.stringify(v, null, 1) }], ...(isError && { isError }) });
export const obj = (properties, required = []) => ({ type: "object", properties, required, additionalProperties: false });
