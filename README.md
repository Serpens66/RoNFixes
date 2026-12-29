[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# RoNFixes

RoNFixes is a native add-on for [RONModBase](https://github.com/Serpens66/RONModBase) and **Rise of Nations: Extended Edition**, Steam build **14787288** (June 2024).

The standard profile enables fixes for rapid Shift-click placement, right-click cancellation, map click and drag thresholds, multiplayer tick-counter wrapping, and the experimental crash fix for multiplayer saves with missing participants. It also unlocks the existing farther camera step. Optional fixes cover damage modifiers, terrain vertex buffers and a range of multiplayer lobby and connection paths. [Fix catalog](docs/Fix_Catalog.md#english) · [Multiplayer test evidence](docs/Multiplayer_Test_Evidence.md#english).

## Install and start

1. Install a release of [RONModBase](https://github.com/Serpens66/RONModBase#install-and-start) that includes the Mod Manager.
2. Download the [RoNFixes ZIP](https://github.com/Serpens66/RoNFixes/releases) for Windows or Linux with Proton. In the manager, click **Add mods → Open mods folder** and extract the ZIP there. The result should contain a folder named `serp.ronfixes` directly inside `patch-mods`. You can also [build the ZIP from source](docs/Build_and_Packaging.md).
3. Refresh the list, enable **RoNFixes** and click **Play**. Use the same RONModBase starter next time. Disable RoNFixes in the manager to play with the base only.

The package enables its fixes and player features by default. Diagnostic tools stay off. Required multiplayer settings must match across players. If you have an older profile or want to change individual fixes, see the [migration and settings guide](https://github.com/Serpens66/RONModBase/blob/main/docs/Portable_Release.md#use-an-older-profile). The manager also handles the [Workshop edition](https://github.com/Serpens66/RONModBase/blob/main/docs/Workshop.md).

RoNFixes is released under the [MIT License](LICENSE). Its [dependencies](third_party/Versions.md) retain their licenses.

## Credits

Thanks to everyone whose reports, research and tests contributed to RoNFixes.

- **MHLoppy (Community Balance/Bugfix Patch)** documented the Bark and Trireme bug and its workaround, compared damage matrices, identified the missing separator in object-mask keys, and documented mod loading and disabling issues. [Bark and Trireme report](https://mhloppy.com/2021/10/ron-most-absurd-bug-bark-trireme-damage/) · [XML workaround](https://mhloppy.com/2021/10/ron-fix-bark-trireme-damage-oos-bug/) · [Damage matrix](https://mhloppy.com/2021/07/ron-extract-damage-modifiers-matrix-table/) · [Object-mask analysis](https://mhloppy.com/2026/10/ron-ee-balance-bug-fix/) · [Mod Manager](https://mhloppy.com/2020/05/ron-workaround-limitations-bug-mod-manager/) · [CBP development notes](https://steamcommunity.com/workshop/filedetails/discussion/2287791153/2971776551518918150/).
- **Soul (soul-builds)**, author of [IRoN / RoN-Fix](https://github.com/soul-builds/RoN-Fix/tree/b12f1112bba1e21ed5c49092ecd457f0d43af34c), documented and fixed the faults behind 20 fixes, including crashes in the lobby, sound and recording code, duplicate Merchant income and patterned random starts. `single_collector`, `multiplayer_login_wait`, `multiplayer_drop_turn`, `multiplayer_start_countdown`, `large_woods` and `replay_fast_read` adapt IRoN code and ideas under the MIT License. Four of the 20 (`chinese_assimilation`, `persian_capitals`, `nomad_attrition`, `capital_move_notice`) go back to CBP Alpha 11 by MHLoppy and the CBP contributors. [Findings and sources](docs/IRoN_Findings.md#english).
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

1. Installiere eine [RONModBase-Version](https://github.com/Serpens66/RONModBase#installieren-und-starten) mit Mod-Manager.
2. Lade das [RoNFixes-ZIP](https://github.com/Serpens66/RoNFixes/releases) für Windows oder Linux mit Proton herunter. Klicke im Manager auf **Mods hinzufügen → Mod-Ordner öffnen** und entpacke das ZIP dort. Der Ordner `serp.ronfixes` liegt anschließend direkt in `patch-mods`. Du kannst das ZIP auch [aus dem Quellcode bauen](docs/Build_and_Packaging.md#deutsch).
3. Aktualisiere die Liste, aktiviere **RoNFixes** und klicke auf **Spielen**. Verwende beim nächsten Mal denselben RONModBase-Starter. Deaktiviere RoNFixes im Manager, um nur mit der Basis zu spielen.

Spielfixes und Spielerfunktionen sind im Paket voreingestellt. Diagnosewerkzeuge bleiben aus. Pflichtschalter für den Mehrspieler müssen bei allen Spielern übereinstimmen. Der [Leitfaden](https://github.com/Serpens66/RONModBase/blob/main/docs/Portable_Release.md#ein-älteres-profil-weiterverwenden) beschreibt den Umstieg von alten Profilen und Einstellungen für einzelne Fixes. Der Manager unterstützt auch die [Workshop-Ausgabe](https://github.com/Serpens66/RONModBase/blob/main/docs/Workshop.md#deutsch).

RoNFixes steht unter der [MIT-Lizenz](LICENSE). Die [Abhängigkeiten](third_party/Versions.md#deutsch) behalten ihre Lizenzen.

## Credits

Danke an alle, deren Fehlerberichte, Untersuchungen und Tests in RoNFixes eingeflossen sind.

- **MHLoppy (Community Balance/Bugfix Patch)** dokumentierte den Fehler bei Barks und Triremen samt Workaround, verglich die Schadensmatrizen, identifizierte das fehlende Trennzeichen in Objektmasken-Schlüsseln und beschrieb Fehler beim Laden und Deaktivieren von Mods. [Bark-/Trireme-Bericht](https://mhloppy.com/2021/10/ron-most-absurd-bug-bark-trireme-damage/) · [XML-Workaround](https://mhloppy.com/2021/10/ron-fix-bark-trireme-damage-oos-bug/) · [Schadensmatrix](https://mhloppy.com/2021/07/ron-extract-damage-modifiers-matrix-table/) · [Objektmasken-Analyse](https://mhloppy.com/2026/10/ron-ee-balance-bug-fix/) · [Mod Manager](https://mhloppy.com/2020/05/ron-workaround-limitations-bug-mod-manager/) · [CBP-Entwicklungsnotizen](https://steamcommunity.com/workshop/filedetails/discussion/2287791153/2971776551518918150/).
- **Soul (soul-builds)**, Autor von [IRoN / RoN-Fix](https://github.com/soul-builds/RoN-Fix/tree/b12f1112bba1e21ed5c49092ecd457f0d43af34c), dokumentierte und behob die Fehler hinter 20 Fixes, darunter Abstürze in Lobby, Ton und Aufnahme, doppelten Händlerertrag und gleichförmige Zufallsstarts. `single_collector`, `multiplayer_login_wait`, `multiplayer_drop_turn`, `multiplayer_start_countdown`, `large_woods` und `replay_fast_read` übernehmen Code und Ideen aus IRoN in angepasster Form unter der MIT-Lizenz. Vier der 20 Fixes (`chinese_assimilation`, `persian_capitals`, `nomad_attrition`, `capital_move_notice`) gehen auf CBP Alpha 11 von MHLoppy und den CBP-Mitwirkenden zurück. [Befunde und Quellen](docs/IRoN_Findings.md#deutsch).
- **mjn33** veröffentlichte den Generator für den XML-Workaround zu Objektmasken. Er diente als Vergleich für die Untersuchung. [Workaround und Quellcode](https://github.com/mjn33/ron-objmask-workaround).
- **motter28218** und **Vanshilar** leisteten Vorarbeit für die CBP-Schadensanalyse. Laut den CBP-Credits half motter28218s sortierte `balance.xml` beim Eingrenzen des Objektmaskenfehlers und Vanshilars Schadensübersicht beim Gegenprüfen der Tests. [CBP-Credits](https://steamcommunity.com/workshop/filedetails/discussion/2287791153/2971776551518918150/).
- **Tark** und **O\`Bomb Yo\`Momma** meldeten Probleme mit Dateien aus deaktivierten Mods und fehlenden Grafikressourcen. [Rise of Humankind – Fehlerbehebung](https://steamcommunity.com/workshop/filedetails/discussion/2613116925/2959418287754432022/).
- **Allen Spielerinnen und Spielern, die Fehler gemeldet und Testläufe begleitet haben**, danken wir für reproduzierbare Abläufe rund um Multiplayer-Lobbys, Wiederbeitritte und das Laden von Spielständen.
- **Cristian Anastasescu und Rj Simas (RON Revived)** liefern den Praxisfall für die gemeinsame Zoom-API. Ihr eigenständiger Zoompatch zeigte, warum beide Projekte vor dem ersten Eingriff einen Betreiber für den Zoom festlegen müssen. Die Dateiumleitung und Rumänien-Erweiterung liefern weitere Kompatibilitätsfälle. [RON Revived](https://github.com/anastasescucristian93-max/RON-Revived/tree/7c35c2ab8b46ec54ce5f44c1ea6b0d935bedbf09).
- **StackAndPointer (Rise of Nations Remastered Edition)** liefert den nativen Plugin-Pilotfall für frühen Spielstart, die zusätzliche Nation und die Verträglichkeit von Spielständen. Der Pilot baut in einer separaten Testkopie auf Remastereds PDB-Symbolauflösung und Scheme B auf. [Remastered Edition](https://github.com/StackAndPointer/Rise-of-Nations-Remastered-Edition/tree/8046ba4f19deb56c0cbf6807f41e58ffd5095c4f).
- **MHLoppy und die CBP-Mitwirkenden** liefern mit ihren Launcher-Plugins ein Praxisbeispiel für Paketkompatibilität und die Unterscheidung zwischen spielrelevanten Änderungen und lokalen Einstellungen. [CBP-SDK](https://github.com/MHLoppy/CBP-SDK) · [CBP Rules Editor](https://github.com/MHLoppy/CBP-RE-Plugin).
