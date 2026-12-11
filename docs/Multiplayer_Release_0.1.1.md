# RoNFixes Multiplayer 0.1.1

Für **Rise of Nations Extended Edition auf Steam**, Build **14787288**.

## Neu in dieser Version

- **Netzwerk-Zeitstempel.** Heartbeat und Spieler-Timeout verwenden differenzbasierte Vergleiche, die den Überlauf des 32-Bit-Zählers nach rund 49,7 Tagen Windows-Laufzeit berücksichtigen. Die Timeout-Frist beträgt weiterhin 20 Sekunden.
- **Weiter herauszoomen.** Die Kamera kann in allen Spielmodi eine zusätzliche vorhandene Zoomstufe nach außen nutzen.
- Die Multiplayer-Korrekturen aus 0.1.0 für Mitglieder-Updates, „Änderungen übernehmen“, Lobby-Handles und die Hostrolle beim Wiederbeitritt sind enthalten.

## Starten

- **Windows 11.** `RoNFixes-Multiplayer-0.1.1-Windows11.exe` doppelklicken. Sie legt ihre Dateien automatisch unter `%LOCALAPPDATA%\RoNFixes\Multiplayer\0.1.1` ab.
- **Linux x86‑64, Vorschau.** Das Archiv im Dateimanager entpacken und `Start-RoNFixes` doppelklicken. Der Starter verwendet Proton und die passende Runtime aus der nativen Steam-Installation.

Melde dich in Steam an und beende ein bereits laufendes Rise of Nations. Über **Spielen** in der Steam-Bibliothek startet weiterhin das ungepatchte Spiel.

## Prüfstand

172 Windows-Tests und die Offline-Tests des Linux-Starters sind bestanden. Die neue Zoomstufe wurde in einer isolierten Solo-Schlacht gegen die KI beobachtet. Die neuen Netzwerkvergleiche wurden mit Originalcode und reproduzierbaren Zeitstempeln an der Überlaufgrenze geprüft. Die Lobby-Korrekturen wurden mit 0.1.0 auf zwei Windows-PCs geprüft. Ein neuer LAN- oder Online-Test des Timeouts und ein Start unter echtem Linux mit Proton stehen aus.
