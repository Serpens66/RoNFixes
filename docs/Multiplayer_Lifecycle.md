[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Multiplayer object lifetime and error paths

This guide covers the June 2024 edition, Steam build `14787288`. The linked contracts, sources and test programs are part of the checkout. The switches below are off when not set; the shipped `RoNFixes.ini` enables them. Native code and build contracts are in each fix directory and in the [runtime integration](../src/fixes/multiplayer_fixes/plugin.cpp). The [architecture](Architecture.md#english) describes the shared byte checks, installation and rollback.

## Creation attempts and the Party client

A confirmed game-lobby clear releases the bridge's entity strings and weak client reservations through the cleared generation. Stop and destruction retire all remaining generations for that service. The [rollback controller](../src/fixes/multiplayer_creation_attempt/controller.cpp) keeps submitted SDK contexts separately. A late leave completion cannot clear a new lobby that reused the same handle. [Reuse and stress tests](../tests/thread_bound_tests.cpp)

`multiplayer_lifecycle` combines [Creation Attempt](../src/fixes/multiplayer_creation_attempt/), [Close Guard](../src/fixes/multiplayer_close_guard/) and [Create Failure Stop](../src/fixes/multiplayer_create_failure_stop/). `lifecycle_hooks_at` supplies the combined plan. It requires the matching `CrossplayProxy.dll` and PlayFab binary and the verified import/export path for `PFLobbyLeave`. The bootstrap prepares the hook plans and pins the proxy and SDK for the life of the process. The lifecycle manager binds itself to the game thread on the first native Create root call. [Runtime integration](../src/fixes/multiplayer_fixes/plugin.cpp).

- **Callback identity.** Native callback copies share an attempt generation. The registry tracks identity separately from callback association. Only a successful SDK return binds the handle and retains identifying data for a possible rollback. Native callback arguments, destructors and exceptions stay on their original invocation path. [Native fixtures](../tests/creation_callbacks_tests.cpp).
- **Rollback.** A stable context with copied entity ID and type belongs to the `RollbackController`. SDK acceptance and a matching `LeaveCompleted` are separate conditions. An immediate negative return, an exception with unknown acceptance status, and a duplicate completion each have their own path. The adapter verifies its currently bound attempt generation before every native access. If reentrant code revokes ownership, the adapter stops accessing the service object. Context addresses stay reserved while the SDK can still deliver events. Layer termination or timeout alone is insufficient to release them. [Rollback regression test](../tests/creation_controller_tests.cpp).
- **Stale Party completion.** A Close ticket shares a weak reservation of the client control block across all copies. Native reset, stop and destructor boundaries invalidate the relevant tickets. A known ticket enters the original completion only for a current request that has not already run. Unknown callbacks follow the original path. Preserve the three check points in the original function body when porting because player notifications can change the client during the call. [Client and Close adapter](../src/fixes/multiplayer_close_guard).
- **Failed Party Create.** `multiplayer_create_failure_stop` is part of the same bundle. After the error text is handled and freed, execution resumes in the original parameter epilogue. The creation observer notifies rollback of the failed Party call once the caller reaches the original error handling. [Create error adapter](../src/fixes/multiplayer_create_failure_stop).

Read `bundle.cpp`, the observer, registry and pin components, and `multiplayer_fixes/plugin.cpp` together when porting. Lobby Admission also uses `ClearLobbyData` at proxy RVA `0x372F0` and the event read site at `0x315D0`. `ResetNetworkObject`, Stop and the shared callback Delete have observers for rejoin. The registered observers must remain valid until all hooks have been removed. Install a single combined plan for a shared RVA.

## Dispatcher, rejected requests and event batches

| Switch | Intervention and ownership | Local test targets |
| --- | --- | --- |
| `multiplayer_callback_lifetime` | On both dispatch paths, after a received context has been successfully removed from the registry, the hook cleans it up only if the callback throws. Run the native variant destructor first, then free the 56-byte block with the native allocator. The original exception propagates. The original caller owns cleanup after a normal return. [Code](../src/fixes/multiplayer_callback_lifetime/module.cpp) | `multiplayer_callback_lifetime`, `multiplayer_callback_update` |
| `multiplayer_rejected_update`, `multiplayer_rejected_create`, `multiplayer_rejected_leave`, `multiplayer_rejected_join`, `multiplayer_rejected_lock`, `multiplayer_rejected_kick`, `multiplayer_rejected_clear_self`, `multiplayer_rejected_find` | One native `popCallback` call per immediate failure path. If it removes a context, destroy and free that context before the original error delivery. The caller retains its own C++ unwind and flag or notification path. [Sources](../src/fixes/multiplayer_callback_lifetime/) · [Rejection tests](../tests) | `multiplayer_*_rejection`, `multiplayer_*_rejection_unwind`, observer tests |
| `multiplayer_event_batch` | After a successful `StartProcessingStateChanges`, copies the valid event pointers into its own list. Nested starts may reuse the same native output list. On an exception, passes the open batch to Finish exactly once. If Finish fails or throws, logs that failure and propagates the original exception. [Code](../src/fixes/multiplayer_event_batch/module.cpp) | `multiplayer_callback_update`, `multiplayer_lifecycle_bundle` |
| `multiplayer_context_retention` | The timeout path runs the visit and variant destructor as usual. It skips only the final `delete`, so the 56-byte block cannot be reused for a new request before process exit. This costs 56 bytes plus allocator overhead per timeout reached. [Context ownership and tests](#dispatcher-rejected-requests-and-event-batches) | `multiplayer_dispatcher_lifetime` |

`multiplayer_event_batch` requires `multiplayer_callback_lifetime`. When update completion handling is also active, `composed_hooks_at` takes the original trampoline recipient of the update pump hook. The batch scope then surrounds that same call. If an exception occurs, the normal observer completion does not run. The combination installs exactly one update pump hook.

## Targeted error paths and handle allocation

| Switch | Porting contract | Test |
| --- | --- | --- |
| `multiplayer_create_error` | Only a negative result from a fully completed modal dialog (`state == 4`) takes the existing localized error dialog. If diagnostics are active at the site, their observer runs before the continuation changes. [Source](../src/fixes/multiplayer_create_error/module.cpp) | `multiplayer_create_error_dialog` |
| `multiplayer_session_failure` | After native Party cleanup, changes only `Starting` to `Stopped`. Finished and successful sessions, and the PF handle reserved for retries, retain their original state. [Source](../src/fixes/multiplayer_session_failure/module.cpp) | `multiplayer_session_failure` |
| `multiplayer_join_failure` | A failed Party join jumps to the original epilogue after the original error handling and destructors. `contract.hpp` records the full function body and the PE relocations to account for. [Sources](../src/fixes/multiplayer_join_failure/) | `multiplayer_join_failure` |
| `multiplayer_owner_guard` | A successful SDK call with a null owner output pointer takes the existing no-refresh path before constructing a temporary string. Host roles are their own bundle. [Source](../src/fixes/multiplayer_owner_guard/module.cpp) | `multiplayer_owner_guard` |
| `multiplayer_handle_uniqueness` | The guard and five producer wrappers are installed together in the identity-verified PlayFab DLL. The guard checks under the native lock before publication. A retry requires a matching rejection from that guard for the same manager and direct call site. There are at most 64 total attempts, each after original cleanup. An identical HRESULT alone is insufficient. [Handle tests](../tests/lobby_handle_generator_tests.cpp) | `multiplayer_lobby_handle_generator`, `multiplayer_lifecycle_bundle`, [two-PC lobby](Multiplayer_Test_Evidence.md#two-windows-pcs-in-one-lobby) |

Run these tests from `RoNFixes` after the documented Win32 build. Some tests load a local image of the verified binary or execute verified fragments of original code. Depending on the test, SDK or UI calls are replaced.

```powershell
ctest --preset windows-x86 --parallel 1 -R 'multiplayer_(creation_|create_failure_|create_error_dialog|callback_|.*_rejection|dispatcher_lifetime|join_failure|session_failure|owner_guard|lobby_handle_generator|lifecycle_bundle)'
```

For live multiplayer, refer to the package, enabled switches, game build and conditions of each [in-game test](Fix_Catalog.md#in-game-evidence). Original-code fixture tests and successful bootstrap checks cover their stated paths. A complete map startup requires a separate test.

---

<a name="deutsch"></a>

# Multiplayer-Lebensdauer und Fehlerpfade

Geltungsbereich ist EE Juni 2024, Steam-Build `14787288`. Die verlinkten Verträge, Quellen und Testprogramme befinden sich im Checkout. Die folgenden Schalter sind ohne Eintrag aus; die mitgelieferte `RoNFixes.ini` schaltet sie ein. Der native Code und die Build-Verträge befinden sich im jeweiligen Fixordner und in der [Runtime-Zusammensetzung](../src/fixes/multiplayer_fixes/plugin.cpp). Die [Architektur](Architecture.md) beschreibt die gemeinsame Byteprüfung, Installation und Rücknahme.

## Erstellungsversuch und Party-Client

Nach dem bestätigten Leeren der Spiellobby gibt die Bridge die Identitätsdaten und schwachen Client-Referenzen bis zur betroffenen Generation frei. Beim Sitzungsende oder der Zerstörung des Dienstes folgen dessen übrige Generationen. Der [Rollback-Controller](../src/fixes/multiplayer_creation_attempt/controller.cpp) behält eingereichte SDK-Kontexte separat. Ein verspäteter Abschluss des Austritts kann eine neue Lobby mit demselben Handle nicht erneut leeren. [Belastungstest](../tests/thread_bound_tests.cpp)

`multiplayer_lifecycle` besteht aus [Creation Attempt](../src/fixes/multiplayer_creation_attempt/), [Close Guard](../src/fixes/multiplayer_close_guard/) und [Create Failure Stop](../src/fixes/multiplayer_create_failure_stop/). `lifecycle_hooks_at` liefert den gemeinsamen Satz. Voraussetzung sind das passende `CrossplayProxy.dll`- und PlayFab-Binärabbild und der bestätigte Import-/Exportpfad für `PFLobbyLeave`. Der Bootstrap richtet die Hook-Pläne ein und bindet Proxy und SDK an die Prozesslebensdauer. Die Lebensdauerverwaltung bindet sich anschließend beim ersten nativen Create-Root an den Spielthread. [Runtime-Einbindung](../src/fixes/multiplayer_fixes/plugin.cpp).

- **Callback-Identität.** Native Callback-Kopien teilen eine Versuchsgeneration. Die Registry hält Identität und Callback-Zuordnung getrennt. Erst die erfolgreiche SDK-Rückgabe bindet den Handle und übernimmt die Identitätsdaten für einen möglichen Rollback. Die nativen Callback-Argumente, Destruktoren und Ausnahmen bleiben in ihrem ursprünglichen Aufrufpfad. [Native Fixtures](../tests/creation_callbacks_tests.cpp).
- **Rollback.** Ein eigener stabiler Kontext mit kopierter Entity-ID und kopiertem Entity-Typ gehört dem `RollbackController`. SDK-Annahme und ein passendes `LeaveCompleted` sind getrennte Bedingungen. Ein negativer unmittelbarer Return, eine Ausnahme mit unbekanntem Annahmezustand und ein doppelter Abschluss besitzen getrennte Pfade. Vor jedem nativen Zugriff prüft der Adapter seine aktuell gebundene Versuchsgeneration. Nach reentrantem Rückzug der Besitzberechtigung folgt kein weiterer Zugriff auf das Serviceobjekt. Die Kontextadressen bleiben reserviert, solange das SDK Ereignisse liefern kann. Ein beendeter Layer oder ein Timeout allein erlaubt keine Freigabe. [Rollback-Regression](../tests/creation_controller_tests.cpp).
- **Veralteter Party-Abschluss.** Ein Close-Ticket teilt eine schwache Reservierung des Client-Kontrollblocks über alle Kopien. Die nativen Reset-, Stopp- und Destruktorgrenzen entwerten zugehörige Tickets. Bei einem bekannten Ticket wird der ursprüngliche Abschluss nur für einen aktuellen, noch nicht ausgeführten Auftrag betreten. Unbekannte Callbacks folgen dem Originalpfad. Die drei Prüfpunkte im Originalkörper sind auch beim Übernehmen nötig. Spielermeldungen können während des Aufrufs den Client wechseln. [Client-/Close-Adapter](../src/fixes/multiplayer_close_guard).
- **Fehlgeschlagener Party-Create.** `multiplayer_create_failure_stop` ist Teil desselben Bündels. Es setzt nach Fehlertext und dessen Freigabe am ursprünglichen Parameter-Epilog fort. Der Erstellungs-Observer meldet den fehlgeschlagenen Party-Aufruf an den Rollback, nachdem der Aufrufer die ursprüngliche Behandlung erreicht hat. [Create-Fehleradapter](../src/fixes/multiplayer_create_failure_stop).

Für die Übernahme `bundle.cpp`, die Observer-/Registry- und Pin-Komponenten sowie `multiplayer_fixes/plugin.cpp` zusammen lesen. `ClearLobbyData` bei Proxy-RVA `0x372F0` und der Ereignislesepunkt `0x315D0` werden auch von Lobby Admission verwendet. `ResetNetworkObject`, Stopp und gemeinsamer Callback-Delete haben Beobachter für Rejoin. Die registrierten Beobachter müssen bis zur Rücknahme aller Hooks gültig bleiben. Ein einzelner zusätzlicher Hook an einer gemeinsam besetzten RVA würde den kombinierten Plan verletzen.

## Dispatcher, abgelehnte Anfragen und Ereignissätze

| Schalter | Eingriff und Besitz | Lokale Prüfziele |
| --- | --- | --- |
| `multiplayer_callback_lifetime` | Nach dem erfolgreichen Austragen eines empfangenen Kontexts räumt der Hook auf beiden Dispatch-Pfaden nur dann auf, wenn der Callback wirft. Erst den nativen Variant-Destruktor ausführen, dann den 56-Byte-Block mit dem nativen Allocator freigeben. Die ursprüngliche Ausnahme wird weitergegeben. Der Originalaufrufer besitzt die Freigabe nach normaler Rückkehr. [Code](../src/fixes/multiplayer_callback_lifetime/module.cpp) | `multiplayer_callback_lifetime`, `multiplayer_callback_update` |
| `multiplayer_rejected_update`, `multiplayer_rejected_create`, `multiplayer_rejected_leave`, `multiplayer_rejected_join`, `multiplayer_rejected_lock`, `multiplayer_rejected_kick`, `multiplayer_rejected_clear_self`, `multiplayer_rejected_find` | Je ein nativer Aufruf von `popCallback` im sofortigen Fehlerpfad. Ist ein ausgetragener Kontext vorhanden, wird er vor der ursprünglichen Fehlerweitergabe zerstört und freigegeben. Der Aufrufer behält sein eigenes C++-Unwind und seinen jeweiligen Flag-/Benachrichtigungspfad. [Quellen](../src/fixes/multiplayer_callback_lifetime/) · [Rejection-Tests](../tests) | `multiplayer_*_rejection`, `multiplayer_*_rejection_unwind`, Beobachtertests |
| `multiplayer_event_batch` | Übernimmt nach erfolgreichem `StartProcessingStateChanges` die gültigen Ereigniszeiger in eine eigene Liste. Verschachtelte Starts dürfen dieselbe native Ausgabeliste wiederverwenden. Bei Ausnahmen wird der offene Satz genau einmal an Finish übergeben. Schlägt Finish fehl oder wirft selbst, wird dies protokolliert und die ursprüngliche Ausnahme weitergegeben. [Code](../src/fixes/multiplayer_event_batch/module.cpp) | `multiplayer_callback_update`, `multiplayer_lifecycle_bundle` |
| `multiplayer_context_retention` | Der Timeoutpfad führt Besuch und Variant-Destruktor normal aus. Nur der letzte `delete` wird übersprungen, damit die Adresse des 56-Byte-Blocks bis Prozessende keinem neuen Auftrag zugewiesen wird. Dies kostet pro erreichtem Timeout 56 Bytes plus Allocator-Verwaltung. [Kontextbesitz und Tests](Multiplayer_Lifecycle.md#dispatcher-abgelehnte-anfragen-und-ereignissätze) | `multiplayer_dispatcher_lifetime` |

`multiplayer_event_batch` setzt `multiplayer_callback_lifetime` voraus. Bei gleichzeitiger Update-Abschlussbehandlung übernimmt `composed_hooks_at` den Originaltrampolin-Empfänger des Update-Pumpen-Hooks. Die Batch-Klammer liegt dadurch um denselben Aufruf. Bei einer Ausnahme entfällt der normale Observer-Abschluss. Für die Kombination wird genau ein Update-Pumpen-Hook installiert.

## Schmale Fehlerpfade und Handle-Vergabe

| Schalter | Vertrag für die Übernahme | Prüfung |
| --- | --- | --- |
| `multiplayer_create_error` | Nur das negative Ergebnis eines vollständig abgeschlossenen Modaldialogs (`state == 4`) springt zum vorhandenen lokalisierten Fehlerdialog. Ist die Diagnose an derselben Stelle aktiv, läuft ihr Observer vor der Fortsetzungsänderung. [Quellcode](../src/fixes/multiplayer_create_error/module.cpp) | `multiplayer_create_error_dialog` |
| `multiplayer_session_failure` | Nach der nativen Party-Bereinigung wird nur `Starting` auf `Stopped` gesetzt. Bereits beendete oder erfolgreiche Sitzungen und der für Wiederholungen vorgesehene PF-Handle bleiben im Originalzustand. [Quellcode](../src/fixes/multiplayer_session_failure/module.cpp) | `multiplayer_session_failure` |
| `multiplayer_join_failure` | Der negative Party-Join springt nach der originalen Fehlerbehandlung und deren Destruktoren zum Originalepilog. `contract.hpp` hält den gesamten Funktionskörper samt zu berücksichtigenden PE-Relokationen fest. [Quellen](../src/fixes/multiplayer_join_failure/) | `multiplayer_join_failure` |
| `multiplayer_owner_guard` | Ein erfolgreicher SDK-Aufruf mit leerem Owner-Ausgabezeiger nimmt den vorhandenen Pfad ohne Refresh, bevor ein temporärer String konstruiert wird. Die Hostrollen bestehen in einem eigenen Bündel. [Quellcode](../src/fixes/multiplayer_owner_guard/module.cpp) | `multiplayer_owner_guard` |
| `multiplayer_handle_uniqueness` | Guard und fünf Producer-Wrapper werden gemeinsam im identitätsgeprüften PlayFab-DLL installiert. Der Guard prüft unter der nativen Sperre vor der Veröffentlichung. Nur eine passende Ablehnung dieser Sperre mit demselben Manager und direkter Aufrufstelle erlaubt einen Neuversuch. Höchstens 64 Versuche insgesamt, jeweils erst nach dem ursprünglichen Aufräumen. Das übereinstimmende HRESULT allein genügt nicht. [Handle-Tests](../tests/lobby_handle_generator_tests.cpp) | `multiplayer_lobby_handle_generator`, `multiplayer_lifecycle_bundle`, [Zwei-PC-Lobby](Multiplayer_Test_Evidence.md#zwei-windows-pcs-bis-zur-lobby) |

Testaufruf aus `RoNFixes` nach dem dokumentierten Win32-Build. Einzelne Tests laden ein lokales Testabbild der geprüften Binärdatei oder führen gesicherte Originalfragmente aus; SDK- oder UI-Aufrufe werden dabei je nach Test ersetzt.

```powershell
ctest --preset windows-x86 --parallel 1 -R 'multiplayer_(creation_|create_failure_|create_error_dialog|callback_|.*_rejection|dispatcher_lifetime|join_failure|session_failure|owner_guard|lobby_handle_generator|lifecycle_bundle)'
```

Für reale Mehrspielerabläufe sind Paket, aktive Schalter, Spielbuild und Testbedingungen des jeweiligen [Laufzeitnachweises](Fix_Catalog.md#laufzeitnachweise) maßgeblich. Der Test eines Originalfragments oder ein erfolgreicher Bootstrap belegt keinen vollständigen Kartenstart.
