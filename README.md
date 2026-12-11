# RoNFixes

RoNFixes ist ein Modding-Projekt für **Rise of Nations Extended Edition auf Steam**, Build **14787288** (Juni 2024). Die Fixes werden beim Start in den eigenen Spielprozess geladen. Die normale Startschaltfläche in Steam verwendet weiterhin das ungepatchte Spiel.

Das Quellrepo enthält den Fix-Code, Starter, INI-Profile, ausführbare Testquellen und technische Verträge. Zum Spielen ist eine eigene Installation des passenden Steam-Builds erforderlich. [Fix-Katalog](docs/Fix_Catalog.md) · [Kompatibilität und lokale Mods](docs/Game_Build_And_Local_Mods.md).

### Welche Bugs behebt RoNFixes?

Mit der ausgelieferten [Standardkonfiguration](config/RoNFixes.ini) sind diese Korrekturen aktiv.

- **Lokale Mods und Szenarioskripte.** Deaktivierte lokale Mods können beim Spielstart Menüdateien und Grafiken laden. Separat ausgewählte Solo-Skripte aus lokalen Modpaketen können beim Laden scheitern, weil das Spiel im falschen Ordner sucht. RoNFixes übernimmt den gespeicherten Modstatus vor dem Laden des Menüs und verwendet für das Skript den ausgewählten Paketpfad. „Reload Assets“ startet das Spiel wieder mit den Fixes. [Mod-Laden und Neustart](docs/Game_Build_And_Local_Mods.md).
- **Multiplayer-Spielstände.** Beim Laden eines Spielstands mit fehlenden Mitspielern kann ein vorzeitiger Modwechsel das Lobbyfenster zerstören und beim Zurücksetzen einen Absturz auslösen. Der experimentelle Fix verschiebt den Modwechsel bis nach der Teilnehmerprüfung. [Geprüfte Ablehnungspfade](docs/SetupWin_Fix_Contract.md).
- **Multiplayer-Zeitmessung.** Nach rund 49,7 Tagen Windows-Laufzeit kann der 32-Bit-Zähler überlaufen. RoNFixes korrigiert die betroffenen Vergleiche für Heartbeats und Spieler-Timeouts. [Netzwerk-Zeitstempel](docs/Multiplayer_Release_0.1.1.md).
- **Kamera.** Die vorhandene weiter herausgezoomte Kamerastufe ist in allen Spielmodi verfügbar. [Kamerazoom](docs/Game_Build_And_Local_Mods.md#kamerazoom).

Weitere Korrekturen sind im Quellstand enthalten und lassen sich über die INI zuschalten.

- **Schadensberechnung.** Beim frühen Nachladen von Moddateien können Barks und Triremen mit einem falschen Zeitalter in die Schadensmatrix eingehen. Bei Objektmasken kann ein fehlendes Trennzeichen im Schlüssel dazu führen, dass Klassenmultiplikatoren auf neutrale 100 % fallen. [Bark und Trireme](src/fixes/bark_trireme_damage/README.md) · [Objektmasken](src/fixes/object_mask_damage/README.md).
- **Multiplayer-Lobbys, Beitritt und Spielstart.** Die Fixes decken unter anderem fehlgeschlagene Lobby-Erstellungen ohne Fehlermeldung, hängen gebliebene Startvorgänge, veraltete Rückmeldungen nach Abbruch oder Wiederbeitritt und fehlerhafte Hostrollen ab. [Lobby-Sitzungen](docs/Multiplayer_Sessions.md) · [Lobby-Lebensdauer](docs/Multiplayer_Lifecycle.md).
- **Multiplayer-Spielerliste und Lobby-Einstellungen.** Die Fixes korrigieren unter anderem unvollständig übernommene Mitglieder-Updates, falsch zugeordnete Austritte und Timeouts, Bereit-Klicks ohne zugeordneten Spielerplatz und verlorene Änderungen im Lobbyfenster. [Spielerliste](docs/Multiplayer_Roster.md) · [Änderungen übernehmen](docs/Multiplayer_Apply_Fix.md).
- **Multiplayer-Suche, Einladungen und Nachrichten.** Die Fixes behandeln unter anderem als Erfolg gemeldete Suchfehler, verlorene Einladungen bei unvollständiger Spielerliste sowie Fehler beim Übertragen von Namen und Mod- oder Szenariobeschreibungen. [Suche und Texttransport](docs/Multiplayer_Codec_Search.md).
- **Multiplayer-Netzwerk und Fehlerbereinigung.** Die Fixes verhindern unter anderem, dass verspätete Rückrufe eine neuere Verbindung stören oder ein voller Spielerbestand über seine acht Plätze hinaus beschrieben wird. Sie korrigieren auch die Bereinigung von Rückruf- und Nachrichtendaten bei Fehlern. [Netzschicht und Rückrufe](docs/Fix_Catalog.md#netzschicht-rückrufe-und-nachrichten).

Die optionalen Multiplayer-Fixes haben je nach Modul unterschiedliche Teststände. Der [Fix-Katalog](docs/Fix_Catalog.md) nennt die Schalter und Abhängigkeiten. Die [Laufzeitnachweise](docs/Multiplayer_Test_Evidence.md) dokumentieren die geprüften Abläufe.

## Bauen und prüfen

Voraussetzungen sind Visual Studio 2022 Build Tools mit x86-C++-Werkzeugen und Windows-SDK, CMake ab 3.28 und Git zum Abruf der festgeschriebenen Abhängigkeiten. In einem Checkout unter Windows:

```powershell
cmake --preset windows-x86
cmake --build --preset windows-x86
ctest --preset windows-x86
cmake --install build/windows-x86 --config RelWithDebInfo --prefix out/experimental
```

Der Standard-Build und die Standardtests benötigen keine Spieldateien. Für zusätzliche Prüfungen kann die eigene Installation bei der Konfiguration über `-DRONFIXES_GAME_DIR="D:/Spiele/Rise of Nations"` angegeben werden. Einzelne Forschungs-Fixtures sind zusätzlich über einen separat vorliegenden Testdatenordner verfügbar. [Prüfprofile und Grenzen](docs/Validation.md) · [Festgeschriebene Abhängigkeiten](third_party/Versions.md).

Die Windows-Binärdateien liegen unter `build/windows-x86/bin/RelWithDebInfo`. Das Installationskommando legt DLL, Launcher, Standard-INI und Dokumentation im gewählten Ausgabeverzeichnis ab. Es schreibt nicht in die Spielinstallation.

## Windows starten

Steam starten und anmelden. Aus dem bereitgestellten oder selbst installierten RoNFixes-Verzeichnis:

```powershell
.\RoNFixesLauncher.exe --game "D:\Spiele\Rise of Nations\riseofnations.exe"
```

Mit `--dll`, `--config` und `--log` lassen sich DLL, INI und Logdatei explizit wählen. Ohne Angaben verwendet der Starter die DLL und INI neben der Launcher-EXE und schreibt nach `logs/RoNFixes.log`. Er gibt den von ihm gestarteten Prozess erst nach Prüfung der Spielidentität und erfolgreicher Initialisierung frei.

## Steam und Proton

Die Windows-Dateien sind für die Ausführung unter Proton vorgesehen. Der Wrapper erhält Steams vorhandenes Proton-Präfix, Spielargumente und Arbeitsverzeichnis. Die Möglichkeit, eine Test-Fixture unter diesem Präfix zu starten, ist vom tatsächlichen Lobby- und Spieltest unter Proton zu unterscheiden. [Linux-Start und Fehlerdiagnose](docs/Linux_Steam_Proton.md) · [Proton-Infrastrukturtest](docs/Validation.md#proton-infrastrukturtest).

## Portable Release-Pakete bauen

Nach dem oben gezeigten CMake-Installationsschritt lassen sich die Windows- und Linux-Pakete aus demselben Stand erzeugen. Dafür werden Python und Go ab 1.24 benötigt. In PowerShell vom Repo-Stamm aus:

```powershell
Push-Location scripts/proton
try {
    $env:GOOS = 'linux'
    $env:GOARCH = 'amd64'
    $env:CGO_ENABLED = '0'
    go build -trimpath -buildvcs=false -o ../../out/Start-RoNFixes .
} finally {
    Pop-Location
}
python scripts/package_multiplayer_release.py --install-directory out/experimental --version 0.2.0 --linux-starter out/Start-RoNFixes --go-root (go env GOROOT)
```

Die Beispielversion kann beim Paketieren ersetzt werden. Das Skript schreibt beide Pakete mit Prüfsummen in einen neuen Ordner unter `out/`. Optional wählt `--config` ein anderes Startprofil.

## Fixes konfigurieren

`RoNFixes.ini` enthält die Schalter unter `[fixes]`. Der [Katalog](docs/Fix_Catalog.md) dokumentiert Parser-Defaults, Schalter im ausgelieferten Profil und Abhängigkeiten. Nach einer Änderung das Spiel über den Launcher neu starten.

- **Lokale Mods.** Das ausgelieferte Profil berücksichtigt den gespeicherten Modstatus vor den ersten Menüressourcen und behält für separat ausgewählte lokale Solo-Skripte den Paketpfad. „Reload Assets“ wird auch im Nachfolgeprozess über den Bootstrap geführt. [Verträge und Windows-Spieltest](docs/Game_Build_And_Local_Mods.md).
- **Schadensmatrix.** `bark_trireme_damage=true` korrigiert das beim ersten Nachladen berechnete Alter der beiden Vanilla-Schiffe. `object_mask_damage=true` stellt die Objektmasken-Schlüssel aus `balance.xml` wieder her. Beide sind separat einstellbar. [Bark und Trireme](src/fixes/bark_trireme_damage/README.md) · [Objektmasken](src/fixes/object_mask_damage/README.md).
- **Experimenteller Spielstand-Fix.** `setupwin_save_load` verzögert den Modwechsel bis nach der Teilnehmerprüfung. Die getesteten nativen Ablehnungen erreichen Dialog und Reset. Akzeptiertes Multiplayer-Laden erfordert einen eigenen Test. [Fix-Vertrag](docs/SetupWin_Fix_Contract.md).
- **Multiplayer.** Der [Katalog](docs/Fix_Catalog.md#multiplayer-lobby-und-verbindungszustand) führt zu den optionalen Lobby-, Netzwerk- und Besitzkorrekturen. Das eigenständige Diagnoseprofil protokolliert Erstellen, Beitreten, Austritt und Rückrufstatus. [Diagnose](docs/Multiplayer_Diagnostics.md) · [Laufzeitnachweise](docs/Multiplayer_Test_Evidence.md).

## Für Modder

Der Projektcode steht unter der [MIT-Lizenz](LICENSE). Die verwendeten Bibliotheken behalten ihre jeweiligen Lizenzen.

Der [Erweiterungsvertrag](docs/Architecture.md) beschreibt den Bootstrap, die Buildprüfung, Hook-Installation und Rücknahme. Bei einer Übernahme zuerst den Vertrag des jeweiligen Moduls einschließlich seiner Testgrenzen lesen. Die [Release-Hinweise für 0.1.1](docs/Multiplayer_Release_0.1.1.md) und [0.1.0](docs/Multiplayer_Release_0.1.0.md) dokumentieren frühere Paketstände.

## Credits

Danke an alle, deren Fehlerberichte, Untersuchungen und Tests in RoNFixes eingeflossen sind.

- **MHLoppy (Community Balance/Bugfix Patch)** für die Berichte zum Ladefehler bei Bark und Trireme, den Vergleich der Schadensmatrizen, die Analyse des fehlenden Trennzeichens in Objektmasken-Schlüsseln und die Dokumentation der Fehler beim Laden und Deaktivieren von Mods. [Bark-/Trireme-Bericht](https://mhloppy.com/2021/10/ron-most-absurd-bug-bark-trireme-damage/) · [XML-Workaround](https://mhloppy.com/2021/10/ron-fix-bark-trireme-damage-oos-bug/) · [Schadensmatrix](https://mhloppy.com/2021/07/ron-extract-damage-modifiers-matrix-table/) · [Objektmasken-Analyse](https://mhloppy.com/2026/10/ron-ee-balance-bug-fix/) · [Mod Manager](https://mhloppy.com/2020/05/ron-workaround-limitations-bug-mod-manager/) · [CBP-Entwicklungsnotizen](https://steamcommunity.com/workshop/filedetails/discussion/2287791153/2971776551518918150/).
- **mjn33** für den veröffentlichten Generator, der die betroffenen Objektmasken-Faktoren als direkte Werte in der XML-Schadensmatrix abbildet. Der Generator diente als Vergleich für die Untersuchung des Objektmasken-Fixes. [Objektmasken-Workaround](https://github.com/mjn33/ron-objmask-workaround).
- **motter28218** und **Vanshilar** für die Vorarbeit zur CBP-Schadensanalyse. Laut den CBP-Credits half motter28218s sortierte `balance.xml` beim Eingrenzen des Objektmaskenfehlers. Vanshilars Schadensübersicht half beim Gegenprüfen der Ergebnisse. [CBP-Credits](https://steamcommunity.com/workshop/filedetails/discussion/2287791153/2971776551518918150/).
- **Tark** und **O\`Bomb Yo\`Momma** für die Workshop-Hinweise zu Dateien, die bei deaktivierten Mods weiter geladen werden, und zu fehlenden Grafikressourcen. [Rise of Humankind – Fehlerbehebung](https://steamcommunity.com/workshop/filedetails/discussion/2613116925/2959418287754432022/).
- **Allen Spielerinnen und Spielern, die Fehler gemeldet und Testläufe begleitet haben**, danken wir für die reproduzierbaren Abläufe rund um Multiplayer-Lobbys, Wiederbeitritte und das Laden von Spielständen.
