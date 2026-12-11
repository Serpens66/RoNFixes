# Host-Lobby-Diagnose fuer EE 2024

Version 0.2.0-mpdiag2, 2026-10-05. Experimentelles Diagnosepaket fuer Steam-Build 14787288 (00.2024.06.2000). Es protokolliert die Lobby-Erstellung und das Verlassen. Die Multiplayer-Fehler sind damit noch nicht repariert. Der vorhandene Save-Ladefix ist in dieser separaten Konfiguration ausgeschaltet.

## Test durchfuehren

1. Steam starten und anmelden. Eine bereits laufende Spielinstanz vorher normal schliessen.
2. Das Diagnoseprofil mit dem Launcher und der verifizierten eigenen Steam-Spielinstallation starten. Der Startaufruf steht unten. Die Spielversion wird vom Starter geprüft.
3. Den bekannten Ablauf zum Erstellungsfehler ausfuehren. Danach im selben Spielprozess noch einmal versuchen, eine Lobby zu erstellen. Wenn moeglich, auch eine erfolgreiche Erstellung mit anschliessendem Verlassen und erneutem Erstellen aufzeichnen.
4. Spiel normal beenden. Beide neuen Dateien unter `logs` zur Auswertung aufbewahren: `Multiplayer-<Zeit>.log` und `Multiplayer-<Zeit>-bootstrap.txt`. Kurz dazuschreiben, welcher Versuch scheiterte und was sichtbar war.

Startaufruf aus dem Diagnosepaket: `powershell -NoProfile -File .\Start-MultiplayerDiagnostics.ps1 -Game "D:\Spiele\Rise of Nations\riseofnations.exe"`.

Jeder Start erzeugt eigene Protokolle. Das Paket muss ausserhalb des Spielordners bleiben; es installiert dort nichts. Fuer den normalen Betrieb das Spiel wieder wie gewohnt starten. Die Hauptkonfiguration von RONFixes aktiviert diese Diagnose nicht automatisch.

## Inhalt der Protokolle

`READY hooks=14` und `READY proxy_hooks=2` bestaetigen die Installation aller Messstellen. Die geladene CrossplayProxy.dll wird zusaetzlich anhand SHA256, CodeView-GUID und Age geprueft. Jede `MPDIAG`-Zeile nennt Ereignisnummer, monotone Millisekunden und Thread. Erfasst werden Beginn des UI-Versuchs, LobbyManager-Erstellung, Ablehnung wegen vorhandenem Index, Dienstaufruf, originaler Dienstfehlertext, Erstellungsabschluss vor/nach nativer Zustandsbereinigung, Leave-Aufruf und ausgewaehlte Leave-Abschlusswege sowie UI-Ergebnis und Rueckkehr aus dem Modal-Dialog.

`update_completed` erfasst den Dispatcherstatus und, bei vorhandenem Ereignis, den urspruenglichen SDK-Status `original_result`. `update_version_compare` erfasst `expected_version` und `observed_version`. So bleiben Netzwerkfehler sichtbar, die Vanilla sonst durch den Versionsfehler F3 ersetzen kann. Ereignis-/Objektadressen und Lobby-Handles dienen nur zur Zuordnung; sie sind keine dauerhaften Sitzungsnummern.

Manager-Adressen, Index, Host-/Join-/Create-/Leave-/Update-Flags und die Laengen vorhandener Lobby-IDs helfen beim Vergleich der Versuche. Lobby-ID-Inhalte, Spielernamen, Lobbyname, Passwort und Authentifizierungspuffer werden nicht ausgelesen. Der originale Fehlertext kann eine vom Dienst eingefuegte Lobbykennung enthalten; er ist auf 2048 Zeichen begrenzt und entsprechend gekennzeichnet.

Spaete oder doppelte Rueckmeldungen bleiben einzelne Ereignisse. `attempt` zaehlt nur den Eintritt in `create_room`; andere Ereignisse werden nicht ungeprueft dem zuletzt begonnenen Versuch zugeschrieben. Ein fehlender Abschluss allein beweist keinen bestimmten Timeout. Fuer die Reihenfolge bei mehreren Threads Ereignisnummern und Zeitangaben gemeinsam betrachten.

