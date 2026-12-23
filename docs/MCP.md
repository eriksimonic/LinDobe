# AI assistants in the Adobe apps (MCP)

`lindobe mcp` lets an AI assistant (Claude, Cursor, or anything else that speaks the
[Model Context Protocol](https://modelcontextprotocol.io)) work in the Adobe apps on your Linux desktop: open and
build documents, edit, export, look at the result, and carry a job from one app to the next. You see everything
happen in the normal app windows, and you can keep working in them yourself.

The assistant talks to one native Linux program. That program starts the right app when it is needed, passes on the
call, translates file paths both ways (`/home/you/film/cut.prproj` in, the same out), and tells the assistant when an
app is waiting in a dialog, with a picture of it.

## Set it up

You need the Adobe apps installed in LinDobe, and Node.js 22 or newer with npm (package `nodejs`/`npm`; the Flatpak
brings its own).

```
lindobe mcp setup                 # every installed app; or name some: lindobe mcp setup photoshop premiere
lindobe mcp status
```

Then add it to your assistant. For Claude Code:

```
claude mcp add adobe -- lindobe mcp serve
```

With the Flatpak:

```
flatpak run --command=lindobe io.github.le_birnes.LinDobe mcp setup
claude mcp add adobe -- flatpak run --command=lindobe io.github.le_birnes.LinDobe mcp serve
```

Clients with a JSON config:

```json
{ "mcpServers": { "adobe": { "command": "lindobe", "args": ["mcp", "serve"] } } }
```

A few apps ask you something once:

- **Bridge** asks at its next start whether to enable the script `lindobe-agent`. Say yes.
- **Lightroom** (the cloud one): turn on Edit > Preferences > Interface > **Enable external controllers** and restart
  it. At the first call it asks whether "LinDobe" may control it: Pair.
- **Premiere, Audition, After Effects, Lightroom Classic**: if they were open during setup, restart them.

## What the assistant gets

`lindobe mcp serve` offers ten tools for all apps, so your assistant is not flooded with several hundred:

| Tool | What it does |
|---|---|
| `adobe_status` | The apps here, which are running, what they are busy with, open dialogs |
| `adobe_start`, `adobe_quit` | Start an app (with files), close it like its window's X does |
| `adobe_tools` | Find an app's tools by words, with their arguments |
| `adobe_call` | Call one of them |
| `adobe_script` | Run a script in the app's own language (ExtendScript, JSFL, Acrobat JavaScript) |
| `adobe_screenshot`, `adobe_windows` | See the app or a dialog |
| `adobe_dialog` | Answer a dialog |
| `adobe_wait` | Get the result of a long call, such as a render |

To hand out one app's tools directly, name it: `lindobe mcp serve photoshop`.

| App | Works through | By |
|---|---|---|
| Photoshop | [photoshop-mcp](https://github.com/alisaitteke/photoshop-mcp) (MIT) | alisaitteke |
| Illustrator | [illustrator-mcp-server](https://github.com/ie3jp/illustrator-mcp-server) (MIT) | ie3jp |
| InDesign | [adobe-indesign-mcp](https://github.com/nutriandrea/adobe-indesign-mcp) (MIT) | nutriandrea |
| Premiere | [premiere-pro-mcp](https://github.com/leancoderkavy/premiere-pro-mcp) (MIT) | leancoderkavy |
| After Effects | two projects, see [After Effects](AFTER-EFFECTS-MCP.md) | |
| Audition | [audition-mcp](https://github.com/hiadk/audition-mcp) (MIT) | hiadk |
| Lightroom Classic | [lightroom-mcp](https://github.com/Automaat/lightroom-mcp) (MIT) | Automaat |
| Animate | [adobe-animate-mcp-server](https://github.com/CFalcon075/adobe-animate-mcp-server) (MIT) | CFalcon075 |
| Media Encoder, Bridge, Acrobat, Lightroom | LinDobe's own adapters | |

Most of the work in these apps is done by those projects, and the thanks go to their authors. If a tool of theirs
helps you, give them a star. The Lightroom adapter was written from the description of Adobe's controller channel in
[synthet/lightroom-mcp](https://github.com/synthet/lightroom-mcp).

Setup downloads each project at one fixed version that was tested here, builds it with npm's install scripts turned
off, and keeps it in `~/.local/share/lindobe/mcp`. The projects are written for Windows; LinDobe runs them natively on
Linux and hands them the Windows pieces they ask for. Usage statistics that some of them send are turned off. One file
is changed: Premiere's panel checks a folder's Windows permissions with PowerShell, which Wine does not have. That
folder is a Linux folder only you can open, and the project's own server still checks this before it connects.

## Watch it work

```
lindobe mcp watch
```

shows in a terminal, live, every call your assistant makes: which app, what it does, how long it took, what failed.
Keep it open next to the apps. The list is a file on your computer (`~/.local/share/lindobe/mcp/activity.jsonl`,
at most 2 MB, readable only by you); `--all` shows the past calls too.

InDesign draws a document that a script opened while another window was in front only once you bring InDesign forward.
The work itself is done either way.

## Good to know

- An assistant with these tools can do in the apps what you can: change and overwrite files, and run scripts. Give it
  a copy of important work, and read what it asks to do. `adobe_script` runs code in the app; leave it out by handing
  out single apps, whose servers have their own switches.
- LinDobe tells the assistant that terms, payments, sign-ins and deletions are yours to answer. That is a request to
  the assistant, not a lock.
- Everything stays on your computer except what your assistant sends to its own service, which includes the pictures
  it looks at.
- Media Encoder has to be started by the assistant, which brings its agent along. If it is open already, close it.
- Media Encoder takes a Premiere sequence or an After Effects comp by its name. It reads the saved file, so save the project first.
- Starting Media Encoder's queue runs everything in it, also what you left there.
- Adobe has its own connector for assistants, but it works on Adobe's servers, not in your installed apps.

## In a terminal and in scripts

```
lindobe mcp call photoshop photoshop_get_document_info
lindobe mcp call acrobat acrobat_combine '{"files": ["/home/you/a.pdf", "/home/you/b.pdf"], "output": "/home/you/all.pdf"}'
```

Another MCP server made for Windows can be tried the same way: `lindobe mcp run -- node its-server.js`. A Windows
program with its input and output connected, as such servers use them: `lindobe pipe cscript //nologo script.vbs`.

`lindobe mcp uninstall` removes the servers and their panels from the apps.

## When something does not work

- `lindobe mcp status` shows what is set up and what an app is waiting for.
- "is not set up yet": run `lindobe mcp setup APP`; its log is `~/.local/share/lindobe/mcp/APP.log`.
- An app that does not answer usually has a question open. Ask the assistant for a screenshot.
- Premiere refuses edits after a call whose outcome it could not read ("HOST_RECOVERY_REQUIRED"). The assistant can
  look at the project and clear this with `inspect_operation_recovery` and `acknowledge_operation_recovery`.
