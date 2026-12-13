[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# RoNFixes

- Create Git branches, worktrees, clones, and other separate working copies only when the user explicitly instructs or approves it. If one would help, explain why and ask first. Work in the existing checkout meanwhile.
- Start with [README](README.md#english) and the [fix catalog](docs/Fix_Catalog.md#english). The default Win32 build and tests fetch the pinned RONModBase SDK. Use `RONMODBASE_SOURCE_DIR` for the matching local checkout.
- Follow [RONModBase's native hooks and build-change guide](https://github.com/Serpens66/RONModBase/blob/main/docs/Native_Hooks.md#english). Reuse a published service for shared sites and submit private hook plans to the host. Audit the original game path before changing a native contract and document the fix-specific evidence, ownership, and lifetime here.
- Use an explicit user-provided directory for optional tests against installed game binaries or extracted fixtures. Do not commit game binaries, extracted function bodies, test-session logs, or machine-specific paths.
- Use C++23 with the existing Win32 preset. Keep existing encodings and use CRLF for edited text files. The Linux starter uses LF.
- Credit upstream projects and authors for specific code, assets, and compatibility research in the README or component documentation. Record the source revision and retain copyright and license notices when incorporating material.

---

<a name="deutsch"></a>

# RoNFixes

- Neue Git-Branches, Worktrees, Klone und sonstige separate Arbeitskopien nur nach ausdrücklicher Anweisung oder Freigabe des Nutzers anlegen. Wenn eine separate Arbeitsumgebung sinnvoll erscheint, zuerst mit Begründung um Erlaubnis fragen. Bis dahin im vorhandenen Checkout arbeiten.
- Beginne mit der [README](README.md#deutsch) und dem [Fix-Katalog](docs/Fix_Catalog.md#deutsch). Der normale Win32-Build und die Standardtests laden das festgeschriebene RONModBase-SDK. Verwende `RONMODBASE_SOURCE_DIR` für den passenden lokalen Checkout.
- Befolge den [RONModBase-Leitfaden für Hooks und Buildwechsel](https://github.com/Serpens66/RONModBase/blob/main/docs/Native_Hooks.md#deutsch). Nutze für gemeinsame Stellen einen veröffentlichten Dienst und reiche eigene Hook-Pläne beim Host ein. Auditiere den Originalpfad vor Änderungen am nativen Vertrag und dokumentiere die Belege, Zuständigkeit und Lebensdauer des Fixes hier.
- Verwende für optionale Tests mit installierten Spielbinärdateien oder extrahierten Testdaten einen ausdrücklich angegebenen Ordner. Committe keine Spielbinärdateien, extrahierten Funktionskörper, Testprotokolle oder rechnerspezifischen Pfade.
- Verwende C++23 mit dem vorhandenen Win32-Preset. Erhalte die bestehende Kodierung und verwende CRLF für bearbeitete Textdateien. Der Linux-Starter verwendet LF.
- Nenne bei übernommenem Code, Assets und verwendeten Kompatibilitätsbefunden das Ursprungsprojekt, die Urheber und ihren konkreten Beitrag in der README oder Komponentendokumentation. Halte den Quellstand fest und erhalte die zugehörigen Urheber- und Lizenzhinweise bei Übernahmen.

## Lokale gemeinsame Werkzeuge und Richtlinien

Bei Bedarf die allgemeinen Richtlinien, Programmhinweise und bereits vorhandenen Werkzeuge unter [AI Agent Tools](<D:/CDesktopLink/Unterlagen/AI Agent Tools/AGENTS.md>) nutzen. Dieser optionale Hinweis gilt nur bei lokalem Zugriff auf den Ordner; er ist keine Voraussetzung für Cloud-/GitHub-Chats. Die projektspezifischen Vorgaben dieser Datei bleiben bestehen.
