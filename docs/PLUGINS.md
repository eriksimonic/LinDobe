# Plug-ins and presets

## Plug-in packages: .ccx and .zxp

Double-click the package in your file manager. LinDobe shows what is inside (name, version, the apps it is made for) and asks.
After that Adobe's own installer does the work, the one that Creative Cloud brings along. In a terminal it is:

```sh
lindobe plugin panel.ccx            # say what is in the package, ask, install it
lindobe plugin --yes panel.ccx      # the same without asking
lindobe plugin list                 # what is installed
lindobe plugin remove "NAME"        # remove one, with the name from the list
```

| Package | What it is | Where you find it afterwards |
|---|---|---|
| `.ccx` | A newer plug-in (UXP), for Photoshop, InDesign and others | The app's menu Plugins |
| `.zxp` | An extension panel (CEP), for After Effects, Premiere and others | Window > Extensions |

An app that is open shows a new plug-in only after you have closed and opened it again. The same goes for a removed one.

Plug-ins are programs: they can read and change your files. Install only what comes from a place you trust.

We tested this with [Bodymovin](https://github.com/airbnb/lottie-web), which exports After Effects animations for web pages,
from the installation to the finished file, and with small panels of our own in Photoshop.

### Other plug-ins

- **From Creative Cloud** (Stock & Marketplace > Plugins): install and remove those there. `lindobe plugin list` doesn't show
  them, and `lindobe plugin remove` can't remove them.
- **With a setup program**: `lindobe run setup.exe`. Whether it works depends on the plug-in and its copy protection.
- **A loose file** (`.8bf`, `.aex`, `.prm`): copy it to the folder that its maker names. Drive C: is `drive_c` in
  `~/.local/share/lindobe/prefix`, in the Flatpak in `~/.var/app/io.github.le_birnes.LinDobe/data/lindobe/prefix`.

### If it doesn't work

- LinDobe says why, as far as Adobe's installer tells it. Adobe explains its numbers on
  [this page](https://helpx.adobe.com/creative-cloud/apps/troubleshoot/plugin-installation-issues/plugin-installation-errors-using-exman-or-upia.html).
- Everything the installer wrote is in `logs/plugin.log` beside the folder `prefix`.
- The Flatpak sees your home folder and your other disks, but not `/tmp`. Put the package into your home folder.
- In the experimental native Wayland mode extension panels can stay empty. Use the normal mode for them.
- A plug-in installs, but its panel fails? [Tell us](REPORTING.md) which one it is and where it can be had.

## Photoshop's presets

Brushes (`.abr`), actions (`.atn`), patterns (`.pat`), gradients (`.grd`), styles (`.asl`) and shapes (`.csh`) open with a
double-click as well. Photoshop starts, or comes to the front if it is open, and has them in the panel of that kind.

LinDobe looks into the file, not only at its name: a C shell script or a GIMP pattern with the same ending keeps opening in
the program it opens in today.
