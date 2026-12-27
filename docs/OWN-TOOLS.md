# Control the apps with your own program

Scripts that run inside an app (File > Scripts) need nothing special. This page is about programs beside the app that control
it from outside: a script, an EXE you wrote, or somebody else's tool. They work when they run in the same LinDobe setup:

```sh
lindobe run yourtool.exe
```

`lindobe pipe yourtool.exe` does the same for tools without a window and shows their output in your terminal. The app
doesn't have to be open, your tool can start it.

| Your tool | What it needs |
|---|---|
| An EXE made with C or C++ | Nothing |
| VBScript | Nothing: `lindobe pipe cscript //nologo script.vbs` |
| Visual Basic 6 | Microsoft's runtime, the file `msvbvm60.dll`. Copy it from `C:\Windows\SysWOW64` of a Windows PC to the folder of your EXE. If your tool uses `.ocx` files, register them as on Windows: `lindobe run regsvr32 file.ocx` |
| C# or VB.NET with .NET 5 or newer | Nothing if it was published "self-contained", else Microsoft's .NET Desktop Runtime, see below |
| C# or VB.NET with .NET Framework | Microsoft's .NET Framework 4.8, see below, and LinDobe 0.9.1 or newer |

We tested all of these with InDesign 2027: open a document, write text into it, run a script, close it. Photoshop and
Illustrator can be controlled in the same way (`Photoshop.Application`, `Illustrator.Application`).

## .NET 5 and newer

The easiest way is a folder with everything in it. It runs as it is:

```sh
dotnet publish -c Release -r win-x64 --self-contained true
```

A program that asks you to install .NET needs Microsoft's ".NET Desktop Runtime" for Windows x64, in the version it names, from
[dotnet.microsoft.com](https://dotnet.microsoft.com/download/dotnet). Run its installer once with `lindobe run`. We tested both
ways with .NET 10.

To control an app from C#, use `Type.GetTypeFromProgID("Photoshop.Application")` and `Activator.CreateInstance`, with `dynamic`
for the rest.

## .NET Framework

These are programs for .NET 4.8 and older. Wine brings Mono for them. It runs many, but it can't control other programs.
Microsoft's own .NET Framework can. [winetricks](https://github.com/Winetricks/winetricks) installs it in about 3 minutes. Close the Adobe apps first:

```sh
lindobe off
export WINEPREFIX=~/.local/share/lindobe/prefix WINE=/opt/lindobe/runtime/bin/wine WINESERVER=/opt/lindobe/runtime/bin/wineserver
winetricks -q dotnet48
lindobe run winecfg -v win11
```

The last line is important: winetricks leaves Windows set to version 7, and InDesign refuses to start then. If you built
LinDobe yourself, its Wine is in `~/.local/share/lindobe/runtime/bin`. We haven't tried this in the Flatpak yet.
