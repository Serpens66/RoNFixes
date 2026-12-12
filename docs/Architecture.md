[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Runtime and extension contract

## Launcher bootstrap

The x86 launcher creates its own target process as a debuggee. It lets the Windows loader run and suspends the main thread before the PE entry point. After the breakpoint fires, the launcher removes the temporary INT3 and restores EIP and the instruction cache. LoadLibraryW and the exported initializer run on separate bootstrap threads while the main entry point stays blocked. The launcher calculates the address of LoadLibraryW in the target from its actual module base and export RVA, allowing for different ASLR bases.

The launcher detaches the debugger and releases the main thread after status 0. If initialization fails, it terminates only the process it started. DllMain installs no hooks. The initialized DLL stays loaded until process exit, with its active hooks in place. Hot reload is unavailable.

The bootstrap request contains magic, version, size, and bounded UTF-16 paths. Status 0 means ready. Status 10 indicates an invalid request, 11 an unknown build, 12 an invalid configuration, 13 an unverified audit contract, 14 a hook error, 15 an internal error, and 16 a plugin error. The launcher returns 125 for its own failures. On normal exit it returns the game's exit code.

## Identity and modules

The production DLL verifies the full EXE SHA-256, PE32 machine type, and RSDS CodeView GUID and age. It accepts only the baseline pinned in `src/game/ee2024/build.hpp`. Each hook has an RVA and a complete validated byte sequence. Its address is the loaded module base plus that RVA. Unrecognized binaries remain unpatched.

The [feature catalog](../src/core/features.hpp) defines stable IDs, defaults for omitted INI settings, requirements between switches, and features supplied by bundles. RoNFixes loads shipped fixes through the same [plugin interface](Mod_Packages.md#start-a-native-plugin) as third-party mods. One plugin can expose multiple separately configurable features when they share native hooks or process state. The [fix catalog](Fix_Catalog.md#english) lists the available switches and their dependencies.

The host checks the submitted hook plans together before installing any of them. Conflict detection covers the entire validated region, including bytes beyond the jump. Plugins that need the same site must share a single adapter with a defined callback order. The host rejects overlapping plans and owns the installed hooks through process exit.

Each inline hook that calls the original needs its own initially empty trampoline slot. The slot must remain alive through rollback. Multiple hooks may use the same detour code, but they must store their original trampolines in distinct variables. Otherwise earlier hooks would call the last published trampoline. `HookManager` rejects that plan before activation.

`HookManager` encapsulates SafetyHook. It creates disabled hooks first, including the decoder and trampolines. It stops if the required instruction span exceeds the validated range. The manager reserves all resources before activation. If activation fails, it disables active hooks in reverse order, checks the original bytes, and flushes the instruction cache. Rollback failure blocks release of the target process. Destruction of a manager before the game entry point also cleans up previously successful modules.

On Windows the pinned SafetyHook revision temporarily protects memory pages and uses an exception handler. Threads continue running unless they hit the protected path. SafetyHook leaves some VirtualProtect results unchecked and relies on its caller to flush the instruction cache. The shared manager adds the cache flush and checks activation and rollback. Platform behavior still requires separate validation.

The host activates startup plans during bootstrap. A plugin that handles a DLL loaded later may use the host's late hook-group functions at audited, serialized points in that DLL's native load and unload path. Each late group targets one loaded image. The graphics diagnostics plugin submits its renderer group after the successful native `LoadLibraryW` and before factory resolution. It removes the group after native renderer shutdown and before `FreeLibrary`. Both operations use the central hook management and collision checks. General plugin hot reload is unavailable. [Renderer contract](Graphics_Device_Diagnostics.md)

For `RF_HOOK_MID`, supply a Win32 callback compatible with `safetyhook::MidHookFn`, explicitly `void __cdecl callback(safetyhook::Context&)`. On x86 `safetyhook::Context` aliases `safetyhook::Context32` in the pinned revision. For `RF_HOOK_INLINE`, use the target function's audited calling convention and signature. [Dependency revisions](../third_party/Versions.md#english)

## Add a module

1. Audit the vanilla function, including states, ABI, lifetime, SEH cleanup, and reentrancy. Record the evidence and test limits in the module.
2. Document build-specific RVAs, complete expected instruction bytes, register and stack assumptions, and ownership at the hook site. Keep contracts used by one fix with that fix. Shared native data and adapters belong under `game/ee2024`.
3. Implement the module under `fixes/<id>`. Declare the ID, default and dependencies in the feature catalog. Add the option to the fix catalog and the all-off profile. Register a plugin for an independent fix. For a fix that shares a native site, extend the plugin that owns the site. Submit the validated plan during plugin preparation.
4. Keep per-attempt state within the relevant fix, scoped by SetupWin instance and nested call. Unverified vanilla behavior requires a feature-specific audit.
5. Check reproduction, corrected behavior, repeated use, and rollback. Where fixes share a hook site, verify their combined installation. Document the reproducible test and its limits in the module folder or a guide in this repository.

The camera step under [fixes/farther_zoom](../src/fixes/farther_zoom/) is a small example of an independent EXE fix with its own eligibility check and hook plan.

The test DLL `RoNFixesProbe.dll` is a separate build target with a marker-controlled test adapter. Only the probe recognizes that marker. Production still requires the approved game baseline.

## Feature status API v1

A Win32 mod running in the game process can resolve the named export `RoNFixesQueryFeatureV1` from the already loaded DLL with `GetProcAddress`. Start with `GetModuleHandleW(L"RoNFixes.dll")` for standard installations. Supply the existing module handle if the launcher used a custom DLL name. Use the calling convention and return values in the [C header](../include/RoNFixes/feature_status.h). Pass the ASCII module ID from the [fix catalog](Fix_Catalog.md#english) and its byte length, excluding any terminator. The buffer must be readable for the supplied length and contain 1 to 63 lowercase ASCII letters, digits, or underscores. [Win32 C example](../examples/query_feature.c)

| Status | Meaning |
| --- | --- |
| `RF_FEATURE_ACTIVE` | The feature was installed directly. |
| `RF_FEATURE_ACTIVE_VIA_BUNDLE` | An installed bundle supplies the behavior. The status is the same when both switches are enabled. For example, `multiplayer_search_recovery` supplies the `multiplayer_search_failure` behavior. |
| `RF_FEATURE_OFF` | The feature is disabled and no installed bundle supplies it. |
| `RF_FEATURE_UNAVAILABLE` | The feature was requested but could not be installed in this runtime. |
| `RF_FEATURE_UNKNOWN` | The ID is absent from this RoNFixes version. |
| `RF_FEATURE_NOT_READY` | Successful bootstrap has yet to publish feature status. |
| `RF_FEATURE_INVALID_ARGUMENT` | The ID pointer is null, the length is outside the supported range, or the bytes do not form a valid ID. |

The snapshot describes the local process after bootstrap. It describes installed behavior that may apply only to specific game modes and gives no information about peer compatibility. Use the existing mod behavior if the DLL, export, or feature is unavailable. The v1 interface provides this query without adding game hooks.

## Engine mod events

The [optional observation feature](Mod_Observation.md) provides a versioned polling API for local game-context, mod-file and artifact events.

## Additional optional multiplayer proxy fixes

The 2024 runtime accepts `multiplayer_member_removed` and `multiplayer_context_retention` in `[fixes]`. Both default to false. They use the existing exact host and proxy identity checks and the shared proxy HookManager transaction. The first fixes local member classification by comparing entity ID and type contents. The second keeps each expired 56-byte callback allocation until process exit so an old SDK context address cannot match a later request. The native timeout path still destroys callback captures. Each reservation consumes 56 bytes plus allocator overhead per timeout.

The multiplayer plugin provides both switches. They are disabled in the diagnostics profile. Native fixture and combined hook-installation tests passed. Live Steam multiplayer validation remains open. The separate `multiplayer_lifecycle` switch, which defaults to false, controls the creation and close lifecycle bundle.

The lifecycle option installs the full 26-hook creation and close bundle. Before activation the runtime checks the PlayFab DLL SHA-256, CodeView GUID and age, and x86 machine type in addition to the existing game and proxy checks. PFLobbyLeave must resolve to the validated export RVA and match the proxy import slot. The proxy and SDK modules remain pinned for the life of the process. The runtime prepares the observer before installing hooks. The first native creation callback binds its owner thread, and the runtime retains the observer after successful initialization. On failure it removes the hooks before clearing and destroying the unused observer. Installation requires the existing launcher bootstrap before gameplay.

Six relevant regression targets passed in `lifecycle-runtime-ctest.log`, including launcher bootstrap with the probe. The probe tests bootstrap with test hooks. The actual lifecycle code still needs an in-game integration test. The diagnostics distribution remained unchanged.

Lifecycle invariant failures are logged once per affected state as “protection degraded”, with the component, operation, and thread ID. That message indicates reduced protection. Hook state and the existing failure and forwarding paths remain as before. Thread binding tests verify one log entry per failed observer, including with competing callers.

The optional `multiplayer_create_error` switch defaults to false. It reports a completed lobby creation failure through the existing localized native dialog. It checks both the negative result byte and local completion state 4 before jumping to the validated error block. When diagnostics are enabled, the runtime combines the shared create-result interception into one hook and calls the diagnostic observer first. The original branch and dialog fixture passed 45 cases, including incomplete states and observer ordering. Actual dialog rendering and full native cleanup remain outside this fixture. The diagnostics distribution was unchanged.

The optional `multiplayer_session_failure` switch defaults to false. After existing native cleanup, it corrects completion of a failed Party setup. It changes only Starting (1) to Stopped (0) before native error delivery, following the existing authentication-failure convention and retaining the reusable PF object. The SDK teardown sequence remains the same. All 256 original and patched native completion cases passed, as did configuration and combined 32-proxy-hook installation. SDK fault injection and a real Steam login retry remain untested. The switch leaves generation tracking for competing login attempts as before. The diagnostics distribution remained unchanged.

The optional `multiplayer_owner_guard` switch defaults to false. It handles the validated case where PFLobbyGetOwner reports success and returns a null pointer. The guard skips only owner refresh before the creation of a temporary owner string and resumes the native failed-query path. Other lobby processing continues with the previous owner in the cache. The guard prevents the null dereference. Host migration still has its own contract. Eight original and patched native SDK getter and proxy consumer cases reproduce the original access violation and verify the guard. Core configuration and combined 33-proxy-hook installation passed in `owner-guard-ctest.log`. Live Steam validation remains open. The diagnostics distribution remained unchanged.

---

<a name="deutsch"></a>

# Laufzeit und Erweiterungsvertrag

## Bootstrap

Der x86-Starter erstellt ausschließlich seinen eigenen Zielprozess als Debuggee. Er lässt den Windows-Loader laufen und hält die Hauptausführung vor dem PE-Einstieg an. Ein temporäres INT3 wird nach dem Halt vollständig zurückgenommen; EIP und Instruktionscache werden wiederhergestellt. LoadLibraryW und die exportierte Initialisierung laufen auf separaten Bootstrap-Threads, während der Programmeinstieg gesperrt bleibt. Die Adresse des tatsächlichen LoadLibraryW-Moduls wird im Zielprozess per Modulbasis plus Export-RVA ermittelt; gemeinsame ASLR-Basen werden nicht angenommen.

Erst nach Status 0 trennt der Starter die Debug-Verbindung und gibt die Hauptausführung frei. Bei Fehlern beendet er ausschließlich seinen selbst gestarteten Prozess. DllMain installiert keine Hooks. Die initialisierte DLL wird bis Prozessende festgehalten; laufende Hooks werden nicht entladen. Kein Hot-Reload.

Die Bootstrap-Anforderung hat Magic, Version, Größe und begrenzte UTF-16-Pfade. Die Statuswerte reichen von 0 für „bereit“ bis zu den Fehlercodes 10 bis 16. Sie stehen für eine ungültige Anforderung (10), einen unbekannten Build (11), eine ungültige Konfiguration (12), einen offenen Auditvertrag (13), einen Hookfehler (14), einen internen Fehler (15) oder einen Pluginfehler (16). Der Starter selbst liefert 125 für seine Fehler. Bei normalem Ablauf übernimmt er den Exitcode des Spiels.

## Identität und Module

Die Produktions-DLL prüft vollständigen EXE-SHA-256, PE32-Maschine und RSDS-CodeView-GUID/Age. Nur die unter `src/game/ee2024/build.hpp` festgeschriebene Baseline ist zugelassen. Jeder Hook besitzt einen RVA und eine vollständige geprüfte Bytefolge; Adresse = geladene Modulbasis + RVA. Unbekannte Binärdateien erhalten keine Hooks.

Der [Modulkatalog](../src/core/features.hpp) definiert stabile Kennungen, Standardwerte für fehlende INI-Einträge, Abhängigkeiten zwischen Schaltern und mitgelieferte Teilfunktionen. RoNFixes lädt mitgelieferte Fixes und Drittanbieter-Mods über dieselbe [Plugin-Schnittstelle](Mod_Packages.md#native-plugins). Ein Plugin kann mehrere separat konfigurierbare Funktionen bereitstellen, wenn sie sich native Hooks oder Prozesszustand teilen. Der [Fix-Katalog](Fix_Catalog.md#deutsch) listet die Schalter und ihre Abhängigkeiten.

Der Host prüft alle eingereichten Hookpläne gemeinsam, bevor er sie installiert. Zur Konflikterkennung zählt der gesamte geprüfte Bytebereich über die Sprunglänge hinaus. Funktionen an einer gemeinsamen Stelle brauchen einen Adapter mit festgelegter Aufrufreihenfolge. Der Host weist überlappende Pläne ab und verwaltet installierte Hooks bis zum Prozessende.

Jeder Inline-Hook mit Originalaufruf braucht einen eigenen, zunächst leeren Empfänger für das Trampolin. Der Empfänger lebt mindestens bis zur Rücknahme. Mehrere Hooks dürfen denselben Ersatzcode benutzen, aber ihre Originale nicht in dieselbe Variable schreiben. Andernfalls würde das zuletzt veröffentlichte Trampolin auch von den früheren Hooks aufgerufen. `HookManager` lehnt den Plan vor der Aktivierung ab.

SafetyHook bleibt hinter `HookManager` gekapselt. Hooks werden zunächst deaktiviert erzeugt, einschließlich Instruktionsdecoder und Trampoline. Überschreitet die benötigte Instruktionslänge den geprüften Bereich, wird abgebrochen. Alle Ressourcen werden vor Aktivierung reserviert. Bei Aktivierungsfehlern werden bereits aktivierte Hooks rückwärts deaktiviert, Originalbytes geprüft und der Instruktionscache geleert. Misslingt die Rücknahme, darf der Zielprozess nicht freigegeben werden. Vor Programmeinstieg zerstörte Manager räumen auch erfolgreiche frühere Module auf.

Die gewählte SafetyHook-Revision benutzt unter Windows zeitweilig gesperrte Speicherseiten mit einem Exception-Handler. Threads außerhalb des geschützten Pfads laufen weiter. Einige VirtualProtect-Rückgabewerte bleiben bei SafetyHook ungeprüft. Das Leeren des Instruktionscaches übernimmt der Aufrufer. Die gemeinsame Verwaltung ergänzt den Cache-Flush und prüft Aktivierung und Rücknahme. Das Plattformverhalten braucht eigene Prüfungen.

Der Host aktiviert Start-Hooks beim Bootstrap. Für eine später geladene DLL darf ein Plugin die Hook-Gruppen des Hosts an auditierten und serialisierten Stellen im nativen Lade- und Entladepfad verwenden. Jede Gruppe gehört zu genau einem geladenen Modul. Die Grafikdiagnose reicht ihre Renderer-Hooks nach erfolgreichem nativem `LoadLibraryW` und vor dem Auflösen der Factory ein. Sie entfernt die Gruppe nach dem nativen Beenden des Renderers und vor `FreeLibrary`. Beides läuft über die zentrale Hook-Verwaltung und Überschneidungsprüfung. Allgemeines Hot-Reload von Plugins ist nicht verfügbar. [Renderer-Vertrag](Graphics_Device_Diagnostics.md)

`RF_HOOK_MID` erwartet einen Win32-Callback gemäß `safetyhook::MidHookFn`, also `void __cdecl callback(safetyhook::Context&)`. Auf x86 steht `safetyhook::Context` in der festgeschriebenen Revision für `safetyhook::Context32`. Für `RF_HOOK_INLINE` gelten die auditierte Aufrufkonvention und Signatur der Zielfunktion. [Revisionen der Abhängigkeiten](../third_party/Versions.md#deutsch)

## Ein weiteres Modul hinzufügen

1. Vanilla-Funktion einschließlich Zuständen, ABI, Lebensdauer, SEH-Aufräumen und Wiedereintritt auditieren. Kurzbeleg und Testgrenzen im jeweiligen Modul dokumentieren.
2. Buildabhängige RVAs, vollständige erwartete Instruktionsbytes, Register/Stapel und Besitz an der Hook-Stelle dokumentieren. Behalte nur von einem Fix verwendete Verträge bei seiner Implementierung. Gemeinsame native Daten und Adapter gehören unter `game/ee2024`.
3. Implementiere das Modul unter `fixes/<kennung>`. Trage Kennung, Standardwert und Abhängigkeiten im Modulkatalog ein. Ergänze die Option im Fix-Katalog und im Profil ohne Hooks. Registriere für einen unabhängigen Fix ein Plugin. Erweitere bei einer gemeinsamen Hook-Stelle das Plugin, dem die Stelle gehört. Reiche den geprüften Hookplan bei der Plugin-Vorbereitung ein.
4. Pro-Ladeversuch-Zustände gehören zum jeweiligen Fix, getrennt nach SetupWin-Instanz und verschachteltem Aufruf. Die Core-Laufzeit stellt keinen globalen Ersatz für unbekannte Vanilla-Verträge bereit.
5. Reproduktion, korrigierten Ablauf, Wiederholung und Rücknahme prüfen. Bei gemeinsam genutzten Stellen die kombinierte Installation prüfen. Dokumentiere den reproduzierbaren Test und seine Grenzen im Modulordner oder in einem Leitfaden dieses Repositories.

Die Kamerastufe unter [fixes/farther_zoom](../src/fixes/farther_zoom/) ist ein kleines Beispiel für einen eigenständigen EXE-Fix mit eigener Zulässigkeitsprüfung und eigenem Hookplan.

Die Test-DLL `RoNFixesProbe.dll` ist ein separates Buildziel mit einem Marker-gesteuerten Testadapter. Diese Zulassung existiert nicht in `RoNFixes.dll`; sie kann keine Spielbaseline autorisieren.

## Status-API v1

Ein Win32-Mod im Spielprozess kann den Export `RoNFixesQueryFeatureV1` per `GetProcAddress` aus der bereits geladenen DLL beziehen. Bei einer Standardinstallation liefert `GetModuleHandleW(L"RoNFixes.dll")` das Handle. Bei abweichendem DLL-Namen das vorhandene Modulhandle übergeben. Aufrufkonvention und Statuswerte stehen im [C-Header](../include/RoNFixes/feature_status.h). Übergeben werden die ASCII-Kennung aus dem [Fix-Katalog](Fix_Catalog.md#deutsch) und ihre Bytezahl ohne Terminator. Der Puffer muss über diese Länge lesbar sein und 1 bis 63 ASCII-Kleinbuchstaben, Ziffern oder Unterstriche enthalten. [Win32-Beispiel in C](../examples/query_feature.c)

| Status | Bedeutung |
| --- | --- |
| `RF_FEATURE_ACTIVE` | Die Funktion wurde direkt installiert. |
| `RF_FEATURE_ACTIVE_VIA_BUNDLE` | Ein installiertes Gesamtmodul liefert die Funktion. Der Status gilt auch, wenn beide Schalter aktiv sind. Zum Beispiel liefert `multiplayer_search_recovery` das Verhalten von `multiplayer_search_failure`. |
| `RF_FEATURE_OFF` | Die Funktion ist aus und wird von keinem installierten Gesamtmodul geliefert. |
| `RF_FEATURE_UNAVAILABLE` | Die Funktion wurde angefordert, konnte in dieser Laufzeit aber nicht installiert werden. |
| `RF_FEATURE_UNKNOWN` | Diese RoNFixes-Version kennt die Kennung nicht. |
| `RF_FEATURE_NOT_READY` | Der Bootstrap hat den Status noch nicht veröffentlicht. |
| `RF_FEATURE_INVALID_ARGUMENT` | Der Zeiger ist null, die Länge liegt außerhalb des gültigen Bereichs oder die Bytes bilden keine gültige Kennung. |

Der Status gilt für den lokalen Prozess nach dem Bootstrap. Er zeigt installierte Funktionen an, deren Verhalten auf einzelne Spielmodi begrenzt sein kann. Bei fehlender DLL, fehlendem Export oder fehlender Funktion verwendet der Mod sein bisheriges Verhalten. Die Abfrage in v1 benötigt keine zusätzlichen Spiel-Hooks.

## Weitere optionale Multiplayer-Proxy-Fixes

Die 2024-Laufzeit akzeptiert `multiplayer_member_removed` und `multiplayer_context_retention` unter `[fixes]`. Beide sind standardmäßig aus. Sie verwenden die bestehenden exakten Identitätsprüfungen für EXE und Proxy sowie die gemeinsame Proxy-Transaktion im HookManager. Die erste Option ordnet das lokale Mitglied anhand des Inhalts von Entity-ID und Entity-Typ zu. Die zweite reserviert pro Timeout den freigegebenen 56-Byte-Rückrufspeicher bis zum Prozessende, damit eine alte SDK-Kontextadresse nicht zu einer späteren Anfrage passt. Der native Timeoutpfad zerstört weiterhin die gespeicherten Rückrufdaten. Pro Timeout fallen 56 Byte zuzüglich Allokator-Overhead an.

Das Multiplayer-Plugin stellt beide Optionen bereit. Im Diagnoseprofil sind sie deaktiviert. Native Fixtures und kombinierte Hook-Installation waren erfolgreich. Ein echter Steam-Multiplayertest steht noch aus. Das Bündel für Erstellungs- und Schließvorgänge wird separat über `multiplayer_lifecycle` aktiviert und ist standardmäßig aus.

Die Lifecycle-Option installiert alle 26 Hooks für Erstellungs- und Schließvorgänge. Vor der Aktivierung prüft sie zusätzlich zur Spiel- und Proxy-Identität den SHA-256, die CodeView-GUID mit Age und den x86-Maschinentyp der PlayFab-DLL. PFLobbyLeave muss auf die geprüfte Export-RVA auflösen und zum Import-Slot des Proxys passen. Proxy und SDK bleiben bis zum Prozessende geladen. Die Laufzeit bereitet den Beobachter vor der Hook-Installation vor. Beim ersten nativen Create-Rückruf bindet er den zuständigen Thread. Nach erfolgreicher Initialisierung bleibt der Beobachter erhalten. Schlägt die Installation fehl, entfernt die Laufzeit erst die Hooks und verwirft danach den unbenutzten Beobachter. Die Installation setzt den Start über den vorhandenen Launcher-Bootstrap voraus.

Sechs relevante Regressionstests waren laut `lifecycle-runtime-ctest.log` erfolgreich, darunter der Launcher-Bootstrap mit der Probe-DLL. Der Probe-Test verwendet eigene Test-Hooks. Für die tatsächliche Lifecycle-Integration ist ein eigener Spieltest erforderlich. Die Diagnoseausgabe blieb unverändert.

Verletzungen der Lifecycle-Invarianten werden einmal je betroffenem Zustand als „protection degraded“ protokolliert, zusammen mit Komponente, Operation und Thread-ID. Die Meldung weist auf einen eingeschränkten Schutz hin. Installierte Hooks sowie das bisherige Fehler- und Weiterleitungsverhalten bleiben dabei erhalten. Tests zur Thread-Bindung verifizieren einen Logeintrag pro fehlgeschlagenem Beobachter, auch bei konkurrierenden Aufrufen.

Die optionale Einstellung `multiplayer_create_error` ist standardmäßig aus. Sie meldet eine abgeschlossene fehlgeschlagene Lobby-Erstellung im vorhandenen lokalisierten Spieldialog. Vor dem Sprung in den geprüften Fehlerblock kontrolliert sie das negative Ergebnisbyte und den lokalen Abschlusszustand 4. Bei aktiver Diagnose kombiniert die Laufzeit das Abfangen des Create-Ergebnisses in einem Hook und ruft zuerst den Diagnosebeobachter auf. Das native Fixture für Verzweigung und Dialog bestand 45 Fälle, darunter unvollständige Zustände und die Reihenfolge der Beobachter. Die tatsächliche Darstellung des Dialogs und das vollständige native Aufräumen sind separat zu prüfen. Die Diagnoseausgabe blieb unverändert.

Die optionale Einstellung `multiplayer_session_failure` ist standardmäßig aus. Sie korrigiert den Abschluss einer fehlgeschlagenen Party-Einrichtung nach dem vorhandenen nativen Aufräumen. Vor der nativen Fehlerzustellung ändert sie ausschließlich Starting (1) zu Stopped (0) und folgt damit dem Ablauf bei fehlgeschlagener Authentifizierung. Das wiederverwendbare PF-Objekt bleibt erhalten. Der SDK-Abbau bleibt unverändert. Alle 256 nativen Vergleichsfälle mit und ohne Patch sowie Konfiguration und kombinierte Installation der 32 Proxy-Hooks waren erfolgreich. SDK-Fehlerinjektion und eine echte Steam-Anmeldewiederholung wurden noch nicht geprüft. Die Behandlung konkurrierender Anmeldeversuche bleibt unverändert. Die Diagnoseausgabe blieb unverändert.

Die optionale Einstellung `multiplayer_owner_guard` ist standardmäßig aus. Sie behandelt den geprüften Fall, in dem PFLobbyGetOwner Erfolg mit Nullzeiger zurückgibt. Der Fix überspringt ausschließlich die Owner-Aktualisierung vor dem Anlegen des temporären Owner-Strings und setzt die Verarbeitung im nativen Fehlerpfad fort. Die übrige Lobby-Verarbeitung verwendet den bisherigen Owner im Cache. So wird die Nullzeiger-Dereferenzierung vermieden. Die Host-Migration hat einen eigenen Vertrag. Acht native Vergleichsfälle mit SDK-Getter und Proxy-Verbraucher reproduzieren die Zugriffsverletzung und belegen den Fix. Konfiguration und kombinierte Installation der 33 Proxy-Hooks waren laut `owner-guard-ctest.log` erfolgreich. Der Test unter Steam steht noch aus. Die Diagnoseausgabe blieb unverändert.
