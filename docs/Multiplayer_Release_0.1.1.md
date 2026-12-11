[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# RoNFixes Multiplayer 0.1.1

For **Rise of Nations Extended Edition on Steam**, build **14787288**.

## What's new

- **Networking timestamps.** Heartbeat and player-timeout comparisons now use time differences. This handles the 32-bit counter rollover after about 49.7 days of Windows uptime. The timeout remains 20 seconds.
- **Zoom out farther.** The camera can use one additional existing zoom-out step in every game mode.
- This release includes the 0.1.0 multiplayer fixes for member updates, **Apply Changes**, lobby handles and the host role on rejoin.

## Starting the game

- **Windows 11.** Double-click `RoNFixes-Multiplayer-0.1.1-Windows11.exe`. The launcher extracts its files to `%LOCALAPPDATA%\RoNFixes\Multiplayer\0.1.1`.
- **Linux x86‑64 preview.** Extract the archive in your file manager and double-click `Start-RoNFixes`. The launcher uses Proton and the matching runtime from the native Steam installation.

Sign in to Steam and close Rise of Nations if it is already running. **Play** in the Steam library still starts the unpatched game.

## Validation

172 Windows tests and the offline Linux launcher tests passed. The additional zoom step was observed in an isolated solo match against the AI. The new networking comparisons were checked against original code with reproducible timestamps at the rollover boundary. The lobby fixes were verified on two Windows PCs with 0.1.0. A new LAN or online test for the timeout and a Linux launch under Proton remain untested.

---

<a name="deutsch"></a>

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
