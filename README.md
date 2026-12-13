[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# RoNFixes

RoNFixes is a native add-on for [RONModBase](https://github.com/Serpens66/RONModBase) and **Rise of Nations: Extended Edition**, Steam build **14787288** (June 2024).

The standard profile enables fixes for rapid Shift-click placement, right-click cancellation, map click and drag thresholds, multiplayer tick-counter wrapping, and the experimental crash fix for multiplayer saves with missing participants. It also unlocks the existing farther camera step. Optional fixes cover damage modifiers, terrain vertex buffers and a range of multiplayer lobby and connection paths. [Fix catalog](docs/Fix_Catalog.md#english) · [Multiplayer test evidence](docs/Multiplayer_Test_Evidence.md#english).

## Install and start

1. Set up [RONModBase](https://github.com/Serpens66/RONModBase#install-and-start) and check that it finds your game.
2. Extract the [RoNFixes add-on](https://github.com/Serpens66/RoNFixes/releases) into the same RONModBase folder. If the releases page has no RONModBase add-on archive for your platform, [build the add-on from source](docs/Build_and_Packaging.md). Keep the top-level `RoNFixes.ini` and the merged `plugins` directory in that folder.
3. Start Steam and sign in. On Windows run **Start-RoNFixes.cmd**. On Linux with the RONModBase Proton package run **Start-RoNFixes**. Use **Start-RONModBase** (with `.cmd` on Windows) to start without RoNFixes.

The local archive works with the RoNFixes profile. If using a Workshop edition, start with the RONModBase profile and approve the subscribed version when prompted. [Workshop setup](https://github.com/Serpens66/RONModBase/blob/main/docs/Workshop.md).

The shipped `RoNFixes.ini` enables every fix and player feature; diagnostic tools stay off. Required multiplayer switches must match on all players, otherwise RONModBase blocks the start. Change standalone plugin settings under `[plugins]` in `RoNFixes.ini` and the components of `multiplayer_fixes` under `[fixes]`. Restart to apply a changed profile. [Build and packaging](docs/Build_and_Packaging.md).

RoNFixes is released under the [MIT License](LICENSE). Its [dependencies](third_party/Versions.md) retain their licenses.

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

RoNFixes ist ein natives Zusatzpaket für [RONModBase](https://github.com/Serpens66/RONModBase) und **Rise of Nations: Extended Edition**, Steam-Build **14787288** (Juni 2024).

Das Standardprofil korrigiert schnelle Shift-Klicks beim Bauen, den Abbruch per Rechtsklick, die Klick- und Ziehschwellen auf der Karte und den Überlauf des Multiplayer-Zeitgebers. Es enthält außerdem den experimentellen Fix für einen Absturz bei Multiplayer-Spielständen mit fehlenden Teilnehmern und schaltet die vorhandene weitere Kamerastufe frei. Weitere Schalter beheben Fehler bei Schadensmultiplikatoren, Terrain-Puffern, Multiplayer-Lobbys und Verbindungen. [Fix-Katalog](docs/Fix_Catalog.md#deutsch) · [Multiplayer-Testnachweise](docs/Multiplayer_Test_Evidence.md#deutsch).

## Installieren und starten

1. Richte [RONModBase](https://github.com/Serpens66/RONModBase#installieren-und-starten) ein und prüfe, ob die Basis dein Spiel findet.
2. Entpacke das [RoNFixes-Zusatzpaket](https://github.com/Serpens66/RoNFixes/releases) in denselben RONModBase-Ordner. Falls auf der Release-Seite kein RONModBase-Zusatzpaket für deine Plattform liegt, [baue es aus dem Quellcode](docs/Build_and_Packaging.md#deutsch). Die `RoNFixes.ini` liegt dort direkt neben dem zusammengeführten Ordner `plugins`.
3. Öffne Steam und melde dich an. Öffne unter Windows **Start-RoNFixes.cmd**, mit dem Linux-Proton-Paket der Basis **Start-RoNFixes**. Mit **Start-RONModBase** (unter Windows mit `.cmd`) startest du ohne RoNFixes.

Das lokale Archiv verwendest du mit dem RoNFixes-Profil. Für eine Workshop-Ausgabe startest du mit dem RONModBase-Profil und gibst die abonnierten Dateien beim ersten Start frei. [Workshop-Einrichtung](https://github.com/Serpens66/RONModBase/blob/main/docs/Workshop.md#deutsch).

Die mitgelieferte `RoNFixes.ini` schaltet alle Fixes und Spielerfunktionen ein; Diagnosewerkzeuge bleiben aus. Pflichtschalter für den Mehrspieler müssen bei allen Spielern gleich sein, sonst sperrt RONModBase den Start. Einzelne Plugins schaltest du in der `RoNFixes.ini` unter `[plugins]`. Die Komponenten von `multiplayer_fixes` wählst du unter `[fixes]`. Änderungen werden beim nächsten Start aktiv. [Bauen und paketieren](docs/Build_and_Packaging.md#deutsch).

RoNFixes steht unter der [MIT-Lizenz](LICENSE). Die [Abhängigkeiten](third_party/Versions.md#deutsch) behalten ihre Lizenzen.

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
