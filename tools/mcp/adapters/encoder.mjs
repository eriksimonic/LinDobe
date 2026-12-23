// encoder.mjs: Adobe Media Encoder. It runs one script when it starts (--console es.processFile); that script is
// LinDobe's agent, which stays. Its scripting objects: frontend (the queue), host (the batch), exporter.
import mailbox, { text, obj } from "./mailbox.mjs";
export default function encoder(ctx) {
  const box = mailbox(ctx, "encoder"), J = JSON.stringify;
  return {
    startArgs: async () => ["--console", "es.processFile", ctx.toWin(box.write())],
    tools: [
      { name: "encoder_list_formats", description: "The export formats Media Encoder offers (H.264, QuickTime, …), or one format's presets.", inputSchema: obj({ format: { type: "string", description: "A format name, to list its presets" }, source: { type: "string", description: "A media file; formats and presets are listed for it" } }, ["source"]) },
      { name: "encoder_add", description: "Add a media file (or an After Effects comp / Premiere sequence from a project) to the queue, with a format and a preset, and start the queue unless start is false. Starting runs everything that is in the queue, also what a person left there.", inputSchema: obj({
        source: { type: "string", description: "Media file, or .aep / .prproj project" }, item: { type: "string", description: "For a project: the comp's or sequence's name" },
        format: { type: "string", description: "Format name from encoder_list_formats, for example H.264" }, preset: { type: "string", description: "A preset's name or id from encoder_list_formats, or an .epr file; empty = the format's default" },
        output: { type: "string", description: "Output file" }, start: { type: "boolean", default: true } }, ["source", "output"]) },
      { name: "encoder_run", description: "Start the queue.", inputSchema: obj({}) },
      { name: "encoder_queue_status", description: "Whether the queue is encoding, and what finished or failed since Media Encoder started.", inputSchema: obj({}) },
      { name: "encoder_run_script", description: "Run ExtendScript in Media Encoder; the last expression's value is returned.", inputSchema: obj({ code: { type: "string" } }, ["code"]) },
    ],
    async call(name, x) {
      const watch = `if (!$.global.lindobeLog) { $.global.lindobeLog = []; $.global.lindobeHost = app.getEncoderHost(); $.global.lindobeEncoders = [];
        $.global.lindobeHost.addEventListener("onItemEncodeComplete", function (e) { $.global.lindobeLog.push({ done: String(e.outputFilePath || e.outputFile || ""), result: String(e.result) }); }, false);
        $.global.lindobeExporter = app.getExporter(); }`;
      if (name === "encoder_run_script") return text(await box.run(x.code));
      if (name === "encoder_list_formats") return text(await box.run(x.format
        ? `var h = app.getEncoderHost(), w = h.createEncoderForFormat(${J(x.format)}); var l = w.getPresetList(), o = []; for (var i = 0; i < l.length; i++) o.push(l[i]); o;`
        : `app.getEncoderHost().getFormatList();`));
      if (name === "encoder_queue_status") return text(await box.run(watch + `({ encoding: $.global.lindobeHost.isBatchRunning(), finished: $.global.lindobeLog });`));
      if (name === "encoder_run") return text(await box.run(watch + `$.global.lindobeHost.runBatch(); "started";`));
      if (name === "encoder_add") return text(await box.run(watch + `(function () { var f = app.getFrontend(), want = ${J(x.preset || "")}, p = /\\.epr$/i.test(want) ? want : "", id = "", l, i;
        if (want && !p) { l = app.getEncoderHost().createEncoderForFormat(${J(x.format || "H.264")}).getPresetList(); for (i = 0; i < l.length; i++) if (l[i] === want || l[i].split("#")[0] === want || l[i].replace(/^[^#]*#/, "") === want) id = l[i].split("#")[0];
          if (!id) throw new Error("no such preset; see encoder_list_formats"); }
        var w = ${x.item
        ? `f.addDLToBatch(${J(x.source)}, ${J(x.format || "H.264")}, p, ${J(x.item)}, ${J(x.output)})`
        : `f.addFileToBatch(${J(x.source)}, ${J(x.format || "H.264")}, p, ${J(x.output)})`};
        if (!w) throw new Error("Media Encoder did not take it; is the format one of encoder_list_formats?");
        if (id && !w.loadPreset(id)) throw new Error("queued, but the preset could not be loaded");
        $.global.lindobeEncoders.push(w); ${x.start === false ? "" : "$.global.lindobeHost.runBatch();"} return { queued: ${J(x.output)}, encoding: ${x.start !== false} }; })();`));
    },
  };
}
