# Security policy

## Reporting a vulnerability

If you find a security problem in LinDobe's patches or scripts (for example a patch that
weakens a Windows security boundary, or a script that could leak credentials), please
**do not open a public issue**. Use GitHub's private vulnerability reporting
(*Security* tab > *Report a vulnerability*). We will answer within a week.

Problems in Wine itself go to WineHQ; problems in Adobe software go to Adobe.

## What LinDobe does with your data

- It stores nothing outside `~/.local/share/lindobe`, `~/.config/lindobe` and the
  desktop menu entries you ask for.
- It downloads only Wine, DXVK, vkd3d-proton, nvidia-libs, OpenCL headers, wine-gecko,
  wine-mono and, for older Intel graphics, Intel's OpenCL driver, from their official locations, with pinned versions and checksums where
  the upstream provides fixed release files.
- Once a day the LinDobe window asks GitHub's API for LinDobe's newest release (a plain request, nothing about
  you or your computer is in it; `LINDOBE_UPDATE_CHECK=0` turns it off). An update is installed only after you
  agree, from that release's files on GitHub, and only if the download matches the SHA-256 GitHub lists for it.
  The Flatpak has Flatpak's `org.freedesktop.Flatpak` permission for this: it lets the app run `flatpak install`
  on your computer, outside its sandbox; LinDobe uses it for nothing else.
- It sends nothing anywhere unless you send a report (see
  [docs/REPORTING.md](docs/REPORTING.md)), and reports are scrubbed of personal data first.
- Your Adobe sign-in happens inside Adobe's own software; LinDobe never reads or stores
  Adobe credentials or tokens.
