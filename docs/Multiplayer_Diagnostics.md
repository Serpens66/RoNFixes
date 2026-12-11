[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Host lobby diagnostics for EE 2024

Version 0.2.0-mpdiag2, 2026-10-05. This experimental diagnostics package targets Steam build 14787288 (00.2024.06.2000) and logs lobby creation and departure. This configuration records multiplayer failures for analysis and disables the existing save-load fix.

## Running a test

1. Start Steam and sign in. Close any running instance of the game normally.
2. Launch the diagnostics profile with the launcher and your verified Steam installation using the command below. The launcher checks the game version.
3. Reproduce the lobby creation failure. Attempt to create a lobby again in the same game process. If possible, also record a successful creation, then leave and create another lobby.
4. Close the game normally. Keep both new files from `logs` for analysis, `Multiplayer-<Time>.log` and `Multiplayer-<Time>-bootstrap.txt`. Add a short note describing which attempt failed and what you saw.

From the diagnostics package, run `powershell -NoProfile -File .\Start-MultiplayerDiagnostics.ps1 -Game "D:\Games\Rise of Nations\riseofnations.exe"`.

Each launch writes separate logs. Keep the package outside the game folder. To resume ordinary play, start the game as usual. The main RoNFixes configuration leaves this diagnostics profile off by default.

## Log contents

`READY hooks=14` and `READY proxy_hooks=2` confirm that all instrumentation points were installed. The diagnostics also verify the loaded `CrossplayProxy.dll` using its SHA-256, CodeView GUID and Age. Each `MPDIAG` line includes the event number, monotonic timestamp in milliseconds and thread. The logs capture the start of the UI attempt, LobbyManager creation, rejection due to an existing index, the service call, original service error text, creation completion before and after native cleanup, the Leave call and selected Leave completion paths, and the UI result and return from the modal dialog.

`update_completed` records the dispatcher status and, when an event is present, the original SDK status in `original_result`. `update_version_compare` records `expected_version` and `observed_version`. This preserves network errors the original game may otherwise replace with version error F3. Event and object addresses and lobby handles serve as correlation data for the current process.

Manager addresses, indices, Host/Join/Create/Leave/Update flags and lengths of existing lobby IDs help compare attempts. The logs omit raw lobby IDs, player names, lobby name, password and authentication buffers. The original error text may include a service-supplied lobby identifier. This field is limited to 2048 characters and labeled accordingly.

Late or duplicate callbacks appear as separate events. `attempt` increments only when entering `create_room`. Interpret other events from their own context before associating them with the latest attempt. A missing completion on its own leaves the cause open. Use event numbers together with timestamps to interpret order across threads.

## Validation and open tests

The Win32 build and seven automated tests passed. These included the 14 actual hook sites on a local relocated copy of the EXE, byte mismatch, partial installation and rollback, context preservation, copying the error string, and a live hook on a synthetic test function. These tests did not execute game code. The first diagnostics version captured the reported F3 error followed by C9 in the game. The two new proxy sites still need an in-game test and Proton is untested. Additional tests passed for the two actual proxy sites in a local mapped image, partial installation and rollback, a negative SDK status, mismatched versions and a timeout without a valid event pointer.

The diagnostics observe existing game decisions and native network calls. Synchronous logging can affect timing. Update completion is now also observed inside the proxy. Instrumentation of deeper PlayFab and Party stages is still in progress, as is the wider multiplayer audit.

[Diagnostics module with EXE and proxy hook plan](../src/fixes/multiplayer_diagnostics/module.cpp) · [Diagnostics fixture](../tests/multiplayer_diagnostics_tests.cpp).

## Observing rejoin attempts

The EE 2024 build from 2026-12-10 adds five instrumentation points for staging join, join notification, display, setup entry and host migration. The join notification records the roles from LobbyManager and NetSys, whether the joining player matches the owner and the return address relative to the game EXE. For a relocated call, this value can point to the trampoline outside the EXE. The notification omits player IDs. `joined_user_is_owner` is `1` for a match, `0` for two readable, different IDs, and `unavailable` when data is missing, invalid or only partially readable. The full `READY hooks` count depends on the enabled fixes. [Two-PC lobby](Multiplayer_Test_Evidence.md#two-windows-pcs-in-one-lobby)

During the EE 2024 source review on 2026-12-11, `multiplayer_diagnostic_contracts` confirmed all three states using synthetic join DTOs at the registered diagnostics callback. Earlier logs can also contain `0` for unreadable IDs. Current logs report such cases as `unavailable`. [Fixture](../tests/multiplayer_diagnostics_tests.cpp).

## Observing the general lobby chat

`MPCHAT` records the request, search, PlayFab join or creation, Party connection, publication and exit. On native failure paths after the PlayFab join, it distinguishes a rejected join, a missing network descriptor and a missing NetworkClient. Events include the monotonic timestamp, the current join-in-progress flag and a numeric or Boolean result where applicable. These events omit chat text and player IDs. [Instrumentation points](../src/fixes/multiplayer_diagnostics/module.cpp)

---

<a name="deutsch"></a>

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
