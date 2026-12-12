[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# RoNFixes catalog for modders

The catalog covers the fixes for EE June 2024, Steam build `14787288`. Source and test links refer to a complete source checkout. In-game tests require a local Steam installation of the matching build.

## Select and port a fix

1. Find the setting and source directory below. The [shipped INI](../config/RoNFixes.ini) enables `setupwin_save_load`, `multiplayer_tick_wrap`, `farther_zoom`, `local_mod_startup`, and `local_mod_scripts`, plus the launcher restart adapter. When a setting is omitted, the [feature catalog](../src/core/features.hpp) defaults `setupwin_save_load`, `multiplayer_tick_wrap`, `farther_zoom`, and `game_restart` to enabled. The three [map input fixes](Map_Input.md) are enabled both in the shipped INI and when omitted. Other omitted settings default to off.
2. Start with a copy of [AllesAus.ini](../config/AllesAus.ini) to test an individual fix. Enable the fix and its required settings in that copy, then pass the file with `--config` to the [launcher](../README.md#start-on-windows). For network fixes, check the shared hook sites below.
3. Before porting a fix, read its contract and hooking requirements together. The contract covers module path, hash, PE32, CodeView GUID and age, RVA and complete instruction bytes, registers and stack, ownership, lifetime, and cleanup paths. Audit the contract against the original binary for each target build. The [extension contract](Architecture.md#english) describes shared installation and rollback.
4. Record the game build, settings, and execution path with test results. CTest and isolated tests against a local binary image verify their specific cases. The [runtime reports](#in-game-evidence) document the game flows observed separately.

## Game, mods, and launcher

| Setting or component | Source directory | Behavior and evidence |
| --- | --- | --- |
| `mod_observation` | [mod_observation](../src/fixes/mod_observation/) | Optional local observation of game dispatch, verified native file operations, saves and replays. [Event contract](Mod_Observation.md) |
| `graphics_device_diagnostics` | [graphics_device_diagnostics](../src/fixes/graphics_device_diagnostics/) | Optional capture of the first observed Direct3D device loss. [Capture and hook contract](Graphics_Device_Diagnostics.md) |
| `setupwin_save_load` | [setupwin_save_load](../src/fixes/setupwin_save_load/) | Defers the mod switch until after participant validation when loading a multiplayer save. Three instrumented rejection paths across two processes. [Contract](SetupWin_Fix_Contract.md#english) |
| `farther_zoom` | [farther_zoom](../src/fixes/farther_zoom/) | Enables the farther camera step. Covered by `farther_zoom_native` and a local game test. [Camera zoom](Game_Build_And_Local_Mods.md#camera-zoom) |
| `terrain_vertex_growth` | [terrain_vertex_growth](../src/fixes/terrain_vertex_growth/) | Optional terrain buffer allocation recovery, preserved partial progress and delayed retry. Defaults off. [Contract and deterministic tests](../src/fixes/terrain_vertex_growth/README.md) |
| `local_mod_startup` | [local_mod_startup](../src/fixes/local_mod_startup/) | Reads the saved state of local packages before the first menu assets load. [Startup contract](Game_Build_And_Local_Mods.md#mod-status-at-startup) |
| `additive_mods` | [additive_mods](../src/fixes/additive_mods/) | Optional Solo rule fragments, combinations and formatted Workshop details. [Package format](Additive_Mods.md#english) |
| `local_mod_scripts` | [local_mod_scripts](../src/fixes/local_mod_scripts/) | Supplies the exact local path for the selected standalone solo BHS script. [BHS contract](Game_Build_And_Local_Mods.md#separate-solo-script-selection) |
| `bark_trireme_damage` | [bark_trireme_damage](../src/fixes/bark_trireme_damage/) | Preserves the age of both vanilla ships in the damage matrix during the early reload. [Game test and matrix](../src/fixes/bark_trireme_damage/README.md#verification) |
| `object_mask_damage` | [object_mask_damage](../src/fixes/object_mask_damage/) | Restores the `balance.xml` keys for class multipliers. [Game test and matrix](../src/fixes/object_mask_damage/README.md#verification) |
| `game_restart` | [game_restart](../src/fixes/game_restart/) | Uses launcher-provided shared memory for “Reload Assets”. The launcher starts the successor through the same bootstrap after native cleanup. With the setting off, the game handles the restart itself and the successor runs without RoNFixes. The exit code alone is insufficient to trigger a managed restart. [Restart contract](Game_Build_And_Local_Mods.md#reload-assets-and-the-successor-process) |
| `build_shift_click`, `build_right_click_cancel`, `scale_click_drag_distance` | [input](../src/fixes/input/) | Preserves Shift building clicks and right-button cancellation. Scales the map click/drag thresholds. [Native contract](Map_Input.md) |

## Multiplayer contracts for porting

- [Lobby sessions, Ready, start, and rejoin](Multiplayer_Sessions.md#english)
- [Lifetime of create and leave operations, dispatcher contexts, and SDK events](Multiplayer_Lifecycle.md#english)
- [Roster, endpoints, and timeout candidates](Multiplayer_Roster.md#english)
- [Text transport, search, invitations, and diagnostics](Multiplayer_Codec_Search.md#english)

## Multiplayer lobbies and connection state

| Setting | Source directory | Purpose |
| --- | --- | --- |
| `multiplayer_apply` | [multiplayer_apply](../src/fixes/multiplayer_apply/) | Keeps Apply available while at least one change flag is set. [Hook contract](Multiplayer_Apply_Fix.md#english) |
| `multiplayer_lobby_initialization` | [multiplayer_lobby_initialization](../src/fixes/multiplayer_lobby_initialization/) | Initializes the update byte on lobby object construction. |
| `multiplayer_start_attempt` | [multiplayer_start_attempt](../src/fixes/multiplayer_start_attempt/) | Binds start and cancel completions to the corresponding lobby attempt and its SetupWin. |
| `multiplayer_connection_deadline` | [multiplayer_connection_deadline](../src/fixes/multiplayer_connection_deadline/) | Keeps the connection deadline and cancel state consistent when leaving the modal path. |
| `multiplayer_ready_slot_guard` | [multiplayer_ready_slot_guard](../src/fixes/multiplayer_ready_slot_guard/) | Rejects Ready without a local roster slot. |
| `multiplayer_lock_order` | [multiplayer_lock_order](../src/fixes/multiplayer_lock_order/) | Sends lock requests through the native queue even if the cached value already matches. |
| `multiplayer_lifecycle` | [multiplayer_creation_attempt](../src/fixes/multiplayer_creation_attempt/), [multiplayer_close_guard](../src/fixes/multiplayer_close_guard/), [multiplayer_create_failure_stop](../src/fixes/multiplayer_create_failure_stop/) | Shared bundle for creation-attempt lifetime and rollback, and for assigning close events to the right attempt. |
| `multiplayer_create_error` | [multiplayer_create_error](../src/fixes/multiplayer_create_error/) | Uses the native error dialog when a failed lobby creation completes. |
| `multiplayer_session_failure` | [multiplayer_session_failure](../src/fixes/multiplayer_session_failure/) | Clears the Starting state after native cleanup of a failed Party session setup. |
| `multiplayer_join_failure` | [multiplayer_join_failure](../src/fixes/multiplayer_join_failure/) | Stops a failed Party join after error handling. |
| `multiplayer_rejoin_guard` | [multiplayer_rejoin_guard](../src/fixes/multiplayer_rejoin_guard/) | Binds rejoin retries, completions, and cached packets to their connection. |
| `multiplayer_owner_guard` | [multiplayer_owner_guard](../src/fixes/multiplayer_owner_guard/) | Guards the native owner refresh when an SDK call succeeds with a null pointer. |
| `multiplayer_update_completion` | [multiplayer_update_completion](../src/fixes/multiplayer_update_completion/) | Waits for the local cache to publish an update after the SDK signals completion. |
| `multiplayer_lobby_admission` | [multiplayer_lobby_admission](../src/fixes/multiplayer_lobby_admission/) | Coordinates rollback and error states when lobby admission fails. |
| `multiplayer_handle_uniqueness` | [multiplayer_handle_uniqueness](../src/fixes/multiplayer_handle_uniqueness/) | Prevents publishing duplicate active SDK lobby handles. [Two-PC lobby](Multiplayer_Test_Evidence.md#two-windows-pcs-in-one-lobby) |
| `multiplayer_member_batch` | [multiplayer_member_batch](../src/fixes/multiplayer_member_batch/) | Processes every member in a lobby update batch. [Contract](Multiplayer_Member_Batch_Fix.md#english) |
| `multiplayer_member_removed` | [multiplayer_member_removed](../src/fixes/multiplayer_member_removed/) | Compares the contents of entity ID and entity type for removed members. |
| `multiplayer_saved_transition` | [multiplayer_saved_transition](../src/fixes/multiplayer_saved_transition/) | Uses the updated lobby host role when resetting members during a saved-game transition. |
| `multiplayer_endpoint_identity` | [multiplayer_endpoint_identity](../src/fixes/multiplayer_endpoint_identity/) | Preserves the new Party endpoint when stale cleanup arrives. |
| `multiplayer_diagnostics` | [multiplayer_diagnostics](../src/fixes/multiplayer_diagnostics/) | Logs lobby setup, errors, and departure. [Diagnostics contract](Multiplayer_Diagnostics.md#english) |
| `multiplayer_fingerprint` | [multiplayer_fingerprint](../src/fixes/multiplayer_fingerprint/) | Exchanges declared mod fingerprints via PlayFab. Checks Quickmatch, countdown, and the common entry into a new network game. [Profile and snapshot](Mod_Packages.md#exchange-fingerprints-in-a-multiplayer-lobby) |

## Network layer, callbacks, and messages

| Setting | Source directory | Purpose |
| --- | --- | --- |
| `multiplayer_capacity` | [multiplayer_capacity](../src/fixes/multiplayer_capacity/) | Blocks player allocation once all eight slots are occupied. |
| `multiplayer_departure_identity` | [multiplayer_departure_identity](../src/fixes/multiplayer_departure_identity/) | Assigns received departures by sender identity, which stays stable as roster indices change. |
| `multiplayer_timeout_identity` | [multiplayer_timeout_identity](../src/fixes/multiplayer_timeout_identity/) | Preserves timeout candidate identities while multiple entries are removed. |
| `multiplayer_tick_wrap` | [multiplayer_tick_wrap](../src/fixes/multiplayer_tick_wrap/) | Makes heartbeat and timeout comparisons safe across counter wraparound. [NetLib hook](../src/fixes/multiplayer_tick_wrap/module.cpp) |
| `multiplayer_cache_replay` | [multiplayer_cache_replay](../src/fixes/multiplayer_cache_replay/) | Replays a complete member list received early when it is still relevant. |
| `multiplayer_cache_session_reset` | [multiplayer_cache_session_reset](../src/fixes/multiplayer_cache_session_reset/) | Discards the cached list after a successful native disconnect. |
| `multiplayer_host_roles` | [multiplayer_host_roles](../src/fixes/multiplayer_host_roles/) | Aligns native host roles with owner publication and checks whether a joining guest already owns the lobby. [Two-PC lobby](Multiplayer_Test_Evidence.md#two-windows-pcs-in-one-lobby) |
| `multiplayer_join_lifetime` | [multiplayer_join_lifetime](../src/fixes/multiplayer_join_lifetime/) | Releases the unpublished player if copying the identity fails. |
| `multiplayer_log_capacity` | [multiplayer_log_capacity](../src/fixes/multiplayer_log_capacity/) | Bounds native NetLib log output and preserves the null terminator. |
| `multiplayer_pump_counter` | [multiplayer_pump_counter](../src/fixes/multiplayer_pump_counter/) | Restores the game update pump's call depth during exception unwinding. |
| `multiplayer_context_retention` | [multiplayer_context_retention](../src/fixes/multiplayer_context_retention/) | Reserves expired context addresses after timeouts until process exit. [Context ownership and tests](Multiplayer_Lifecycle.md#dispatcher-rejected-requests-and-event-batches) |
| `multiplayer_callback_lifetime` | [multiplayer_callback_lifetime](../src/fixes/multiplayer_callback_lifetime/) | Releases detached callback contexts on exceptions. |
| `multiplayer_event_batch` | [multiplayer_event_batch](../src/fixes/multiplayer_event_batch/) | Ensures acquired SDK events are completed during exception unwinding. |
| `multiplayer_rejected_update`, `multiplayer_rejected_create`, `multiplayer_rejected_leave`, `multiplayer_rejected_join`, `multiplayer_rejected_lock`, `multiplayer_rejected_kick`, `multiplayer_rejected_clear_self`, `multiplayer_rejected_find` | [multiplayer_callback_lifetime](../src/fixes/multiplayer_callback_lifetime/) | Separate ownership fixes for SDK requests rejected synchronously. Each option has its own hook site and return contract. |
| `multiplayer_search_failure` | [multiplayer_search_failure](../src/fixes/multiplayer_search_failure/) | Keeps failed search responses out of the native success path. |
| `multiplayer_search_recovery` | [multiplayer_search_recovery](../src/fixes/multiplayer_search_recovery/) | Preserves the prior list when search conversion or allocation fails. |
| `multiplayer_invitation_intent` | [multiplayer_invitation_completion](../src/fixes/multiplayer_invitation_completion/) | Preserves a pending invitation while the local member cache is incomplete. [Invitation adapter](../src/fixes/multiplayer_invitation_completion/native_intent.cpp) |
| `multiplayer_name_slot` | [multiplayer_name_slot](../src/fixes/multiplayer_name_slot/) | Reserves an empty public name slot during serialization. |
| `multiplayer_mod_acquisition` | [Workshop game mod acquisition](../src/fixes/multiplayer_mod_acquisition/) | Rejects an unavailable or inactive requested Workshop game mod before local match preparation continues. |
| `multiplayer_mod_description` | [multiplayer_mod_description](../src/fixes/multiplayer_mod_description/) | Uses the correct receive capacity and routes private mod and scenario descriptions to the appropriate consumer. |
| `multiplayer_text_transport` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Shared send and receive adapters for marked lobby messages. Every peer in a marked game needs a compatible implementation. |
| `multiplayer_create_pre_submit` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Separate entry point for the native create writer before SDK submission. |
| `multiplayer_receiver_array` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Releases temporary receive arrays when decoding or applying attributes throws. |
| `multiplayer_receiver_cache_move` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Moves fully decoded temporary maps into the cache and includes array cleanup. |
| `multiplayer_reserved_sentinel` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Preserves reserved end positions and the native end-of-packet marker. |

## Dependencies and shared hook sites

The table omits the shared `multiplayer_` prefix from setting names. [INI validation](../src/core/config.cpp) · [Multiplayer plugin composition](../src/fixes/multiplayer_fixes/plugin.cpp).

| Setting | Required settings |
| --- | --- |
| `cache_session_reset` | `cache_replay` |
| `connection_deadline`, `lock_order` | Each requires `start_attempt` |
| `event_batch` | `callback_lifetime` |
| `search_recovery` | `event_batch`, which also requires `callback_lifetime` |
| `rejoin_guard`, `update_completion` | Each requires `lifecycle` |
| `lobby_admission` | `lifecycle`, `callback_lifetime`, `event_batch`, `update_completion` |
| `text_transport` | `lobby_admission`, `update_completion`, `lifecycle`, `callback_lifetime`, `event_batch`, `search_recovery`, `rejected_create`, `rejected_update` |

- `connection_deadline` includes the Ready slot check. `search_recovery` also handles the failure exit provided by `search_failure`. `text_transport` owns the create entry point along with the shared receive hooks for array cleanup and moving maps into the cache.
- `event_batch` and `update_completion` share an update entry point. `lobby_admission` composes its return hook with other join fixes. `multiplayer_diagnostics` and `multiplayer_create_error` can share a branch that handles create results. Preserve the call order and ownership transfers from the [multiplayer plugin](../src/fixes/multiplayer_fixes/plugin.cpp) when porting one of these bundles.
- The callback and codec directories also contain helpers and native test candidates. Check whether a feature is registered before relying on a source file at runtime. The [status API](Architecture.md#feature-status-api-v1) reports the installed feature, including behavior supplied by a bundle.

## In-game evidence

- [Observed Windows lobby flows on two PCs, bootstrap, and member fixtures](Multiplayer_Test_Evidence.md#english).
- [Mod status, Reload Assets, solo BHS, and camera zoom on Windows](Game_Build_And_Local_Mods.md#english).
- [Test profiles and limits, including the Proton wrapper](Validation.md#english).

---

<a name="deutsch"></a>

# RoNFixes für Modder

Dieses Verzeichnis verweist aus einem vollständigen Quellcheckout auf die Fixes für EE Juni 2024, Steam-Build `14787288`. Die Links zum Quellcode und zu den Tests beziehen sich auf diesen Checkout. Für einen Spieltest ist die lokale Steam-Installation des passenden Builds erforderlich.

## Einen Fix auswählen und übernehmen

1. Den Schalter und den Quellordner unten suchen. Die [ausgelieferte INI](../config/RoNFixes.ini) aktiviert `setupwin_save_load`, `multiplayer_tick_wrap`, `farther_zoom`, `local_mod_startup` und `local_mod_scripts` sowie den Neustartadapter. Bei fehlenden Einträgen aktiviert der [Modulkatalog](../src/core/features.hpp) `setupwin_save_load`, `multiplayer_tick_wrap`, `farther_zoom` und `game_restart`. Die drei [Eingabefixes](Map_Input.md) sind in der ausgelieferten INI und bei fehlendem Eintrag aktiv. Alle anderen fehlenden Optionen gelten als aus.
2. Für einen einzelnen Fix eine Kopie von [AllesAus.ini](../config/AllesAus.ini) verwenden. Darin den Fix und seine Voraussetzungen aktivieren und die Datei mit `--config` an den [Launcher](../README.md#windows-starten) übergeben. Bei Netzwerkfixes zusätzlich die unten genannten gemeinsamen Hook-Stellen prüfen.
3. Für eine Portierung den zugehörigen Vertrag und die Hook-Anforderungen aus dem Quellordner zusammen lesen. Modulpfad, Hash, PE32, CodeView-GUID und Age, RVA und vollständige Instruktionsbytes, Register/Stapel, Objektbesitz, Lebensdauer und Aufräumzweige gehören zum Vertrag. Für einen anderen Build den Vertrag erneut am Original prüfen. Der [Erweiterungsvertrag](Architecture.md) beschreibt die gemeinsame Installation und Rücknahme.
4. Ergebnisse mit Spielbuild, Schaltern und Aufrufpfad protokollieren. Ein CTest oder ein isolierter Test auf einem lokalen Binärabbild belegt seinen jeweiligen Fall. Die [Laufzeitberichte](#laufzeitnachweise) nennen die separat beobachteten Spielabläufe.

## Spiel, Mods und Launcher

| Schalter bzw. Komponente | Quellordner | Wirkung und Nachweis |
| --- | --- | --- |
| `graphics_device_diagnostics` | [graphics_device_diagnostics](../src/fixes/graphics_device_diagnostics/) | Optionale Erfassung des ersten beobachteten Direct3D-Geräteverlusts. [Bedienung und Hook-Vertrag](Graphics_Device_Diagnostics.md) |
| `setupwin_save_load` | [setupwin_save_load](../src/fixes/setupwin_save_load/) | Verschiebt den Modwechsel bis nach der Teilnehmerprüfung eines Multiplayer-Saves. Drei instrumentierte Ablehnungspfade in zwei Prozessen. [Vertrag](SetupWin_Fix_Contract.md) |
| `farther_zoom` | [farther_zoom](../src/fixes/farther_zoom/) | Gibt die weitere Kamerastufe frei. `farther_zoom_native` und lokaler Spieltest. [Kamerazoom](Game_Build_And_Local_Mods.md#kamerazoom) |
| `terrain_vertex_growth` | [terrain_vertex_growth](../src/fixes/terrain_vertex_growth/) | Optionale Behandlung fehlgeschlagener Terrain-Pufferzuweisungen mit erhaltenem Teilfortschritt und verzögerter Wiederholung. Standardmäßig aus. [Vertrag und Tests](../src/fixes/terrain_vertex_growth/README.md#deutsch) |
| `local_mod_startup` | [local_mod_startup](../src/fixes/local_mod_startup/) | Liest den gespeicherten Zustand lokaler Pakete vor den ersten Menüressourcen. [Startvertrag](Game_Build_And_Local_Mods.md#modstatus-beim-start) |
| `additive_mods` | [additive_mods](../src/fixes/additive_mods/) | Optionale Solo-Teilmods, Kombinationen und formatierte Workshop-Details. [Paketformat](Additive_Mods.md#deutsch) |
| `local_mod_scripts` | [local_mod_scripts](../src/fixes/local_mod_scripts/) | Übergibt den tatsächlich gewählten lokalen Pfad an die separate Solo-BHS-Auswahl. [BHS-Vertrag](Game_Build_And_Local_Mods.md#separates-solo-skript) |
| `bark_trireme_damage` | [bark_trireme_damage](../src/fixes/bark_trireme_damage/) | Behält beim frühen Nachladen das Alter der beiden Vanilla-Schiffe für die Matrixberechnung bei. [Spieltest und Matrix](../src/fixes/bark_trireme_damage/README.md#nachweis) |
| `object_mask_damage` | [object_mask_damage](../src/fixes/object_mask_damage/) | Stellt die Schlüssel für Klassenmultiplikatoren aus `balance.xml` wieder her. [Spieltest und Matrix](../src/fixes/object_mask_damage/README.md#nachweis) |
| `game_restart` | [game_restart](../src/fixes/game_restart/) | Verwendet die vom Launcher bereitgestellte gemeinsame Speicherzuordnung für „Reload Assets“. Der Launcher startet das Nachfolgespiel erst nach der nativen Bereinigung wieder unter demselben Bootstrap. Ist der Schalter aus, übernimmt das Spiel den Neustart selbst und der Folgeprozess läuft ohne RoNFixes. Der Exitcode allein signalisiert keinen verwalteten Neustart. [Neustartvertrag](Game_Build_And_Local_Mods.md#reload-assets-und-nachfolgeprozess) |
| `build_shift_click`, `build_right_click_cancel`, `scale_click_drag_distance` | [input](../src/fixes/input/) | Erhält Shift-Bauklicks und den Rechtsklick-Abbruch. Skaliert die Klick- und Ziehschwellen auf der Karte. [Nativer Vertrag](Map_Input.md) |

## Multiplayer-Verträge für die Übernahme

- [Lobby-Sitzungen, Ready, Start und Wiederbeitritt](Multiplayer_Sessions.md)
- [Lebensdauer von Create, Leave, Dispatcher-Kontexten und SDK-Ereignissen](Multiplayer_Lifecycle.md)
- [Mitgliederliste, Endpunkte und Timeout-Kandidaten](Multiplayer_Roster.md)
- [Texttransport, Suche, Einladungen und Diagnoseausgabe](Multiplayer_Codec_Search.md)

## Multiplayer-Lobby und Verbindungszustand

| Schalter | Quellordner | Aufgabe |
| --- | --- | --- |
| `multiplayer_apply` | [multiplayer_apply](../src/fixes/multiplayer_apply/) | Erhält Apply, solange mindestens ein Änderungsmarker gesetzt ist. [Hook-Vertrag](Multiplayer_Apply_Fix.md) |
| `multiplayer_lobby_initialization` | [multiplayer_lobby_initialization](../src/fixes/multiplayer_lobby_initialization/) | Initialisiert das Update-Byte beim Bau des Lobbyobjekts. |
| `multiplayer_start_attempt` | [multiplayer_start_attempt](../src/fixes/multiplayer_start_attempt/) | Bindet Start- und Abbruchabschlüsse an ihren Lobbyversuch und dessen SetupWin. |
| `multiplayer_connection_deadline` | [multiplayer_connection_deadline](../src/fixes/multiplayer_connection_deadline/) | Hält Verbindungsfrist und Abbruchzustand beim Wechsel aus dem Modalpfad konsistent. |
| `multiplayer_ready_slot_guard` | [multiplayer_ready_slot_guard](../src/fixes/multiplayer_ready_slot_guard/) | Lehnt Ready ohne lokalen Roster-Slot ab. |
| `multiplayer_lock_order` | [multiplayer_lock_order](../src/fixes/multiplayer_lock_order/) | Lässt Lock-Anforderungen trotz gleichem Cachewert durch die native Warteschlange laufen. |
| `multiplayer_lifecycle` | [multiplayer_creation_attempt](../src/fixes/multiplayer_creation_attempt/), [multiplayer_close_guard](../src/fixes/multiplayer_close_guard/), [multiplayer_create_failure_stop](../src/fixes/multiplayer_create_failure_stop/) | Gemeinsames Bündel für Lebensdauer und Rücknahme von Erstellungsversuchen sowie Zuordnung von Schließereignissen. |
| `multiplayer_create_error` | [multiplayer_create_error](../src/fixes/multiplayer_create_error/) | Verwendet den nativen Fehlerdialog für abgeschlossene fehlgeschlagene Lobby-Erstellungen. |
| `multiplayer_session_failure` | [multiplayer_session_failure](../src/fixes/multiplayer_session_failure/) | Beendet Starting nach der nativen Bereinigung einer fehlgeschlagenen Party-Einrichtung. |
| `multiplayer_join_failure` | [multiplayer_join_failure](../src/fixes/multiplayer_join_failure/) | Beendet den fehlgeschlagenen Party-Beitritt nach dessen Fehlerbehandlung. |
| `multiplayer_rejoin_guard` | [multiplayer_rejoin_guard](../src/fixes/multiplayer_rejoin_guard/) | Bindet Rejoin-Wiederholungen, Abschlüsse und gespeicherte Pakete an ihre Verbindung. |
| `multiplayer_owner_guard` | [multiplayer_owner_guard](../src/fixes/multiplayer_owner_guard/) | Schützt den nativen Owner-Refresh bei einem erfolgreichen SDK-Aufruf mit Nullzeiger. |
| `multiplayer_update_completion` | [multiplayer_update_completion](../src/fixes/multiplayer_update_completion/) | Wartet nach dem SDK-Abschluss einer Änderung auf ihre Veröffentlichung im lokalen Cache. |
| `multiplayer_lobby_admission` | [multiplayer_lobby_admission](../src/fixes/multiplayer_lobby_admission/) | Koordiniert Rücknahme und Fehlerzustände fehlgeschlagener Lobby-Aufnahmen. |
| `multiplayer_handle_uniqueness` | [multiplayer_handle_uniqueness](../src/fixes/multiplayer_handle_uniqueness/) | Verhindert doppelt veröffentlichte aktive SDK-Lobbyhandles. [Zwei-PC-Lobby](Multiplayer_Test_Evidence.md#zwei-windows-pcs-bis-zur-lobby) |
| `multiplayer_member_batch` | [multiplayer_member_batch](../src/fixes/multiplayer_member_batch/) | Verarbeitet alle Mitglieder aus einem Lobby-Update-Batch. [Vertrag](Multiplayer_Member_Batch_Fix.md) |
| `multiplayer_member_removed` | [multiplayer_member_removed](../src/fixes/multiplayer_member_removed/) | Vergleicht bei entfernten Mitgliedern Entity-ID und Entity-Typ nach Inhalt. |
| `multiplayer_saved_transition` | [multiplayer_saved_transition](../src/fixes/multiplayer_saved_transition/) | Verwendet beim Rücksetzen der Mitglieder für den Save-Übergang die aktualisierte Lobby-Hostrolle. |
| `multiplayer_endpoint_identity` | [multiplayer_endpoint_identity](../src/fixes/multiplayer_endpoint_identity/) | Erhält den neuen Party-Endpunkt beim Eintreffen einer veralteten Freigabe. |
| `multiplayer_diagnostics` | [multiplayer_diagnostics](../src/fixes/multiplayer_diagnostics/) | Protokolliert Aufbau, Fehler und Verlassen der Lobby. [Diagnosevertrag](Multiplayer_Diagnostics.md) |

## Netzschicht, Rückrufe und Nachrichten

| Schalter | Quellordner | Aufgabe |
| --- | --- | --- |
| `multiplayer_capacity` | [multiplayer_capacity](../src/fixes/multiplayer_capacity/) | Verhindert eine Spielerallokation jenseits der acht Plätze. |
| `multiplayer_departure_identity` | [multiplayer_departure_identity](../src/fixes/multiplayer_departure_identity/) | Ordnet empfangene Austritte über Absenderidentität statt Roster-Index zu. |
| `multiplayer_timeout_identity` | [multiplayer_timeout_identity](../src/fixes/multiplayer_timeout_identity/) | Identifiziert Timeout-Kandidaten stabil beim Entfernen mehrerer Einträge. |
| `multiplayer_tick_wrap` | [multiplayer_tick_wrap](../src/fixes/multiplayer_tick_wrap/) | Berechnet Heartbeat- und Timeout-Vergleiche überlaufverträglich. [NetLib-Hook](../src/fixes/multiplayer_tick_wrap/module.cpp) |
| `multiplayer_cache_replay` | [multiplayer_cache_replay](../src/fixes/multiplayer_cache_replay/) | Spielt einen früh erhaltenen, noch relevanten vollständigen Mitgliederlisten-Cache nach. |
| `multiplayer_cache_session_reset` | [multiplayer_cache_session_reset](../src/fixes/multiplayer_cache_session_reset/) | Verwirft den Listen-Cache mit dem erfolgreichen nativen Disconnect. |
| `multiplayer_host_roles` | [multiplayer_host_roles](../src/fixes/multiplayer_host_roles/) | Gleicht native Hostrollen und Owner-Veröffentlichung ab und prüft die Aufnahme eines Gasts, der bereits Owner ist. [Zwei-PC-Lobby](Multiplayer_Test_Evidence.md#zwei-windows-pcs-bis-zur-lobby) |
| `multiplayer_join_lifetime` | [multiplayer_join_lifetime](../src/fixes/multiplayer_join_lifetime/) | Gibt den noch unveröffentlichten Spieler frei, wenn das Kopieren der Identität fehlschlägt. |
| `multiplayer_log_capacity` | [multiplayer_log_capacity](../src/fixes/multiplayer_log_capacity/) | Begrenzt den nativen NetLib-Logtext mit erhaltener Nullterminierung. |
| `multiplayer_pump_counter` | [multiplayer_pump_counter](../src/fixes/multiplayer_pump_counter/) | Stellt die Aufruftiefe der Spiel-Updatepumpe beim Exception-Unwind wieder her. |
| `multiplayer_context_retention` | [multiplayer_context_retention](../src/fixes/multiplayer_context_retention/) | Reserviert freigegebene Kontextadressen nach Timeouts bis Prozessende. [Kontextbesitz und Tests](Multiplayer_Lifecycle.md#dispatcher-abgelehnte-anfragen-und-ereignissätze) |
| `multiplayer_callback_lifetime` | [multiplayer_callback_lifetime](../src/fixes/multiplayer_callback_lifetime/) | Gibt abgekoppelte Rückrufkontexte bei Exceptions frei. |
| `multiplayer_event_batch` | [multiplayer_event_batch](../src/fixes/multiplayer_event_batch/) | Sichert den Abschluss bereits übernommener SDK-Ereignisse beim Unwind. |
| `multiplayer_rejected_update`, `multiplayer_rejected_create`, `multiplayer_rejected_leave`, `multiplayer_rejected_join`, `multiplayer_rejected_lock`, `multiplayer_rejected_kick`, `multiplayer_rejected_clear_self`, `multiplayer_rejected_find` | [multiplayer_callback_lifetime](../src/fixes/multiplayer_callback_lifetime/) | Einzelne Besitzkorrekturen für synchron abgelehnte SDK-Anforderungen. Jede Option hat ihre eigene Hook-Stelle und ihren eigenen Rückgabevertrag. |
| `multiplayer_search_failure` | [multiplayer_search_failure](../src/fixes/multiplayer_search_failure/) | Hält fehlgeschlagene Suchantworten aus dem nativen Erfolgspfad heraus. |
| `multiplayer_search_recovery` | [multiplayer_search_recovery](../src/fixes/multiplayer_search_recovery/) | Behält die bisherige Liste bei Konvertierungs- oder Allokationsfehlern während der Suche. |
| `multiplayer_invitation_intent` | [multiplayer_invitation_completion](../src/fixes/multiplayer_invitation_completion/) | Behält eine ausstehende Einladung bei unvollständigem lokalen Mitgliedercache. [Einladungsadapter](../src/fixes/multiplayer_invitation_completion/native_intent.cpp) |
| `multiplayer_name_slot` | [multiplayer_name_slot](../src/fixes/multiplayer_name_slot/) | Reserviert bei der Serialisierung einen leeren öffentlichen Namensslot. |
| `multiplayer_mod_acquisition` | [Workshop-Spiele-Mod laden](../src/fixes/multiplayer_mod_acquisition/) | Bricht den lokalen Spielstart ab, wenn die ausgewählte Workshop-Spiele-Mod fehlt oder sich nicht aktivieren lässt. |
| `multiplayer_mod_description` | [multiplayer_mod_description](../src/fixes/multiplayer_mod_description/) | Verwendet die richtige Empfangskapazität und leitet private Mod- und Szenariobeschreibungen an den passenden Verbraucher. |
| `multiplayer_text_transport` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Gemeinsame Sende- und Empfangsadapter für markierte Lobby-Nachrichten. Alle Peers eines markierten Spiels brauchen eine kompatible Umsetzung. |
| `multiplayer_create_pre_submit` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Separater Einstieg für den nativen Create-Writer vor der SDK-Übergabe. |
| `multiplayer_receiver_array` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Gibt temporäre Empfangsarrays frei, wenn Dekodieren oder Anwenden wirft. |
| `multiplayer_receiver_cache_move` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Verschiebt vollständig dekodierte temporäre Maps in den Cache und enthält die Array-Bereinigung. |
| `multiplayer_reserved_sentinel` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Erhält reservierte Endpositionen und den nativen Paket-Endmarker. |

## Abhängigkeiten und gemeinsame Hook-Stellen

In der folgenden Tabelle lassen Schalternamen das gemeinsame Präfix `multiplayer_` weg. [INI-Prüfung](../src/core/config.cpp) · [Zusammensetzung im Multiplayer-Plugin](../src/fixes/multiplayer_fixes/plugin.cpp).

| Schalter | Erforderliche Schalter |
| --- | --- |
| `cache_session_reset` | `cache_replay` |
| `connection_deadline`, `lock_order` | Jeweils `start_attempt` |
| `event_batch` | `callback_lifetime` |
| `search_recovery` | `event_batch`, darüber auch `callback_lifetime` |
| `rejoin_guard`, `update_completion` | Jeweils `lifecycle` |
| `lobby_admission` | `lifecycle`, `callback_lifetime`, `event_batch`, `update_completion` |
| `text_transport` | `lobby_admission`, `update_completion`, `lifecycle`, `callback_lifetime`, `event_batch`, `search_recovery`, `rejected_create`, `rejected_update` |

- `connection_deadline` enthält die Ready-Slot-Prüfung. `search_recovery` besitzt den Fehlerausstieg aus `search_failure` mit. `text_transport` besitzt auch den Create-Einstieg und die gemeinsamen Empfangsstellen für Array-Bereinigung und Cache-Verschiebung.
- `event_batch` und `update_completion` teilen sich einen Update-Einstieg. `lobby_admission` setzt seinen Rückkehrhook mit anderen Join-Korrekturen zusammen. `multiplayer_diagnostics` und `multiplayer_create_error` können denselben Create-Ergebniszweig gemeinsam verwenden. Bei Übernahme eines solchen Bündels müssen Aufrufreihenfolge und Besitzübergänge aus dem [Multiplayer-Plugin](../src/fixes/multiplayer_fixes/plugin.cpp) erhalten bleiben.
- Die Callback- und Codec-Ordner enthalten zusätzlich Hilfsfunktionen und native Testkandidaten. Vor der Nutzung im Spiel prüfen, ob die jeweilige Funktion registriert ist. Die [Status-API](Architecture.md#status-api-v1) meldet installierte Funktionen einschließlich der Teilfunktionen aktiver Gesamtmodule.

## Laufzeitnachweise

- [Beobachtete Windows-Lobby-Abläufe auf zwei PCs, Bootstrap und Mitglieder-Fixtures](Multiplayer_Test_Evidence.md).
- [Modstatus, Reload Assets, Solo-BHS und Kamerazoom unter Windows](Game_Build_And_Local_Mods.md).
- [Prüfprofile und Grenzen inklusive Proton-Wrapper](Validation.md).
