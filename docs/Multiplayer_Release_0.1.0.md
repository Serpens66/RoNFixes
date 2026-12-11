[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# RoNFixes Multiplayer 0.1.0

For **Rise of Nations Extended Edition on Steam**, build **14787288** (June 2024). Sign in to Steam and close Rise of Nations if it is already running.

## Windows 11

Double-click the downloaded `RoNFixes-Multiplayer-0.1.0-Windows11.exe`. The launcher extracts its files to `%LOCALAPPDATA%\RoNFixes\Multiplayer\0.1.0`, including a `logs` folder for startup logs. It finds the game in registered Steam libraries and checks the game version.

## Linux with Steam and Proton

Extract the Linux archive in your file manager and double-click `Start-RoNFixes`. The launcher detects the Proton environment installed by Steam. The archive includes the Linux guide. The Linux launcher is a preview. Reaching the lobby under Steam and Proton still needs validation.

## Starting the unpatched game in Steam

Close the RoNFixes instance first. **Play** in the Steam library starts the unpatched game. Each launcher applies the patch to the game process it starts. To remove RoNFixes, delete the downloaded file and the RoNFixes data in the appropriate data directory. On Linux, this directory also holds the game copy and its Proton prefix.

## Included multiplayer fixes

- The game applies updates for several changed players together. The package also includes the existing **Apply Changes** fix.
- Lobby handle management prevents duplicate assignments.
- In the verified rejoin sequence following host exit, the guest can no longer incorrectly take over the host role and overwrite lobby settings.

This version passed a two-PC Windows test up to the lobby. The test covered joining, applying changes, ready state, leaving, rejoining and host exit during connection. A separate Windows launcher test reached the main menu and closed the game normally. The multiplayer regression tests and offline Proton launcher tests also passed.

The intermittent failure on first joining the general lobby chat remains open. The specific ready-state failure with three or four human players and starting an online match remain untested for this package.

The included libraries' licenses are in `licenses`.

---

<a name="deutsch"></a>

# RoNFixes Multiplayer 0.1.0

Für **Rise of Nations Extended Edition auf Steam**, Build **14787288** (Juni 2024). Melde dich in Steam an und beende gegebenenfalls ein bereits laufendes Rise of Nations.

## Windows 11

Öffne die heruntergeladene Datei `RoNFixes-Multiplayer-0.1.0-Windows11.exe` per Doppelklick. Sie legt ihre Dateien automatisch in `%LOCALAPPDATA%\RoNFixes\Multiplayer\0.1.0` ab. Dort findest du auch den Ordner `logs` mit den Startprotokollen. Der Starter sucht das Spiel in den registrierten Steam-Bibliotheken und prüft die Spielversion.

## Linux mit Steam und Proton

Entpacke das Linux-Archiv mit dem Dateimanager und öffne `Start-RoNFixes` per Doppelklick. Der Starter erkennt die von Steam installierte Proton-Umgebung. Die Linux-Anleitung liegt im Archiv. Der Linux-Starter ist eine Vorschau. Ein Start bis zur Lobby unter Steam und Proton steht noch zur Abnahme aus.

## Normal über Steam starten

Beende zuerst die RoNFixes-Instanz. **Spielen** in der Steam-Bibliothek startet anschließend wie gewohnt das ungepatchte Spiel. Beide Starter laden den Patch ausschließlich in den Spielprozess, den sie selbst starten. Zum Entfernen kannst du die heruntergeladene Datei und die RoNFixes-Daten im jeweiligen Datenordner löschen. Unter Linux enthält dieser Ordner auch die Spielkopie und deren Proton-Prefix.

## Enthaltene Multiplayer-Korrekturen

- Mehrere geänderte Spieler werden gemeinsam übernommen. Das Paket enthält auch die bestehende Korrektur für **Änderungen übernehmen**.
- Die Verwaltung der Lobby-Handles vermeidet doppelte Zuordnungen.
- Der Gast kann beim Wiederbeitritt nach einem Host-Ende im bestätigten Ablauf keine unberechtigte Hostrolle übernehmen und die Lobby-Einstellungen überschreiben.

Der enthaltene Patchstand bestand unter Windows einen Zwei-PC-Test bis zur Lobby. Geprüft wurden Beitritt, Änderungen übernehmen, Bereitstatus, Austritt, Wiederbeitritt und Host-Ende während des Verbindungsaufbaus. Der separate Windows-Starter erreichte im Starttest das Hauptmenü und beendete das Spiel anschließend regulär. Die Regressionstests für die Multiplayer-Korrekturen und die Offline-Tests des Proton-Starters bestanden ebenfalls.

Das sporadische Problem beim ersten Beitritt zum allgemeinen Lobby-Chat bleibt offen. Der konkrete Bereit-Fehler mit drei oder vier echten Teilnehmern und ein Online-Kartenstart sind für dieses Paket noch ungeprüft.

Die Lizenzen der eingebundenen Bibliotheken liegen unter `licenses`.
