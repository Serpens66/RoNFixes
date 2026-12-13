[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# RoNFixes plugin integration

RoNFixes supplies gameplay modules to the RONModBase [runtime and extension contract](https://github.com/Serpens66/RONModBase/blob/main/docs/Architecture.md#english). Use the [fix catalog](Fix_Catalog.md#english) for hook-site ownership, test coverage and shared settings. Enable independent DLLs under `[plugins]` and select components of the shared multiplayer DLL under `[fixes]`.

## Feature status API v1

The [SDK status API](https://github.com/Serpens66/RONModBase/blob/main/docs/Architecture.md#feature-status-api-v1) reports the status published by the installed plugin and host.

## Additional optional multiplayer proxy fixes

The 2024 runtime accepts `multiplayer_member_removed` and `multiplayer_context_retention` in `[fixes]`. Both are off when not set; the shipped `RoNFixes.ini` enables them. They use the existing exact host and proxy identity checks and the shared proxy HookManager transaction. The first fixes local member classification by comparing entity ID and type contents. The second keeps each expired 56-byte callback allocation until process exit so an old SDK context address cannot match a later request. The native timeout path still destroys callback captures. Each reservation consumes 56 bytes plus allocator overhead per timeout.

The multiplayer plugin provides both switches. They are disabled in the diagnostics profile. Native fixture and combined hook-installation tests passed. Live Steam multiplayer validation remains open. The separate `multiplayer_lifecycle` switch, which defaults to false, controls the creation and close lifecycle bundle.

The lifecycle option installs the full 26-hook creation and close bundle. Before activation the runtime checks the PlayFab DLL SHA-256, CodeView GUID and age, and x86 machine type in addition to the existing game and proxy checks. PFLobbyLeave must resolve to the validated export RVA and match the proxy import slot. The proxy and SDK modules remain pinned for the life of the process. The runtime prepares the observer before installing hooks. The first native creation callback binds its owner thread, and the runtime retains the observer after successful initialization. On failure it removes the hooks before clearing and destroying the unused observer. Installation requires the existing launcher bootstrap before gameplay.

Six relevant regression targets passed in `lifecycle-runtime-ctest.log`, including launcher bootstrap with the probe. The probe tests bootstrap with test hooks. The actual lifecycle code still needs an in-game integration test. The diagnostics distribution remained unchanged.

Lifecycle invariant failures are logged once per affected state as “protection degraded”, with the component, operation, and thread ID. That message indicates reduced protection. Hook state and the existing failure and forwarding paths remain as before. Thread binding tests verify one log entry per failed observer, including with competing callers.

The `multiplayer_create_error` switch is off when not set; the shipped profile enables it. It reports a completed lobby creation failure through the existing localized native dialog. It checks both the negative result byte and local completion state 4 before jumping to the validated error block. When diagnostics are enabled, the runtime combines the shared create-result interception into one hook and calls the diagnostic observer first. The original branch and dialog fixture passed 45 cases, including incomplete states and observer ordering. Actual dialog rendering and full native cleanup remain outside this fixture. The diagnostics distribution was unchanged.

The `multiplayer_session_failure` switch is off when not set; the shipped profile enables it. After existing native cleanup, it corrects completion of a failed Party setup. It changes only Starting (1) to Stopped (0) before native error delivery, following the existing authentication-failure convention and retaining the reusable PF object. The SDK teardown sequence remains the same. All 256 original and patched native completion cases passed, as did configuration and combined 32-proxy-hook installation. SDK fault injection and a real Steam login retry remain untested. The switch leaves generation tracking for competing login attempts as before. The diagnostics distribution remained unchanged.

The `multiplayer_owner_guard` switch is off when not set; the shipped profile enables it. It handles the validated case where PFLobbyGetOwner reports success and returns a null pointer. The guard skips only owner refresh before the creation of a temporary owner string and resumes the native failed-query path. Other lobby processing continues with the previous owner in the cache. The guard prevents the null dereference. Host migration still has its own contract. Eight original and patched native SDK getter and proxy consumer cases reproduce the original access violation and verify the guard. Core configuration and combined 33-proxy-hook installation passed in `owner-guard-ctest.log`. Live Steam validation remains open. The diagnostics distribution remained unchanged.

---

<a name="deutsch"></a>

# RoNFixes-Plugin-Integration

RoNFixes steuert Spielfixes zur [RONModBase-Laufzeit](https://github.com/Serpens66/RONModBase/blob/main/docs/Architecture.md#deutsch) bei. Im [Fix-Katalog](Fix_Catalog.md#deutsch) stehen Zuständigkeit für Hook-Stellen, Testabdeckung und gemeinsame Einstellungen. Aktiviere einzelne DLLs unter `[plugins]`. Unter `[fixes]` stehen die Komponenten der gemeinsamen Multiplayer-DLL.

## Weitere optionale Multiplayer-Proxy-Fixes

Die 2024-Laufzeit akzeptiert `multiplayer_member_removed` und `multiplayer_context_retention` unter `[fixes]`. Beide sind ohne Eintrag aus; die mitgelieferte `RoNFixes.ini` schaltet sie ein. Sie verwenden die bestehenden exakten Identitätsprüfungen für EXE und Proxy sowie die gemeinsame Proxy-Transaktion im HookManager. Die erste Option ordnet das lokale Mitglied anhand des Inhalts von Entity-ID und Entity-Typ zu. Die zweite reserviert pro Timeout den freigegebenen 56-Byte-Rückrufspeicher bis zum Prozessende, damit eine alte SDK-Kontextadresse nicht zu einer späteren Anfrage passt. Der native Timeoutpfad zerstört weiterhin die gespeicherten Rückrufdaten. Pro Timeout fallen 56 Byte zuzüglich Allokator-Overhead an.

Das Multiplayer-Plugin stellt beide Optionen bereit. Im Diagnoseprofil sind sie deaktiviert. Native Fixtures und kombinierte Hook-Installation waren erfolgreich. Ein echter Steam-Multiplayertest steht noch aus. Das Bündel für Erstellungs- und Schließvorgänge wird separat über `multiplayer_lifecycle` aktiviert und ist standardmäßig aus.

Die Lifecycle-Option installiert alle 26 Hooks für Erstellungs- und Schließvorgänge. Vor der Aktivierung prüft sie zusätzlich zur Spiel- und Proxy-Identität den SHA-256, die CodeView-GUID mit Age und den x86-Maschinentyp der PlayFab-DLL. PFLobbyLeave muss auf die geprüfte Export-RVA auflösen und zum Import-Slot des Proxys passen. Proxy und SDK bleiben bis zum Prozessende geladen. Die Laufzeit bereitet den Beobachter vor der Hook-Installation vor. Beim ersten nativen Create-Rückruf bindet er den zuständigen Thread. Nach erfolgreicher Initialisierung bleibt der Beobachter erhalten. Schlägt die Installation fehl, entfernt die Laufzeit erst die Hooks und verwirft danach den unbenutzten Beobachter. Die Installation setzt den Start über den vorhandenen Launcher-Bootstrap voraus.

Sechs relevante Regressionstests waren laut `lifecycle-runtime-ctest.log` erfolgreich, darunter der Launcher-Bootstrap mit der Probe-DLL. Der Probe-Test verwendet eigene Test-Hooks. Für die tatsächliche Lifecycle-Integration ist ein eigener Spieltest erforderlich. Die Diagnoseausgabe blieb unverändert.

Verletzungen der Lifecycle-Invarianten werden einmal je betroffenem Zustand als „protection degraded“ protokolliert, zusammen mit Komponente, Operation und Thread-ID. Die Meldung weist auf einen eingeschränkten Schutz hin. Installierte Hooks sowie das bisherige Fehler- und Weiterleitungsverhalten bleiben dabei erhalten. Tests zur Thread-Bindung verifizieren einen Logeintrag pro fehlgeschlagenem Beobachter, auch bei konkurrierenden Aufrufen.

Die Einstellung `multiplayer_create_error` ist ohne Eintrag aus; die mitgelieferte INI schaltet sie ein. Sie meldet eine abgeschlossene fehlgeschlagene Lobby-Erstellung im vorhandenen lokalisierten Spieldialog. Vor dem Sprung in den geprüften Fehlerblock kontrolliert sie das negative Ergebnisbyte und den lokalen Abschlusszustand 4. Bei aktiver Diagnose kombiniert die Laufzeit das Abfangen des Create-Ergebnisses in einem Hook und ruft zuerst den Diagnosebeobachter auf. Das native Fixture für Verzweigung und Dialog bestand 45 Fälle, darunter unvollständige Zustände und die Reihenfolge der Beobachter. Die tatsächliche Darstellung des Dialogs und das vollständige native Aufräumen sind separat zu prüfen. Die Diagnoseausgabe blieb unverändert.

Die Einstellung `multiplayer_session_failure` ist ohne Eintrag aus; die mitgelieferte INI schaltet sie ein. Sie korrigiert den Abschluss einer fehlgeschlagenen Party-Einrichtung nach dem vorhandenen nativen Aufräumen. Vor der nativen Fehlerzustellung ändert sie ausschließlich Starting (1) zu Stopped (0) und folgt damit dem Ablauf bei fehlgeschlagener Authentifizierung. Das wiederverwendbare PF-Objekt bleibt erhalten. Der SDK-Abbau bleibt unverändert. Alle 256 nativen Vergleichsfälle mit und ohne Patch sowie Konfiguration und kombinierte Installation der 32 Proxy-Hooks waren erfolgreich. SDK-Fehlerinjektion und eine echte Steam-Anmeldewiederholung wurden noch nicht geprüft. Die Behandlung konkurrierender Anmeldeversuche bleibt unverändert. Die Diagnoseausgabe blieb unverändert.

Die Einstellung `multiplayer_owner_guard` ist ohne Eintrag aus; die mitgelieferte INI schaltet sie ein. Sie behandelt den geprüften Fall, in dem PFLobbyGetOwner Erfolg mit Nullzeiger zurückgibt. Der Fix überspringt ausschließlich die Owner-Aktualisierung vor dem Anlegen des temporären Owner-Strings und setzt die Verarbeitung im nativen Fehlerpfad fort. Die übrige Lobby-Verarbeitung verwendet den bisherigen Owner im Cache. So wird die Nullzeiger-Dereferenzierung vermieden. Die Host-Migration hat einen eigenen Vertrag. Acht native Vergleichsfälle mit SDK-Getter und Proxy-Verbraucher reproduzieren die Zugriffsverletzung und belegen den Fix. Konfiguration und kombinierte Installation der 33 Proxy-Hooks waren laut `owner-guard-ctest.log` erfolgreich. Der Test unter Steam steht noch aus. Die Diagnoseausgabe blieb unverändert.
