# Fonts

`selawik/` holds Selawik 1.01, unmodified, from <https://github.com/microsoft/Selawik/releases/tag/1.01>
(`Selawik_Release.zip`, sha256 `3f62c51e05e3b5a1e6241cf92a371f0be2ea1183aa87b30718bbd40832a8d423`).
It is Microsoft's open, metric-compatible stand-in for Segoe UI, under the SIL Open Font License 1.1
([LICENSE.txt](selawik/LICENSE.txt)), not LinDobe's own licence.

Adobe's interface asks for Segoe UI, and Photoshop freezes at its home screen without it (#197). When no Windows
fonts are given, `lindobe setup` makes that family from these files inside your prefix (`scripts/selawik-as-segoe.py`).
