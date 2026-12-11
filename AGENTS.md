[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# RoNFixes

- Create Git branches, worktrees, clones, and other separate working copies only when the user explicitly instructs or approves it. If one would help, explain why and ask first. Work in the existing checkout meanwhile.
- Start with [README](README.md#english) and the [fix catalog](docs/Fix_Catalog.md#english). The normal Win32 build and default tests must work from this repository alone.
- Document executable and DLL identities, hook-site bytes, register and stack assumptions, lifetime, and rollback in the public source or documentation. Verify the relevant original game path before changing a native contract.
- Use an explicit user-provided directory for optional tests against installed game binaries or extracted fixtures. Do not commit game binaries, extracted function bodies, test-session logs, or machine-specific paths.
- Use C++23 with the existing Win32 preset. Keep existing encodings and use CRLF for edited text files.

---

<a name="deutsch"></a>

# RoNFixes

- Neue Git-Branches, Worktrees, Klone und sonstige separate Arbeitskopien nur nach ausdrücklicher Anweisung oder Freigabe des Nutzers anlegen. Wenn eine separate Arbeitsumgebung sinnvoll erscheint, zuerst mit Begründung um Erlaubnis fragen. Bis dahin im vorhandenen Checkout arbeiten.
- Beginne mit der [README](README.md#deutsch) und dem [Fix-Katalog](docs/Fix_Catalog.md#deutsch). Der normale Win32-Build und die Standardtests müssen aus diesem Repository allein funktionieren.
- Dokumentiere die Identität von EXE und DLL, Bytes an den Hook-Stellen, Annahmen zu Registern und Stack, Lebensdauer und Rücknahme im öffentlichen Quellcode oder in der Dokumentation. Prüfe den relevanten Originalpfad im Spiel vor Änderungen an einem nativen Vertrag.
- Verwende für optionale Tests mit installierten Spielbinärdateien oder extrahierten Testdaten einen ausdrücklich angegebenen Ordner. Committe keine Spielbinärdateien, extrahierten Funktionskörper, Testprotokolle oder rechnerspezifischen Pfade.
- Verwende C++23 mit dem vorhandenen Win32-Preset. Erhalte die bestehende Kodierung und verwende CRLF für bearbeitete Textdateien.
