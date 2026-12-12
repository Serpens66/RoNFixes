[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# RoNFixes

RoNFixes hosts native mods and ships optional fixes for **Rise of Nations: Extended Edition**, Steam build **14787288** (June 2024). It requires a local installation of that build. Launch the game through RoNFixes to load the selected plugins.

## What it fixes

**Enabled in the standard profile**

- **Local mods and solo scripts.** Disabled local mods can supply menu assets at startup, and separately selected solo scripts can fail because the game looks in the wrong folder. RoNFixes applies the saved mod status before loading the menu and uses the selected package's script path. “Reload Assets” restarts the game with the fixes still loaded. [Mod loading and restart](docs/Game_Build_And_Local_Mods.md#english).
- **Multiplayer saves.** Loading a save with missing players can crash when an early mod switch destroys the lobby window before the game resets it. The experimental fix delays the mod switch until after the player check. [Tested rejection cases](docs/SetupWin_Fix_Contract.md#english).
- **Map input.** Fast Shift-clicks can place consecutive buildings, and right-click cancels placement even if the pointer moves. Map click/drag thresholds scale with the view height. [Input fixes](docs/Map_Input.md)
- **Multiplayer timing.** Heartbeat and player timeout checks now account for the 32-bit Windows tick counter wrapping after about 49.7 days.
- **Multiplayer mod check.** PlayFab lobbies report mismatched required mods and missing RoNFixes confirmations in the local lobby chat. [Lobby compatibility](docs/Mod_Packages.md#exchange-fingerprints-in-a-multiplayer-lobby)

The standard profile also unlocks the existing farther camera zoom step in all game modes. [Camera and game compatibility](docs/Game_Build_And_Local_Mods.md#english).

**Optional fixes**

- **Terrain vertex buffers.** Preserves existing terrain resources when growth allocation fails and retries missing geometry. Defaults off and remains experimental. [Contract and deterministic tests](src/fixes/terrain_vertex_growth/README.md).

- **Additive rule mods.** Optional Solo rule fragments, rule combinations and formatted Workshop details. [Usage and package format](docs/Additive_Mods.md#english).
- **Damage modifiers.** Fixes the wrong age assigned to Barks and Triremes when mod assets reload early, and restores class damage modifiers whose malformed lookup keys caused the game to use 100%. [Barks and Triremes](src/fixes/bark_trireme_damage/README.md#english) · [Object masks](src/fixes/object_mask_damage/README.md#english).
- **Multiplayer lobbies and connections.** Handles specific failures when creating, joining, rejoining or starting a lobby, including silent creation failures, stuck starts, stale callbacks and incorrect host roles. [Lobby sessions](docs/Multiplayer_Sessions.md#english) · [Lobby lifecycle](docs/Multiplayer_Lifecycle.md#english).
- **Player lists and lobby settings.** Handles incomplete member updates, misassigned departures and timeouts, Ready clicks without a local player slot and dropped settings changes. [Player lists](docs/Multiplayer_Roster.md#english) · [Apply changes](docs/Multiplayer_Apply_Fix.md#english).
- **Search, invitations and messages.** Handles search errors reported as successes, invitations lost while the roster is incomplete, and errors when transferring names and mod or scenario descriptions. [Search and text transport](docs/Multiplayer_Codec_Search.md#english).

Test coverage varies by optional multiplayer fix. The [fix catalog](docs/Fix_Catalog.md#english) lists each option and its dependencies. The [multiplayer test report](docs/Multiplayer_Test_Evidence.md#english) records the cases tested in-game and offline.

## Start on Windows

Open Steam and sign in. Run the portable Windows starter if you use the prebuilt package. For a build installed from source, give the launcher the path to your June 2024 game executable.

~~~powershell
.\RoNFixesLauncher.exe --game "D:\Games\Rise of Nations\riseofnations.exe"
~~~

The standalone launcher reads `RoNFixes.ini` from its own directory by default. Change the switches under `[fixes]` and restart through the launcher. Use `--config` to select another profile. For a comparison run through the launcher with every game hook disabled, select `--config .\AllesAus.ini`. The normal Steam Play button starts the unpatched game. [All-off profile](config/AllesAus.ini) · [Standard profile](config/RoNFixes.ini) · [Launcher options and logs](docs/Build_and_Packaging.md#launcher-options).

For Linux, use the [Steam and Proton guide](docs/Linux_Steam_Proton.md#english).

## Author mods

Use the [package manifest and validator](docs/Mod_Packages.md) for stable IDs, dependencies, network modes and offline session comparison.

Use [Modding.ini](config/Modding.ini) to start with every shipped fix disabled. Native Win32 mods use the same [plugin interface](docs/Mod_Packages.md#start-a-native-plugin) as the shipped fixes. The host checks and installs their hook plans together.

## Build or reuse a fix

The [build and packaging guide](docs/Build_and_Packaging.md#english) covers the Win32 build, offline tests and portable packages. The [fix catalog](docs/Fix_Catalog.md#english) links to the module source and its test evidence. For adding or porting a module, see the [hook and rollback contracts](docs/Architecture.md#add-a-module). An independently built Win32 mod can query which RoNFixes features are active and keep its existing behavior when the feature is missing. XML and BHS mods can continue to use regular packages and the optional additive rule format. [Status API](docs/Architecture.md#feature-status-api-v1) · [Additive rule mods](docs/Additive_Mods.md#english)

RoNFixes is released under the [MIT License](LICENSE). Dependencies retain their own licenses. [Dependency versions and licenses](third_party/Versions.md#english).

## Credits

Thanks to everyone whose reports, research and tests contributed to RoNFixes.

- **MHLoppy (Community Balance/Bugfix Patch)** documented the Bark and Trireme bug and its workaround, compared damage matrices, identified the missing separator in object-mask keys, and documented mod loading and disabling issues. [Bark and Trireme report](https://mhloppy.com/2021/10/ron-most-absurd-bug-bark-trireme-damage/) · [XML workaround](https://mhloppy.com/2021/10/ron-fix-bark-trireme-damage-oos-bug/) · [Damage matrix](https://mhloppy.com/2021/07/ron-extract-damage-modifiers-matrix-table/) · [Object-mask analysis](https://mhloppy.com/2026/10/ron-ee-balance-bug-fix/) · [Mod Manager](https://mhloppy.com/2020/05/ron-workaround-limitations-bug-mod-manager/) · [CBP development notes](https://steamcommunity.com/workshop/filedetails/discussion/2287791153/2971776551518918150/).
- **mjn33** published the generator for the XML object-mask workaround, which provided a comparison for this investigation. [Workaround and source code](https://github.com/mjn33/ron-objmask-workaround).
- **motter28218** and **Vanshilar** contributed to the CBP damage analysis. The CBP team credits motter28218's sorted `balance.xml` with helping identify the object-mask bug and Vanshilar's damage spreadsheet with helping cross-check tests. [CBP credits](https://steamcommunity.com/workshop/filedetails/discussion/2287791153/2971776551518918150/).
- **Tark** and **O\`Bomb Yo\`Momma** reported issues with assets still loading from disabled mods and with missing graphics. [Rise of Humankind troubleshooting](https://steamcommunity.com/workshop/filedetails/discussion/2613116925/2959418287754432022/).
- **The players who reported bugs and helped test** provided reproducible steps for lobby, rejoin and save-loading problems.
- **Cristian Anastasescu and Rj Simas (RON Revived)** provide the native camera compatibility case for the shared zoom API. Revived's independent zoom patch revealed the need to select a single owner before either project changes the camera. Its file redirection and Romania extension are additional compatibility cases. [RON Revived](https://github.com/anastasescucristian93-max/RON-Revived/tree/7c35c2ab8b46ec54ce5f44c1ea6b0d935bedbf09).
- **StackAndPointer (Rise of Nations Remastered Edition)** provides the native plugin pilot for early startup, the extra nation and save compatibility. The pilot builds on Remastered's PDB-based symbol resolution and Scheme B implementation in a separate test copy. [Remastered Edition](https://github.com/StackAndPointer/Rise-of-Nations-Remastered-Edition/tree/8046ba4f19deb56c0cbf6807f41e58ffd5095c4f).
- **MHLoppy and the CBP contributors** provide a real launcher plugin ecosystem that informed the package compatibility work, including how a game-affecting change differs from a local preference. [CBP SDK](https://github.com/MHLoppy/CBP-SDK) · [CBP Rules Editor](https://github.com/MHLoppy/CBP-RE-Plugin).

---

<a name="deutsch"></a>

# RoNFixes

RoNFixes lädt native Mods und bringt optionale Fixes für **Rise of Nations: Extended Edition** mit, Steam-Build **14787288** (Juni 2024). Du brauchst eine lokale Installation dieses Builds. Starte das Spiel über RoNFixes, um die ausgewählten Plugins zu laden.

## Welche Bugs behebt RoNFixes?

**In der Standardkonfiguration aktiv**

- **Lokale Mods und Solo-Skripte.** Deaktivierte lokale Mods können beim Spielstart Menüdateien und Grafiken laden. Separat ausgewählte Solo-Skripte können scheitern, wenn das Spiel im falschen Ordner sucht. RoNFixes übernimmt den gespeicherten Modstatus vor dem Menü und lädt das Skript aus dem ausgewählten Paket. „Reload Assets“ startet das Spiel erneut mit den Fixes. [Mod-Laden und Neustart](docs/Game_Build_And_Local_Mods.md#deutsch).
- **Multiplayer-Spielstände.** Beim Laden eines Spielstands mit fehlenden Mitspielern kann ein vorzeitiger Modwechsel das Lobbyfenster zerstören und beim Zurücksetzen einen Absturz auslösen. Der experimentelle Fix verschiebt den Modwechsel bis nach der Teilnehmerprüfung. [Geprüfte Ablehnungspfade](docs/SetupWin_Fix_Contract.md#deutsch).
- **Karteneingaben.** Schnelle Shift-Klicks können Gebäude in Folge platzieren. Rechtsklick bricht die Platzierung auch bei Mausbewegung ab. Die Klick- und Ziehschwellen skalieren mit der Ansichtshöhe. [Eingabefixes](docs/Map_Input.md)
- **Multiplayer-Zeitmessung.** Heartbeat- und Timeout-Prüfungen berücksichtigen, dass der 32-Bit-Zähler nach rund 49,7 Tagen Windows-Laufzeit überläuft.
- **Multiplayer-Modabgleich.** PlayFab-Lobbys melden abweichende Pflichtmods und fehlende RoNFixes-Bestätigungen im lokalen Lobbychat. [Lobby-Abgleich](docs/Mod_Packages.md#automatischer-lobby-abgleich)

In der Standardkonfiguration ist außerdem die vorhandene weitere Kamerastufe in allen Spielmodi verfügbar. [Kamerazoom](docs/Game_Build_And_Local_Mods.md#kamerazoom).

**Optional zuschaltbar**

- **Terrain-Vertex-Puffer.** Erhält vorhandene Ressourcen bei fehlgeschlagenem Wachstum und wiederholt die Erzeugung fehlender Geometrie. Standardmäßig aus und experimentell. [Vertrag und deterministische Tests](src/fixes/terrain_vertex_growth/README.md#deutsch).

- **Additive Regelmods.** Optionale Solo-Teilmods, Regelkombinationen und formatierte Workshop-Details. [Nutzung und Paketformat](docs/Additive_Mods.md#deutsch).
- **Schadensberechnung.** Korrigiert das falsche Zeitalter von Barks und Triremen beim frühen Nachladen von Moddateien. Stellt außerdem Klassenmultiplikatoren wieder her, die durch fehlerhafte Objektmasken-Schlüssel auf 100 % fielen. [Barks und Triremen](src/fixes/bark_trireme_damage/README.md#deutsch) · [Objektmasken](src/fixes/object_mask_damage/README.md#deutsch).
- **Multiplayer-Lobbys und Verbindungen.** Behandelt konkrete Fehler beim Erstellen, Beitreten, Wiederbeitreten und Starten einer Lobby, darunter stille Erstellungsfehler, hängende Starts, verspätete Rückrufe und fehlerhafte Hostrollen. [Lobby-Sitzungen](docs/Multiplayer_Sessions.md#deutsch) · [Lobby-Lebensdauer](docs/Multiplayer_Lifecycle.md#deutsch).
- **Spielerlisten und Lobby-Einstellungen.** Behandelt unvollständige Mitglieder-Updates, falsch zugeordnete Austritte und Timeouts, Bereit-Klicks ohne lokalen Spielerplatz und verlorene Einstellungsänderungen. [Spielerlisten](docs/Multiplayer_Roster.md#deutsch) · [Änderungen übernehmen](docs/Multiplayer_Apply_Fix.md#deutsch).
- **Suche, Einladungen und Nachrichten.** Behandelt als Erfolg gemeldete Suchfehler, verlorene Einladungen bei unvollständiger Spielerliste sowie Übertragungsfehler bei Namen und Mod- oder Szenariobeschreibungen. [Suche und Texttransport](docs/Multiplayer_Codec_Search.md#deutsch).

Der Teststand der optionalen Multiplayer-Fixes variiert. Der [Fix-Katalog](docs/Fix_Catalog.md#deutsch) listet die Schalter und Abhängigkeiten. Die [Testnachweise](docs/Multiplayer_Test_Evidence.md#deutsch) dokumentieren die geprüften Abläufe im Spiel und offline.

## Windows starten

Öffne Steam und melde dich an. Für das fertige Windows-Paket öffnest du den portablen Starter. Beim selbst installierten Build gibst du dem Launcher den Pfad zur Spiel-EXE vom Juni 2024.

~~~powershell
.\RoNFixesLauncher.exe --game "D:\Spiele\Rise of Nations\riseofnations.exe"
~~~

Der eigenständige Launcher liest standardmäßig die `RoNFixes.ini` aus seinem eigenen Ordner. Ändere die Schalter unter `[fixes]` und starte das Spiel über den Launcher neu. Mit `--config` wählst du ein anderes Profil. Für einen Vergleichslauf ohne Spiel-Hooks wählst du `--config .\AllesAus.ini`. Über die normale Steam-Schaltfläche startest du das ungepatchte Spiel. [Profil ohne Hooks](config/AllesAus.ini) · [Standardprofil](config/RoNFixes.ini) · [Launcher-Optionen und Logs](docs/Build_and_Packaging.md#launcher-optionen).

Unter Linux folge der [Anleitung für Steam und Proton](docs/Linux_Steam_Proton.md#deutsch).

## Mods erstellen

Das [Modpaket- und Prüfwerkzeug](docs/Mod_Packages.md#deutsch) dokumentiert Paket-IDs, Abhängigkeiten, Netzwerkmodi und den Vergleich von Sitzungsdaten.

Mit [Modding.ini](config/Modding.ini) sind alle mitgelieferten Fixes beim Start deaktiviert. Native Win32-Mods verwenden dieselbe [Plugin-Schnittstelle](docs/Mod_Packages.md#native-plugins) wie die mitgelieferten Fixes. Der Host prüft und installiert ihre Hookpläne gemeinsam.

## Selbst bauen oder einen Fix übernehmen

Die [Build- und Paketanleitung](docs/Build_and_Packaging.md#deutsch) erklärt den Win32-Build, die Offline-Tests und die portablen Pakete. Der [Fix-Katalog](docs/Fix_Catalog.md#deutsch) führt zum Modulcode und zu den Testnachweisen. Die [Entwicklerhinweise](docs/Architecture.md#ein-weiteres-modul-hinzufügen) erklären, wie du ein Modul ergänzt oder portierst. Ein separat gebauter Win32-Mod kann abfragen, welche RoNFixes-Funktionen aktiv sind, und bei fehlender Funktion sein bisheriges Verhalten verwenden. XML- und BHS-Mods können weiterhin reguläre Pakete und das optionale additive Regelformat nutzen. [Status-API](docs/Architecture.md#status-api-v1) · [Additive Regelmods](docs/Additive_Mods.md#deutsch)

RoNFixes steht unter der [MIT-Lizenz](LICENSE). Die verwendeten Bibliotheken behalten ihre jeweiligen Lizenzen. [Versionen und Lizenzen der Abhängigkeiten](third_party/Versions.md#deutsch).

## Credits

Danke an alle, deren Fehlerberichte, Untersuchungen und Tests in RoNFixes eingeflossen sind.

- **MHLoppy (Community Balance/Bugfix Patch)** dokumentierte den Fehler bei Barks und Triremen samt Workaround, verglich die Schadensmatrizen, identifizierte das fehlende Trennzeichen in Objektmasken-Schlüsseln und beschrieb Fehler beim Laden und Deaktivieren von Mods. [Bark-/Trireme-Bericht](https://mhloppy.com/2021/10/ron-most-absurd-bug-bark-trireme-damage/) · [XML-Workaround](https://mhloppy.com/2021/10/ron-fix-bark-trireme-damage-oos-bug/) · [Schadensmatrix](https://mhloppy.com/2021/07/ron-extract-damage-modifiers-matrix-table/) · [Objektmasken-Analyse](https://mhloppy.com/2026/10/ron-ee-balance-bug-fix/) · [Mod Manager](https://mhloppy.com/2020/05/ron-workaround-limitations-bug-mod-manager/) · [CBP-Entwicklungsnotizen](https://steamcommunity.com/workshop/filedetails/discussion/2287791153/2971776551518918150/).
- **mjn33** veröffentlichte den Generator für den XML-Workaround zu Objektmasken. Er diente als Vergleich für die Untersuchung. [Workaround und Quellcode](https://github.com/mjn33/ron-objmask-workaround).
- **motter28218** und **Vanshilar** leisteten Vorarbeit für die CBP-Schadensanalyse. Laut den CBP-Credits half motter28218s sortierte `balance.xml` beim Eingrenzen des Objektmaskenfehlers und Vanshilars Schadensübersicht beim Gegenprüfen der Tests. [CBP-Credits](https://steamcommunity.com/workshop/filedetails/discussion/2287791153/2971776551518918150/).
- **Tark** und **O\`Bomb Yo\`Momma** meldeten Probleme mit Dateien aus deaktivierten Mods und fehlenden Grafikressourcen. [Rise of Humankind – Fehlerbehebung](https://steamcommunity.com/workshop/filedetails/discussion/2613116925/2959418287754432022/).
- **Allen Spielerinnen und Spielern, die Fehler gemeldet und Testläufe begleitet haben**, danken wir für reproduzierbare Abläufe rund um Multiplayer-Lobbys, Wiederbeitritte und das Laden von Spielständen.
- **Cristian Anastasescu und Rj Simas (RON Revived)** liefern den Praxisfall für die gemeinsame Zoom-API. Ihr eigenständiger Zoompatch zeigte, warum beide Projekte vor dem ersten Eingriff einen Betreiber für den Zoom festlegen müssen. Die Dateiumleitung und Rumänien-Erweiterung liefern weitere Kompatibilitätsfälle. [RON Revived](https://github.com/anastasescucristian93-max/RON-Revived/tree/7c35c2ab8b46ec54ce5f44c1ea6b0d935bedbf09).
- **StackAndPointer (Rise of Nations Remastered Edition)** liefert den nativen Plugin-Pilotfall für frühen Spielstart, die zusätzliche Nation und die Verträglichkeit von Spielständen. Der Pilot baut in einer separaten Testkopie auf Remastereds PDB-Symbolauflösung und Scheme B auf. [Remastered Edition](https://github.com/StackAndPointer/Rise-of-Nations-Remastered-Edition/tree/8046ba4f19deb56c0cbf6807f41e58ffd5095c4f).
- **MHLoppy und die CBP-Mitwirkenden** liefern mit ihren Launcher-Plugins ein Praxisbeispiel für Paketkompatibilität und die Unterscheidung zwischen spielrelevanten Änderungen und lokalen Einstellungen. [CBP-SDK](https://github.com/MHLoppy/CBP-SDK) · [CBP Rules Editor](https://github.com/MHLoppy/CBP-RE-Plugin).
