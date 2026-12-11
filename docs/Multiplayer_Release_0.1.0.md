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