## Geprueft und noch offen

Win32-Build und sieben automatisierte Tests bestanden, darunter die 14 echten Messstellen auf einer privaten relokierten EXE-Kopie, Byteabweichung, teilweise Installation/Ruecknahme, Context-Erhalt, Fehlerstring-Kopie und ein tatsaechlicher Hook auf einer synthetischen Testfunktion. Kein Spielcode wurde in diesen Tests ausgefuehrt. Die erste Diagnoseversion hat den Nutzerfehler F3 mit anschliessendem C9 praktisch erfasst. Fuer die zwei neuen Proxy-Messstellen ist der Spieltest noch offen; Proton bleibt ungeprueft. Zusaetzlich bestanden Tests der zwei echten Proxy-Stellen auf privater Abbildung, teilweiser Installation/Ruecknahme, negativer SDK-Status, unterschiedliche Versionen und Timeout ohne gueltigen Ereigniszeiger.

Die Diagnose aendert keine Spielentscheidungen und ruft keine nativen Netzwerkfunktionen zusaetzlich auf. Synchrones Logging kann das zeitliche Verhalten beeinflussen. Der Update-Abschluss wird nun auch innerhalb des Proxys beobachtet; nicht jede tiefere PlayFab-/Party-Stufe besitzt bereits eine eigene Messstelle. Der umfassende Multiplayer-Audit laeuft weiter.

[Diagnosemodul mit EXE- und Proxy-Hookplan](../src/fixes/multiplayer_diagnostics/module.cpp) · [Diagnose-Fixture](../tests/multiplayer_diagnostics_tests.cpp).

## Beobachtung beim Wiederbeitritt

Der EE-2024-Build vom 10.12.2026 ergänzt fünf Messstellen für Staging-Beitritt, Beitrittsmeldung, Anzeige, Setup-Einstieg und Hostwechsel. Die Beitrittsmeldung protokolliert die Rollen aus LobbyManager und NetSys, die Gleichheit von beitretendem Spieler und Owner sowie den Rücksprung relativ zur Spiel-EXE. Bei einem verlagerten Aufruf kann dieser Wert auf das Trampolin außerhalb der EXE zeigen. Die Meldung gibt keine Spielerkennungen aus. `joined_user_is_owner` ist `1` bei Übereinstimmung, `0` bei zwei lesbaren unterschiedlichen IDs und `unavailable`, wenn der Vergleich wegen fehlender, ungültiger oder nicht vollständig lesbarer Daten ausfällt. Der vollständige Umfang von `READY hooks` hängt von den aktivierten Fixes ab. [Zwei-PC-Lobby](Multiplayer_Test_Evidence.md#zwei-windows-pcs-bis-zur-lobby)

Im EE-2024-Quelldetailreview vom 11.12.2026 bestätigte `multiplayer_diagnostic_contracts` die drei Zustände mit synthetischen Join-DTOs am registrierten Diagnose-Callback. Frühere Protokolle können bei unlesbaren IDs ebenfalls `0` enthalten. In aktuellen Protokollen sind solche Fälle als `unavailable` erkennbar. [Fixture](../tests/multiplayer_diagnostics_tests.cpp).

## Beobachtung beim allgemeinen Lobby-Chat

`MPCHAT` protokolliert Anfrage, Suche, PlayFab-Beitritt oder -Erstellung, Party-Verbindung, Veröffentlichung und Austritt. Bei nativen Fehlerpfaden nach dem PlayFab-Beitritt unterscheidet es abgelehnten Beitritt, fehlenden Netzwerkdescriptor und fehlenden NetworkClient. Die Ereignisse enthalten die monotone Zeit, das laufende Beitrittsflag und an den passenden Stellen einen numerischen oder booleschen Ergebniswert. Chattexte und Spielerkennungen gehören nicht zu diesen Messdaten. [Messstellen](../src/fixes/multiplayer_diagnostics/module.cpp)
