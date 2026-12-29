[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# RoNFixes catalog for modders

The catalog covers the fixes for EE June 2024, Steam build `14787288`. Source and test links refer to a complete source checkout. In-game tests require a local Steam installation of the matching build.

## Select and port a fix

1. Read the [shipped profile](../config/RoNFixes.ini). Activate standalone DLLs under `[plugins]`. The `multiplayer_fixes` DLL uses the individual settings under `[fixes]`. Omitted RoNFixes settings default to off. The shipped profile enables every fix and player feature; only the diagnostic tools (`graphics_device_diagnostics`, `multiplayer_diagnostics`, `multiplayer_mod_acquisition`, `mod_observation`) stay off.
2. Test an individual fix from a separate profile in the RONModBase directory. Choose that profile with the [RONModBase starter](https://github.com/Serpens66/RONModBase#install-and-start). For network fixes, check the shared hook sites below.
3. Before porting a fix, read its contract and hooking requirements together. The contract covers module path, hash, PE32, CodeView GUID and age, RVA and complete instruction bytes, registers and stack, ownership, lifetime, and cleanup paths. Audit the contract against the original binary for each target build. The [extension contract](Architecture.md#english) describes shared installation and rollback.
4. Record the game build, settings, and execution path with test results. CTest and isolated tests against a local binary image verify their specific cases. The [runtime reports](#in-game-evidence) document the game flows observed separately.

## Game, mods, and launcher

| Setting or component | Source directory | Behavior and evidence |
| --- | --- | --- |
| `graphics_device_diagnostics` | [graphics_device_diagnostics](../src/fixes/graphics_device_diagnostics/) | Optional capture of the first observed Direct3D device loss. [Capture and hook contract](Graphics_Device_Diagnostics.md) |
| `setupwin_save_load` | [setupwin_save_load](../src/fixes/setupwin_save_load/) | Defers the mod switch until after participant validation when loading a multiplayer save. Three instrumented rejection paths across two processes. [Contract](SetupWin_Fix_Contract.md#english) |
| `farther_zoom` | [farther_zoom](../src/fixes/farther_zoom/) | Enables the farther camera step. Covered by `farther_zoom_native` and a local game test. [Camera zoom](Game_Build_And_Local_Mods.md#camera-zoom) |
| `terrain_vertex_growth` | [terrain_vertex_growth](../src/fixes/terrain_vertex_growth/) | Optional terrain buffer allocation recovery, preserved partial progress and delayed retry. Defaults off. [Contract and deterministic tests](../src/fixes/terrain_vertex_growth/README.md) |
| `bark_trireme_damage` | [bark_trireme_damage](../src/fixes/bark_trireme_damage/) | Preserves the age of both vanilla ships in the damage matrix during the early reload. [Game test and matrix](../src/fixes/bark_trireme_damage/README.md#verification) |
| `object_mask_damage` | [object_mask_damage](../src/fixes/object_mask_damage/) | Restores the `balance.xml` keys for class multipliers. [Game test and matrix](../src/fixes/object_mask_damage/README.md#verification) |
| `build_shift_click`, `build_right_click_cancel`, `scale_click_drag_distance` | [input](../src/fixes/input/) | Preserves Shift building clicks and right-button cancellation. Scales the map click/drag thresholds. [Native contract](Map_Input.md) |
| `offmap_lookup` | [offmap_lookup](../src/fixes/offmap_lookup/) | Clamps coordinates outside the map to the nearest cell. The second site uses the shared RONModBase service, which other mods can request too. [Finding](IRoN_Findings.md#english) |
| `missing_gather_target` | [missing_gather_target](../src/fixes/missing_gather_target/) | Skips only orders with an empty target slot or a missing type. [Finding](IRoN_Findings.md#english) |
| `chinese_assimilation` | [chinese_assimilation](../src/fixes/chinese_assimilation/) | Allows the upgrade only for a Small City. [Finding](IRoN_Findings.md#english) |
| `persian_capitals` | [persian_capitals](../src/fixes/persian_capitals/) | Applies the same native check there. [Finding](IRoN_Findings.md#english) |
| `nomad_attrition` | [nomad_attrition](../src/fixes/nomad_attrition/) | Sets the native request flag for the city owner. [Finding](IRoN_Findings.md#english) |
| `single_collector` | [single_collector](../src/fixes/single_collector/) | Also counts collectors on the same resource, up to four map cells away. [Finding](IRoN_Findings.md#english) |
| `random_start_spread` | [random_start_spread](../src/fixes/random_start_spread/) | Uses the high half for these draws and the game seed for colors. The generator state advances as before. Starts differ from the original for the same seed. [Finding](IRoN_Findings.md#english) |
| `capital_move_notice` | [capital_move_notice](../src/fixes/capital_move_notice/) | Uses the text that the owner already receives. [Finding](IRoN_Findings.md#english) |
| `recording_shutdown` | [recording_shutdown](../src/fixes/recording_shutdown/) | Returns the native blank name. [Finding](IRoN_Findings.md#english) |
| `sound_path_lifetime` | [sound_path_lifetime](../src/fixes/sound_path_lifetime/) | Clears the stale owner when the path is replaced. Inactive with `xasl.dll`. [Finding](IRoN_Findings.md#english) |
| `display_mode_index` | [display_mode_index](../src/fixes/display_mode_index/) | Selects the desktop resolution or the largest listed one. [Finding](IRoN_Findings.md#english) |
| `large_woods` | [large_woods](../src/fixes/large_woods/) | Draws more than 4095 tree shadows or 65536 tree vertices of a view in several native calls. [Finding](IRoN_Findings.md#english) |
| `replay_fast_read` | [replay_fast_read](../src/fixes/replay_fast_read/) | Keeps the last 8 bytes of a recording for the short steps back during playback. [Finding](IRoN_Findings.md#english) |

## Multiplayer configuration

The `multiplayer_fixes` DLL, `setupwin_save_load`, `bark_trireme_damage`, `object_mask_damage`, `offmap_lookup`, `missing_gather_target`, `chinese_assimilation`, `persian_capitals`, `nomad_attrition`, `single_collector` and `random_start_spread` require matching versions when loaded. The other standalone plugins may differ per player. Within `multiplayer_fixes`, `multiplayer_apply`, `multiplayer_diagnostics`, `multiplayer_boot_pending`, `multiplayer_start_countdown`, `multiplayer_room_values`, `multiplayer_lobby_window_guard`, `multiplayer_team_rules`, `multiplayer_package_guard`, `multiplayer_login_wait`, `multiplayer_log_capacity`, `multiplayer_offline_check`, `multiplayer_stall_guard`, `multiplayer_group_cache`, `multiplayer_rejoin_cache`, `multiplayer_rejoin_chain` and `multiplayer_vote_timer` are local. All other components require the same effective state, including when a bundle supplies the behavior. [Feature declarations](../src/fixes/features.hpp)

The twelve network-audit switches with hooks that change native behaviour (all listed above from `multiplayer_offline_check` through `multiplayer_rejoin_chain`, except `multiplayer_rejoin_window` and `multiplayer_rejoin_cache`) write one line to `patch.log` when they intervene, for example `multiplayer_stall_guard: local stall gap_ms=25000; moved 1 last pulses tick_ms=…`; `multiplayer_oos_donor` reports every donor choice. Each module has a fixed budget for the lifetime of the game process, followed by one "further events suppressed" line; `multiplayer_rng_checksum` writes a single line. The lines are meant for game tests and bug reports; see [`multiplayer_event_log.hpp`](../src/fixes/multiplayer_event_log.hpp) and the modules.

## Multiplayer contracts for porting

- [Lobby sessions, Ready, start, and rejoin](Multiplayer_Sessions.md#english)
- [Lifetime of create and leave operations, dispatcher contexts, and SDK events](Multiplayer_Lifecycle.md#english)
- [Roster, endpoints, and timeout candidates](Multiplayer_Roster.md#english)
- [Text transport, search, invitations, and diagnostics](Multiplayer_Codec_Search.md#english)

## Multiplayer lobbies and connection state

| Setting | Source directory | Purpose |
| --- | --- | --- |
| `multiplayer_apply` | [multiplayer_apply](../src/fixes/multiplayer_apply/) | Keeps Apply available while at least one change flag is set. [Hook contract](Multiplayer_Apply_Fix.md#english) |
| `multiplayer_boot_pending` | [multiplayer_boot_pending](../src/fixes/multiplayer_boot_pending/) | Lets a kicked player leave the lobby despite changes that were not applied. [Finding](IRoN_Findings.md#english) |
| `multiplayer_lobby_window_guard` | [multiplayer_lobby_window_guard](../src/fixes/multiplayer_lobby_window_guard/) | Treats the name as empty and skips the missing control. [Finding](IRoN_Findings.md#english) |
| `multiplayer_team_rules` | [multiplayer_team_rules](../src/fixes/multiplayer_team_rules/) | Clears the byte in the constructor. [Finding](IRoN_Findings.md#english) |
| `multiplayer_package_guard` | [multiplayer_package_guard](../src/fixes/multiplayer_package_guard/) | Rejects slots outside 0 to 7 and negative lengths. Lengths above the native buffer of 518 bytes are not rejected. [Finding](IRoN_Findings.md#english) |
| `multiplayer_login_wait` | [multiplayer_login_wait](../src/fixes/multiplayer_login_wait/) | Writes the error only while the wait that started the login still runs. Ignores unrequested Steam ticket answers during a login. [Finding](IRoN_Findings.md#english) |
| `multiplayer_start_countdown` | [multiplayer_start_countdown](../src/fixes/multiplayer_start_countdown/) | Calls the start countdown off when a player leaves. A guest who took back Ready too late follows the start. [Finding](IRoN_Findings.md#english) |
| `multiplayer_room_values` | [multiplayer_room_values](../src/fixes/multiplayer_room_values/) | Treats map and category numbers of a room that this PC does not know as missing. [Finding](IRoN_Findings.md#english) |
| `multiplayer_drop_turn` | [multiplayer_drop_turn](../src/fixes/multiplayer_drop_turn/) | Drops a lost player three turns after the last command package on every PC. Best together with `multiplayer_drop_resend`. [Finding](IRoN_Findings.md#english) |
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

## Network layer, callbacks, and messages

| Setting | Source directory | Purpose |
| --- | --- | --- |
| `multiplayer_capacity` | [multiplayer_capacity](../src/fixes/multiplayer_capacity/) | Blocks player allocation once all eight slots are occupied. |
| `multiplayer_departure_identity` | [multiplayer_departure_identity](../src/fixes/multiplayer_departure_identity/) | Assigns received departures by sender identity, which stays stable as roster indices change. |
| `multiplayer_timeout_identity` | [multiplayer_timeout_identity](../src/fixes/multiplayer_timeout_identity/) | Preserves timeout candidate identities while multiple entries are removed. |
| `multiplayer_tick_wrap` | [multiplayer_tick_wrap](../src/fixes/multiplayer_tick_wrap/) | Makes heartbeat and timeout comparisons safe across counter wraparound. [NetLib hook](../src/fixes/multiplayer_tick_wrap/module.cpp) |
| `multiplayer_drop_resend` | [multiplayer_drop_resend](../src/fixes/multiplayer_drop_resend/) | When a player is dropped, resends its last packages with their original payload instead of double-encoded (unprocessed) or empty (processed) data, which desynced peers that lacked a package. All players need the same setting. With the shared RONModBase package service, the original-byte observer and resend hook are requested together. [Contract](Multiplayer_Roster.md#drops-commands-checksums-and-rejoin-chains) |
| `multiplayer_city_gather` | [multiplayer_city_gather](../src/fixes/multiplayer_city_gather/) | Skips the clear_gather call that only the order giver's PC makes on the last selected building when a city gather order finds no matching building, which desynced gather points and airbase orders. The feedback message stays. Also applies in single player, where the last building now keeps its gather point; older single-player replays can differ. All players need the same setting. [Contract](Multiplayer_Roster.md#drops-commands-checksums-and-rejoin-chains) |
| `multiplayer_drop_decision`, `multiplayer_drop_quorum` | [multiplayer_drop_consensus](../src/fixes/multiplayer_drop_consensus/) | Apply one deterministic drop option on all peers (lowest deciding player slot after the drop barrier) and take over a drop that at least half of the other players reported after the NetLib timeout plus 10 s. All players need the same settings. [Contract](Multiplayer_Roster.md#drops-commands-checksums-and-rejoin-chains) |
| `multiplayer_stall_guard` | [multiplayer_stall_guard](../src/fixes/multiplayer_stall_guard/) | After a local stall over 3 s, adjusts only old pulses within a continuous timeout interval. Fresh pulses and loading grace stay intact. If local silence exceeds the timeout, stale remote pulses expire. Local. [Contract](Multiplayer_Roster.md#network-timestamps-and-timeout-selection) |
| `multiplayer_group_cache` | [multiplayer_group_cache](../src/fixes/multiplayer_group_cache/) | Restores the sent group cache when a group order does not fit into the turn package, so a repeated order is not applied to the previously sent group. Uses the shared host service when available, retaining the legacy hook for older hosts without that export. Sender only. [Contract](Multiplayer_Roster.md#drops-commands-checksums-and-rejoin-chains) |
| `multiplayer_rejoin_window`, `multiplayer_rejoin_cache` | [multiplayer_rejoin_window](../src/fixes/multiplayer_rejoin_window/) | Give the built-in in-game Party rejoin time to complete: peer timeout 60 s instead of 20 s, local offline window 55 s instead of 15 s, and 8 instead of 3 cached command broadcasts for the flush after the return. The game stalls with the native waiting bar meanwhile. `multiplayer_rejoin_window` needs the same setting on all players; `multiplayer_rejoin_cache` is local. [Contract](Multiplayer_Roster.md#in-game-rejoin-window) |
| `multiplayer_rejoin_chain` | [multiplayer_rejoin_chain](../src/fixes/multiplayer_rejoin_chain/) | Keeps one rejoin chain per outage: a failed attempt no longer resets the loss time or adds a second chain. No new attempt starts 60 seconds or more after the first loss. Pending responses can still complete. Use with `multiplayer_rejoin_guard`. Local. [Contract](Multiplayer_Roster.md#drops-commands-checksums-and-rejoin-chains) |
| `multiplayer_vote_timer` | [multiplayer_vote_timer](../src/fixes/multiplayer_vote_timer/) | Makes the 90 s drop vote timeout safe across the 49.7-day timeGetTime rollover. The dialog countdown still uses the native formula. Local. [Contract](Multiplayer_Roster.md#drops-commands-checksums-and-rejoin-chains) |
| `multiplayer_script_seed` | [multiplayer_script_seed](../src/fixes/multiplayer_script_seed/) | BHS `rand_seed(<0)` in multiplayer and playback uses a value from the shared RNG state instead of the local time. All players need the same setting. [Contract](Multiplayer_Roster.md#drops-commands-checksums-and-rejoin-chains) |
| `multiplayer_rng_checksum` | [multiplayer_rng_checksum](../src/fixes/multiplayer_rng_checksum/) | Mixes the simulation RNG state into the turn checksum total, so a diverged RNG is reported at once. Logged totals then no longer equal the sum of the logged parts. All players need the same setting. [Contract](Multiplayer_Roster.md#drops-commands-checksums-and-rejoin-chains) |
| `multiplayer_oos_donor` | [multiplayer_oos_donor](../src/fixes/multiplayer_oos_donor/) | Chooses the desync recovery save donor by majority of present human players, so an AI, empty or dropped slot can no longer win the vote and crash recovery (3+ players). [Contract](Multiplayer_Roster.md#desync-recovery-donor) |
| `multiplayer_offline_check` | [multiplayer_offline_check](../src/fixes/multiplayer_offline_check/) | Counts a pulse from any remote player as connectivity in the local offline check, so a healthy PC no longer removes itself when WinINet reports "offline" (Windows and Proton). [Contract](Multiplayer_Roster.md#network-timestamps-and-timeout-selection) |
| `multiplayer_cache_replay` | [multiplayer_cache_replay](../src/fixes/multiplayer_cache_replay/) | Replays a complete member list received early when it is still relevant. |
| `multiplayer_cache_session_reset` | [multiplayer_cache_session_reset](../src/fixes/multiplayer_cache_session_reset/) | Discards the cached list after a successful native disconnect. |
| `multiplayer_host_roles` | [multiplayer_host_roles](../src/fixes/multiplayer_host_roles/) | Aligns native host roles with owner publication and checks whether a joining guest already owns the lobby. [Two-PC lobby](Multiplayer_Test_Evidence.md#two-windows-pcs-in-one-lobby) |
| `multiplayer_join_lifetime` | [multiplayer_join_lifetime](../src/fixes/multiplayer_join_lifetime/) | Releases the unpublished player if copying the identity fails. |
| `multiplayer_log_capacity` | [multiplayer_log_capacity](../src/fixes/multiplayer_log_capacity/) | Bounds native NetLib log output and preserves the null terminator. |
| `multiplayer_pump_counter` | [multiplayer_pump_counter](../src/fixes/multiplayer_pump_counter/) | Restores the game update pump's call depth during exception unwinding. |
| `multiplayer_context_retention` | [multiplayer_context_retention](../src/fixes/multiplayer_context_retention/) | Reserves expired context addresses until process exit so late SDK responses cannot match a new request. [Context ownership and tests](Multiplayer_Lifecycle.md#dispatcher-rejected-requests-and-event-batches) |
| `multiplayer_callback_lifetime` | [multiplayer_callback_lifetime](../src/fixes/multiplayer_callback_lifetime/) | Releases detached callback contexts on exceptions. |
| `multiplayer_event_batch` | [multiplayer_event_batch](../src/fixes/multiplayer_event_batch/) | Ensures acquired SDK events are completed during exception unwinding. |
| `multiplayer_rejected_update`, `multiplayer_rejected_create`, `multiplayer_rejected_leave`, `multiplayer_rejected_join`, `multiplayer_rejected_lock`, `multiplayer_rejected_kick`, `multiplayer_rejected_clear_self`, `multiplayer_rejected_find` | [multiplayer_callback_lifetime](../src/fixes/multiplayer_callback_lifetime/) | Separate ownership fixes for SDK requests rejected synchronously. Each option has its own hook site and return contract. |
| `multiplayer_search_failure` | [multiplayer_search_failure](../src/fixes/multiplayer_search_failure/) | Keeps failed search responses out of the native success path. |
| `multiplayer_search_recovery` | [multiplayer_search_recovery](../src/fixes/multiplayer_search_recovery/) | Preserves the prior list when search conversion or allocation fails. |
| `multiplayer_invitation_intent` | [multiplayer_invitation_completion](../src/fixes/multiplayer_invitation_completion/) | Preserves a pending invitation while the local member cache is incomplete. [Invitation adapter](../src/fixes/multiplayer_invitation_completion/native_intent.cpp) |
| `multiplayer_name_slot` | [multiplayer_name_slot](../src/fixes/multiplayer_name_slot/) | Reserves an empty public name slot during serialization. |
| `multiplayer_mod_description` | [multiplayer_mod_description](../src/fixes/multiplayer_mod_description/) | Uses the correct receive capacity and routes private mod and scenario descriptions to the appropriate consumer. |
| `multiplayer_text_transport` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Shared send and receive adapters for marked lobby messages. Every peer in a marked game needs a compatible implementation. |
| `multiplayer_create_pre_submit` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Separate entry point for the native create writer before SDK submission. |
| `multiplayer_receiver_array` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Releases temporary receive arrays when decoding or applying attributes throws. |
| `multiplayer_receiver_cache_move` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Moves fully decoded temporary maps into the cache and includes array cleanup. |
| `multiplayer_reserved_sentinel` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Preserves reserved end positions and the native end-of-packet marker. |

## Dependencies and shared hook sites

The table omits the shared `multiplayer_` prefix from setting names. [INI validation](https://github.com/Serpens66/RONModBase/blob/main/src/core/config.cpp) · [Multiplayer plugin composition](../src/fixes/multiplayer_fixes/plugin.cpp).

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
- [Camera zoom and game build](Game_Build_And_Local_Mods.md#english).
- [Test profiles and limits, including the Proton wrapper](Validation.md#english).

---

<a name="deutsch"></a>

# RoNFixes für Modder

Dieses Verzeichnis verweist aus einem vollständigen Quellcheckout auf die Fixes für EE Juni 2024, Steam-Build `14787288`. Die Links zum Quellcode und zu den Tests beziehen sich auf diesen Checkout. Für einen Spieltest ist die lokale Steam-Installation des passenden Builds erforderlich.

## Einen Fix auswählen und übernehmen

1. Die [mitgelieferte INI](../config/RoNFixes.ini) schaltet einzelne DLLs unter `[plugins]`. Die DLL `multiplayer_fixes` verwendet ihre Optionen unter `[fixes]`. Ausgelassene RoNFixes-Einstellungen sind deaktiviert. Die mitgelieferte INI schaltet alle Fixes und Spielerfunktionen ein; nur die Diagnosewerkzeuge (`graphics_device_diagnostics`, `multiplayer_diagnostics`, `multiplayer_mod_acquisition`, `mod_observation`) bleiben aus.
2. Verwende für einen einzelnen Fix ein separates Profil im RONModBase-Ordner. Wähle es über den [Starter](https://github.com/Serpens66/RONModBase#installieren-und-starten). Berücksichtige für Netzwerkfixes die beteiligten gemeinsamen Hook-Stellen.
3. Für eine Portierung den zugehörigen Vertrag und die Hook-Anforderungen aus dem Quellordner zusammen lesen. Modulpfad, Hash, PE32, CodeView-GUID und Age, RVA und vollständige Instruktionsbytes, Register/Stapel, Objektbesitz, Lebensdauer und Aufräumzweige gehören zum Vertrag. Für einen anderen Build den Vertrag erneut am Original prüfen. Der [Erweiterungsvertrag](Architecture.md) beschreibt die gemeinsame Installation und Rücknahme.
4. Ergebnisse mit Spielbuild, Schaltern und Aufrufpfad protokollieren. Ein CTest oder ein isolierter Test auf einem lokalen Binärabbild belegt seinen jeweiligen Fall. Die [Laufzeitberichte](#laufzeitnachweise) nennen die separat beobachteten Spielabläufe.

## Spiel, Mods und Launcher

| Schalter bzw. Komponente | Quellordner | Wirkung und Nachweis |
| --- | --- | --- |
| `graphics_device_diagnostics` | [graphics_device_diagnostics](../src/fixes/graphics_device_diagnostics/) | Optionale Erfassung des ersten beobachteten Direct3D-Geräteverlusts. [Bedienung und Hook-Vertrag](Graphics_Device_Diagnostics.md) |
| `setupwin_save_load` | [setupwin_save_load](../src/fixes/setupwin_save_load/) | Verschiebt den Modwechsel bis nach der Teilnehmerprüfung eines Multiplayer-Saves. Drei instrumentierte Ablehnungspfade in zwei Prozessen. [Vertrag](SetupWin_Fix_Contract.md) |
| `farther_zoom` | [farther_zoom](../src/fixes/farther_zoom/) | Gibt die weitere Kamerastufe frei. `farther_zoom_native` und lokaler Spieltest. [Kamerazoom](Game_Build_And_Local_Mods.md#kamerazoom) |
| `terrain_vertex_growth` | [terrain_vertex_growth](../src/fixes/terrain_vertex_growth/) | Optionale Behandlung fehlgeschlagener Terrain-Pufferzuweisungen mit erhaltenem Teilfortschritt und verzögerter Wiederholung. Standardmäßig aus. [Vertrag und Tests](../src/fixes/terrain_vertex_growth/README.md#deutsch) |
| `bark_trireme_damage` | [bark_trireme_damage](../src/fixes/bark_trireme_damage/) | Behält beim frühen Nachladen das Alter der beiden Vanilla-Schiffe für die Matrixberechnung bei. [Spieltest und Matrix](../src/fixes/bark_trireme_damage/README.md#nachweis) |
| `object_mask_damage` | [object_mask_damage](../src/fixes/object_mask_damage/) | Stellt die Schlüssel für Klassenmultiplikatoren aus `balance.xml` wieder her. [Spieltest und Matrix](../src/fixes/object_mask_damage/README.md#nachweis) |
| `build_shift_click`, `build_right_click_cancel`, `scale_click_drag_distance` | [input](../src/fixes/input/) | Erhält Shift-Bauklicks und den Rechtsklick-Abbruch. Skaliert die Klick- und Ziehschwellen auf der Karte. [Nativer Vertrag](Map_Input.md) |
| `offmap_lookup` | [offmap_lookup](../src/fixes/offmap_lookup/) | Begrenzt Koordinaten außerhalb der Karte auf die nächste Zelle. Die zweite Stelle nutzt den gemeinsamen Dienst von RONModBase, den auch andere Mods anfordern können. [Befund](IRoN_Findings.md#deutsch) |
| `missing_gather_target` | [missing_gather_target](../src/fixes/missing_gather_target/) | Überspringt nur Befehle mit leerem Zielplatz oder fehlendem Typ. [Befund](IRoN_Findings.md#deutsch) |
| `chinese_assimilation` | [chinese_assimilation](../src/fixes/chinese_assimilation/) | Erlaubt die Aufwertung nur für eine Kleinstadt. [Befund](IRoN_Findings.md#deutsch) |
| `persian_capitals` | [persian_capitals](../src/fixes/persian_capitals/) | Wendet dort dieselbe originale Prüfung an. [Befund](IRoN_Findings.md#deutsch) |
| `nomad_attrition` | [nomad_attrition](../src/fixes/nomad_attrition/) | Setzt das originale Anforderungsbit für den Stadtbesitzer. [Befund](IRoN_Findings.md#deutsch) |
| `single_collector` | [single_collector](../src/fixes/single_collector/) | Zählt auch Sammler am selben Rohstoff bis zu vier Kartenzellen entfernt. [Befund](IRoN_Findings.md#deutsch) |
| `random_start_spread` | [random_start_spread](../src/fixes/random_start_spread/) | Verwendet für diese Ziehungen die obere Hälfte und für Farben den Startwert der Partie. Der Generatorzustand läuft unverändert weiter. Bei gleichem Startwert entstehen andere Starts als im Original. [Befund](IRoN_Findings.md#deutsch) |
| `capital_move_notice` | [capital_move_notice](../src/fixes/capital_move_notice/) | Verwendet den Text, den der Besitzer bereits erhält. [Befund](IRoN_Findings.md#deutsch) |
| `recording_shutdown` | [recording_shutdown](../src/fixes/recording_shutdown/) | Gibt den originalen leeren Namen zurück. [Befund](IRoN_Findings.md#deutsch) |
| `sound_path_lifetime` | [sound_path_lifetime](../src/fixes/sound_path_lifetime/) | Löscht den veralteten Verweis beim Ersetzen. Mit `xasl.dll` inaktiv. [Befund](IRoN_Findings.md#deutsch) |
| `display_mode_index` | [display_mode_index](../src/fixes/display_mode_index/) | Wählt die Desktopauflösung oder die größte aufgeführte Auflösung. [Befund](IRoN_Findings.md#deutsch) |
| `large_woods` | [large_woods](../src/fixes/large_woods/) | Zeichnet mehr als 4095 Baumschatten oder 65536 Baumecken einer Ansicht mit mehreren Originalaufrufen. [Befund](IRoN_Findings.md#deutsch) |
| `replay_fast_read` | [replay_fast_read](../src/fixes/replay_fast_read/) | Merkt sich die letzten 8 Bytes einer Aufnahme für die kurzen Rückschritte bei der Wiedergabe. [Befund](IRoN_Findings.md#deutsch) |

## Multiplayer-Konfiguration

Die DLL `multiplayer_fixes` sowie `setupwin_save_load`, `bark_trireme_damage`, `object_mask_damage`, `offmap_lookup`, `missing_gather_target`, `chinese_assimilation`, `persian_capitals`, `nomad_attrition`, `single_collector` und `random_start_spread` erfordern beim Laden übereinstimmende Versionen. Die übrigen eigenständigen Plugins dürfen pro Spieler abweichen. Innerhalb von `multiplayer_fixes` sind `multiplayer_apply`, `multiplayer_diagnostics`, `multiplayer_boot_pending`, `multiplayer_start_countdown`, `multiplayer_room_values`, `multiplayer_lobby_window_guard`, `multiplayer_team_rules`, `multiplayer_package_guard`, `multiplayer_login_wait`, `multiplayer_log_capacity`, `multiplayer_offline_check`, `multiplayer_stall_guard`, `multiplayer_group_cache`, `multiplayer_rejoin_cache`, `multiplayer_rejoin_chain` und `multiplayer_vote_timer` lokal. Alle übrigen Komponenten erfordern denselben wirksamen Zustand. Das gilt auch, wenn ein Gesamtmodul die Funktion bereitstellt. [Feature-Deklarationen](../src/fixes/features.hpp)

Die zwölf Schalter aus dem Netzwerk-Audit, deren Hooks natives Verhalten ändern (alle außer `multiplayer_rejoin_window` und `multiplayer_rejoin_cache`), schreiben eine Zeile in `patch.log`, wenn sie eingreifen, etwa `multiplayer_stall_guard: local stall gap_ms=25000; moved 1 last pulses tick_ms=…`; `multiplayer_oos_donor` meldet jede Spenderwahl. Je Modul gilt ein festes Kontingent für die Laufzeit des Spielprozesses; danach folgt einmal „further events suppressed“, `multiplayer_rng_checksum` schreibt nur eine Zeile. Die Zeilen dienen Spieltests und Fehlerberichten; die Liste steht in [`multiplayer_event_log.hpp`](../src/fixes/multiplayer_event_log.hpp) und den Modulen.

## Multiplayer-Verträge für die Übernahme

- [Lobby-Sitzungen, Ready, Start und Wiederbeitritt](Multiplayer_Sessions.md)
- [Lebensdauer von Create, Leave, Dispatcher-Kontexten und SDK-Ereignissen](Multiplayer_Lifecycle.md)
- [Mitgliederliste, Endpunkte und Timeout-Kandidaten](Multiplayer_Roster.md)
- [Texttransport, Suche, Einladungen und Diagnoseausgabe](Multiplayer_Codec_Search.md)

## Multiplayer-Lobby und Verbindungszustand

| Schalter | Quellordner | Aufgabe |
| --- | --- | --- |
| `multiplayer_apply` | [multiplayer_apply](../src/fixes/multiplayer_apply/) | Erhält Apply, solange mindestens ein Änderungsmarker gesetzt ist. [Hook-Vertrag](Multiplayer_Apply_Fix.md) |
| `multiplayer_boot_pending` | [multiplayer_boot_pending](../src/fixes/multiplayer_boot_pending/) | Lässt einen rausgeworfenen Spieler die Lobby trotz nicht übernommener Änderungen verlassen. [Befund](IRoN_Findings.md#deutsch) |
| `multiplayer_lobby_window_guard` | [multiplayer_lobby_window_guard](../src/fixes/multiplayer_lobby_window_guard/) | Behandelt den Namen als leer und überspringt das fehlende Feld. [Befund](IRoN_Findings.md#deutsch) |
| `multiplayer_team_rules` | [multiplayer_team_rules](../src/fixes/multiplayer_team_rules/) | Setzt das Byte im Konstruktor auf null. [Befund](IRoN_Findings.md#deutsch) |
| `multiplayer_package_guard` | [multiplayer_package_guard](../src/fixes/multiplayer_package_guard/) | Lehnt Plätze außerhalb von 0 bis 7 und negative Längen ab. Längen über dem originalen Puffer von 518 Bytes werden nicht abgelehnt. [Befund](IRoN_Findings.md#deutsch) |
| `multiplayer_login_wait` | [multiplayer_login_wait](../src/fixes/multiplayer_login_wait/) | Schreibt den Fehler nur, solange das zugehörige Warten läuft. Ignoriert nicht angeforderte Steam-Ticketantworten bei bestehender Anmeldung. [Befund](IRoN_Findings.md#deutsch) |
| `multiplayer_start_countdown` | [multiplayer_start_countdown](../src/fixes/multiplayer_start_countdown/) | Bricht den Startcountdown ab, wenn ein Spieler geht. Ein Gast, der seine Bereitmeldung zu spät zurücknimmt, startet mit. [Befund](IRoN_Findings.md#deutsch) |
| `multiplayer_room_values` | [multiplayer_room_values](../src/fixes/multiplayer_room_values/) | Behandelt Karten- und Kategorienummern eines Raums, die dieser PC nicht kennt, wie fehlende. [Befund](IRoN_Findings.md#deutsch) |
| `multiplayer_drop_turn` | [multiplayer_drop_turn](../src/fixes/multiplayer_drop_turn/) | Entfernt einen verlorenen Spieler auf jedem PC drei Züge nach dem letzten Befehlspaket. Am besten zusammen mit `multiplayer_drop_resend`. [Befund](IRoN_Findings.md#deutsch) |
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
| `multiplayer_drop_resend` | [multiplayer_drop_resend](../src/fixes/multiplayer_drop_resend/) | Sendet beim Drop die letzten Pakete des Spielers mit ihren Originaldaten nach, statt doppelt kodiert (unverarbeitet) oder leer (verarbeitet); das desynchronisierte Peers, denen ein Paket fehlte. Alle Spieler brauchen dieselbe Einstellung. Mit dem gemeinsamen RONModBase-Paketdienst werden Beobachter und Resend-Hook zusammen angemeldet. [Vertrag](Multiplayer_Roster.md#drops-befehle-prüfsummen-und-rejoin-ketten) |
| `multiplayer_city_gather` | [multiplayer_city_gather](../src/fixes/multiplayer_city_gather/) | Überspringt den `clear_gather`-Aufruf, den nur der Rechner des Befehlsgebers auf das zuletzt ausgewählte Gebäude ausführt, wenn ein Stadt-Sammelbefehl kein passendes Gebäude findet; das desynchronisierte Sammelpunkte und Befehle von Luftwaffenbasen. Die Rückmeldung bleibt. Gilt auch im Einzelspieler, wo das letzte Gebäude seinen Sammelpunkt nun behält; ältere Einzelspieler-Replays können abweichen. Alle Spieler brauchen dieselbe Einstellung. [Vertrag](Multiplayer_Roster.md#drops-befehle-prüfsummen-und-rejoin-ketten) |
| `multiplayer_drop_decision`, `multiplayer_drop_quorum` | [multiplayer_drop_consensus](../src/fixes/multiplayer_drop_consensus/) | Wenden auf allen Peers dieselbe Drop-Option an (niedrigster entscheidender Spielerslot nach der Drop-Barriere) und übernehmen einen Drop, den mindestens die Hälfte der anderen Spieler gemeldet hat, nach der NetLib-Frist plus 10 s. Alle Spieler brauchen dieselben Einstellungen. [Vertrag](Multiplayer_Roster.md#drops-befehle-prüfsummen-und-rejoin-ketten) |
| `multiplayer_stall_guard` | [multiplayer_stall_guard](../src/fixes/multiplayer_stall_guard/) | Verschiebt nach einem lokalen Hänger von mehr als 3 s nur alte Pulse und eine laufende Offline-Prüfung um die Dauer des Hängers, damit ein hängender PC keine Mitspieler entfernt, deren Pulse noch warten; stumme Mitspieler behalten ihr Alter und werden zur nativen Frist entfernt. Ging länger als die Frist kein eigener Puls hinaus (Hänger plus bis zu 4 s Pulstakt), laufen alte Gegenstellen-Pulse ab. Das gilt nur bei durchgehend aktiven Timeouts. Frische Pulse und Ladefristen bleiben erhalten. Lokal. [Vertrag](Multiplayer_Roster.md#netzwerk-zeitstempel-und-timeout-auswahl) |
| `multiplayer_group_cache` | [multiplayer_group_cache](../src/fixes/multiplayer_group_cache/) | Setzt den Gruppen-Sendecache zurück, wenn ein Gruppenbefehl nicht mehr ins Turn-Paket passt, damit ein wiederholter Befehl nicht die zuvor gesendete Gruppe trifft. Nutzt bei Verfügbarkeit den gemeinsamen Hostdienst; ältere Hosts ohne diesen Export behalten den bisherigen Hook. Nur Sender. [Vertrag](Multiplayer_Roster.md#drops-befehle-prüfsummen-und-rejoin-ketten) |
| `multiplayer_rejoin_window`, `multiplayer_rejoin_cache` | [multiplayer_rejoin_window](../src/fixes/multiplayer_rejoin_window/) | Geben dem eingebauten Party-Rejoin im laufenden Spiel Zeit: Peer-Timeout 60 s statt 20 s, lokales Offline-Fenster 55 s statt 15 s und 8 statt 3 gepufferte Befehls-Broadcasts für das Nachsenden nach der Rückkehr. Das Spiel steht währenddessen mit dem nativen Wartebalken still. `multiplayer_rejoin_window` braucht bei allen Spielern dieselbe Einstellung; `multiplayer_rejoin_cache` ist lokal. [Vertrag](Multiplayer_Roster.md#rejoin-fenster-im-laufenden-spiel) |
| `multiplayer_rejoin_chain` | [multiplayer_rejoin_chain](../src/fixes/multiplayer_rejoin_chain/) | Hält eine Rejoin-Kette je Ausfall: Ein fehlgeschlagener Versuch setzt die Verlustzeit nicht mehr zurück und startet keine zweite Kette. Ab 60 Sekunden nach dem ersten Verlust beginnt kein neuer Versuch. Antworten auf laufende Versuche bleiben zulässig. Zusammen mit `multiplayer_rejoin_guard` verwenden. Lokal. [Vertrag](Multiplayer_Roster.md#drops-befehle-prüfsummen-und-rejoin-ketten) |
| `multiplayer_vote_timer` | [multiplayer_vote_timer](../src/fixes/multiplayer_vote_timer/) | Macht die 90-s-Frist der Drop-Abstimmung sicher über den timeGetTime-Überlauf nach 49,7 Tagen. Der Countdown im Dialog nutzt weiterhin die native Formel. Lokal. [Vertrag](Multiplayer_Roster.md#drops-befehle-prüfsummen-und-rejoin-ketten) |
| `multiplayer_script_seed` | [multiplayer_script_seed](../src/fixes/multiplayer_script_seed/) | BHS-`rand_seed(<0)` verwendet im Mehrspieler und bei der Wiedergabe einen Wert aus dem gemeinsamen RNG-Zustand statt der lokalen Zeit. Alle Spieler brauchen dieselbe Einstellung. [Vertrag](Multiplayer_Roster.md#drops-befehle-prüfsummen-und-rejoin-ketten) |
| `multiplayer_rng_checksum` | [multiplayer_rng_checksum](../src/fixes/multiplayer_rng_checksum/) | Mischt den Zustand des Simulations-RNG in die Turn-Prüfsumme, sodass ein auseinandergelaufener RNG sofort gemeldet wird. Geloggte Gesamtsummen entsprechen dann nicht mehr der Summe der geloggten Teilwerte. Alle Spieler brauchen dieselbe Einstellung. [Vertrag](Multiplayer_Roster.md#drops-befehle-prüfsummen-und-rejoin-ketten) |
| `multiplayer_oos_donor` | [multiplayer_oos_donor](../src/fixes/multiplayer_oos_donor/) | Wählt den Spender des Spielstands bei der Desync-Wiederherstellung per Mehrheit anwesender menschlicher Spieler, damit KI-, leere oder verlassene Slots die Abstimmung nicht mehr gewinnen und die Wiederherstellung nicht abstürzt (ab 3 Spielern). [Vertrag](Multiplayer_Roster.md#spielstand-spender-der-desync-wiederherstellung) |
| `multiplayer_offline_check` | [multiplayer_offline_check](../src/fixes/multiplayer_offline_check/) | Wertet in der lokalen Offline-Prüfung einen Puls eines entfernten Spielers als Verbindungsnachweis, damit ein funktionierender PC sich bei einer falschen WinINet-Meldung „offline“ nicht mehr selbst entfernt (Windows und Proton). [Vertrag](Multiplayer_Roster.md#netzwerk-zeitstempel-und-timeout-auswahl) |
| `multiplayer_cache_replay` | [multiplayer_cache_replay](../src/fixes/multiplayer_cache_replay/) | Spielt einen früh erhaltenen, noch relevanten vollständigen Mitgliederlisten-Cache nach. |
| `multiplayer_cache_session_reset` | [multiplayer_cache_session_reset](../src/fixes/multiplayer_cache_session_reset/) | Verwirft den Listen-Cache mit dem erfolgreichen nativen Disconnect. |
| `multiplayer_host_roles` | [multiplayer_host_roles](../src/fixes/multiplayer_host_roles/) | Gleicht native Hostrollen und Owner-Veröffentlichung ab und prüft die Aufnahme eines Gasts, der bereits Owner ist. [Zwei-PC-Lobby](Multiplayer_Test_Evidence.md#zwei-windows-pcs-bis-zur-lobby) |
| `multiplayer_join_lifetime` | [multiplayer_join_lifetime](../src/fixes/multiplayer_join_lifetime/) | Gibt den noch unveröffentlichten Spieler frei, wenn das Kopieren der Identität fehlschlägt. |
| `multiplayer_log_capacity` | [multiplayer_log_capacity](../src/fixes/multiplayer_log_capacity/) | Begrenzt den nativen NetLib-Logtext mit erhaltener Nullterminierung. |
| `multiplayer_pump_counter` | [multiplayer_pump_counter](../src/fixes/multiplayer_pump_counter/) | Stellt die Aufruftiefe der Spiel-Updatepumpe beim Exception-Unwind wieder her. |
| `multiplayer_context_retention` | [multiplayer_context_retention](../src/fixes/multiplayer_context_retention/) | Reserviert nach einem Timeout die Speicheradresse bis zum Prozessende, damit verspätete SDK-Antworten keinen neuen Vorgang treffen. [Kontextbesitz und Tests](Multiplayer_Lifecycle.md#dispatcher-abgelehnte-anfragen-und-ereignissätze) |
| `multiplayer_callback_lifetime` | [multiplayer_callback_lifetime](../src/fixes/multiplayer_callback_lifetime/) | Gibt abgekoppelte Rückrufkontexte bei Exceptions frei. |
| `multiplayer_event_batch` | [multiplayer_event_batch](../src/fixes/multiplayer_event_batch/) | Sichert den Abschluss bereits übernommener SDK-Ereignisse beim Unwind. |
| `multiplayer_rejected_update`, `multiplayer_rejected_create`, `multiplayer_rejected_leave`, `multiplayer_rejected_join`, `multiplayer_rejected_lock`, `multiplayer_rejected_kick`, `multiplayer_rejected_clear_self`, `multiplayer_rejected_find` | [multiplayer_callback_lifetime](../src/fixes/multiplayer_callback_lifetime/) | Einzelne Besitzkorrekturen für synchron abgelehnte SDK-Anforderungen. Jede Option hat ihre eigene Hook-Stelle und ihren eigenen Rückgabevertrag. |
| `multiplayer_search_failure` | [multiplayer_search_failure](../src/fixes/multiplayer_search_failure/) | Hält fehlgeschlagene Suchantworten aus dem nativen Erfolgspfad heraus. |
| `multiplayer_search_recovery` | [multiplayer_search_recovery](../src/fixes/multiplayer_search_recovery/) | Behält die bisherige Liste bei Konvertierungs- oder Allokationsfehlern während der Suche. |
| `multiplayer_invitation_intent` | [multiplayer_invitation_completion](../src/fixes/multiplayer_invitation_completion/) | Behält eine ausstehende Einladung bei unvollständigem lokalen Mitgliedercache. [Einladungsadapter](../src/fixes/multiplayer_invitation_completion/native_intent.cpp) |
| `multiplayer_name_slot` | [multiplayer_name_slot](../src/fixes/multiplayer_name_slot/) | Reserviert bei der Serialisierung einen leeren öffentlichen Namensslot. |
| `multiplayer_mod_description` | [multiplayer_mod_description](../src/fixes/multiplayer_mod_description/) | Verwendet die richtige Empfangskapazität und leitet private Mod- und Szenariobeschreibungen an den passenden Verbraucher. |
| `multiplayer_text_transport` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Gemeinsame Sende- und Empfangsadapter für markierte Lobby-Nachrichten. Alle Peers eines markierten Spiels brauchen eine kompatible Umsetzung. |
| `multiplayer_create_pre_submit` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Separater Einstieg für den nativen Create-Writer vor der SDK-Übergabe. |
| `multiplayer_receiver_array` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Gibt temporäre Empfangsarrays frei, wenn Dekodieren oder Anwenden wirft. |
| `multiplayer_receiver_cache_move` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Verschiebt vollständig dekodierte temporäre Maps in den Cache und enthält die Array-Bereinigung. |
| `multiplayer_reserved_sentinel` | [multiplayer_text_codec](../src/fixes/multiplayer_text_codec/) | Erhält reservierte Endpositionen und den nativen Paket-Endmarker. |

## Abhängigkeiten und gemeinsame Hook-Stellen

In der folgenden Tabelle lassen Schalternamen das gemeinsame Präfix `multiplayer_` weg. [INI-Prüfung](https://github.com/Serpens66/RONModBase/blob/main/src/core/config.cpp) · [Zusammensetzung im Multiplayer-Plugin](../src/fixes/multiplayer_fixes/plugin.cpp).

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
- [Kamerazoom und Spielbuild](Game_Build_And_Local_Mods.md#deutsch).
- [Prüfprofile und Grenzen inklusive Proton-Wrapper](Validation.md).

## Optional LAA executable identity

The host-role compatibility gate now delegates to the shared SDK's exact EE-2024 identity validator. With an SDK exposing `RONMODBASE_EE2024_LAA_IDENTITY_V1`, it accepts both the original and the one known LAA-only header derivative while still rejecting changed machine, hash, GUID or age. Rebuild RoNFixes together with RONModBase and other native consumers before selecting LAA; older declared SDK builds remain Stock-only. No host-role hook, ABI, native behavior or saved format changed. [Gate](../src/fixes/multiplayer_host_roles/module.cpp) · [default identity/exception fixture](../tests/host_roles_exception_tests.cpp) · [host operating contract](https://github.com/Serpens66/RONModBase/blob/main/docs/Large_Address_Aware.md).
