[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Multiplayer roster, endpoints and timeouts

These addresses refer to the verified June 2024 edition, Steam build `14787288`. `net` refers to `CrossplayNetLib.dll`, `proxy` to `CrossplayProxy.dll` and `rise` to the game EXE. Check each module's SHA-256, PE32, CodeView GUID and Age against the [build and module checks](Game_Build_And_Local_Mods.md#english). Use each hook contract to check the complete hook bytes. An RVA is the offset from a loaded module's base address.

## Admission, host roles and departures

| Fix and address | Porting contract | Evidence |
| --- | --- | --- |
| `multiplayer_capacity`, `net+0x18E71` | The native duplicate check and release of its temporary ID have finished. A roster count of 8 or an invalid unsigned count takes the native cleanup path before allocation. When there is capacity, the adapter executes the displaced `push 0xB0`. Lobby recovery is outside the scope of this capacity check. | [Capacity fixture](../tests/capacity_tests.cpp), `multiplayer_capacity` |
| `multiplayer_join_lifetime`, four `net` CALLs beginning at `0x18FC9` | The wrapper reconstructs the original return address for each displaced CALL. On a copy exception it destroys the unpublished player from the single-element allocation using the matching native destructor, then propagates the same exception. Each wrapper needs the matching field offset within the player object. | [Multiplayer fixtures](Multiplayer_Test_Evidence.md#native-multiplayer-fixtures), `multiplayer_host_roles_exceptions` |
| `multiplayer_host_roles`, `net` and `rise` | Changes reach the roster entries once the published host appears in that roster. The local role is set as soon as the local player is identified. The EXE publisher announces the role change before copying the new owner data. The staging hook checks the precise join continuation. Port the game and NetLib changes together if you need the full role contract. | [Two-PC lobby](Multiplayer_Test_Evidence.md#two-windows-pcs-in-one-lobby), `multiplayer_host_roles`, `multiplayer_host_roles_arrival`, `multiplayer_host_roles_full_join`, `multiplayer_host_roles_migration` |
| `multiplayer_departure_identity`, `net+0x19C42` | Borrows the sender ID already owned by the handler. After logging, the hook looks up the current roster identity again and passes the player or null to native teardown. The adapter borrows the ID only for the lookup and does not pass it as an owning by-value argument. | [Departure fixture](../tests/departure_identity_tests.cpp), `multiplayer_departure_identity` |
| `multiplayer_endpoint_identity`, `proxy+0x27EA6` | Compares the key lookup result with the endpoint identity from the specific destruction event. When skipping a stale result, it destroys only the lookup string created at that point. The original path handles a missing key or the current endpoint. | [Endpoint fixture](../tests/endpoint_identity_tests.cpp), `multiplayer_endpoint_identity` |

## Member updates and cached roster

| Fix and address | Porting contract | Evidence |
| --- | --- | --- |
| `multiplayer_member_batch`, `proxy+0xEA55` | The loop adapter reuses the existing stack frame and the same temporary `MemberDTO` storage for each member. The exception-handling state byte is 2 during the native handoff and 1 before native cleanup. Cleanup finishes for each item before the next item starts. Subsequent settings processing stays in the original continuation. | [Hook contract](Multiplayer_Member_Batch_Fix.md#english) and [3/4-player fixtures](Multiplayer_Test_Evidence.md#native-multiplayer-fixtures), `multiplayer_member_batch`, `multiplayer_member_batch_unwind` |
| `multiplayer_member_removed`, `proxy+0x38EDD` | Compares the borrowed SDK ID and type fields by value. The game still owns both cleanup branches. The pointers are valid only during the callback. | [Callback adapter](../src/fixes/multiplayer_member_removed/module.cpp), `multiplayer_member_removed_identity` |
| `multiplayer_cache_replay`, `net+0x15995` with lifetime hooks | Copies 34 bytes from the queue head before the native handoff. Nested calls for the same instance use a per-thread stack. Disconnect, construction, destruction and external array modifications invalidate pending removals. Port the replay step and its observers together. | [Cache and reset fixture](../tests/cache_replay_tests.cpp), `multiplayer_cache_replay` |
| `multiplayer_cache_session_reset`, `net+0x15DCB` | Clears the cached roster after a successful disconnect and retains the array capacity. Requires `multiplayer_cache_replay` so that, during reentry, the clear operation leaves any newer session data intact. | [Cache and reset fixture](../tests/cache_replay_tests.cpp), `multiplayer_cache_replay` |

## Network timestamps and timeout selection

`multiplayer_tick_wrap` replaces two timer comparisons in the same native flow. The send pulse compares the unsigned elapsed time against the original interval. The peer timeout checks the elapsed time as a signed value so that a pulse deliberately set in the future retains its grace period. The continuations use the original register and stack setup. [NetLib hook](../src/fixes/multiplayer_tick_wrap/module.cpp).

`multiplayer_timeout_identity` owns one stack frame per active call. It copies IDs and last-pulse values from the original candidate list and rechecks the current roster assignment before selection, notification and removal. Detecting reused addresses requires the paired constructor hook. The C++ frame owns the ID copy. The adapter reads a native object only after finding its address again in the current live roster. The timeout still takes effect at the native deadline. With `multiplayer_tick_wrap`, selection and timing are tested separately. [Timeout fixture](../tests/timeout_identity_tests.cpp), `multiplayer_timeout_identity`.

The listed CTests cover isolated cases, including relocated original code and selected failure paths. The [two-PC lobby test](Multiplayer_Test_Evidence.md#two-windows-pcs-in-one-lobby) has its own enabled fixes and evidence. When porting, rerun real multi-client, packet-loss and process-boundary tests wherever they apply to the fix.

---

<a name="deutsch"></a>

# Multiplayer-Mitgliederliste, Endpunkte und Zeitüberschreitungen

Die folgenden Adressen gelten für die geprüfte EE Juni 2024, Steam-Build `14787288`. `net` bezeichnet `CrossplayNetLib.dll`, `proxy` bezeichnet `CrossplayProxy.dll` und `rise` die Spiel-EXE. Prüfe für jedes beteiligte Modul SHA-256, PE32, CodeView-GUID und Age anhand der [Build und Modulprüfung](Game_Build_And_Local_Mods.md) und die vollständigen Hook-Bytes anhand der jeweiligen Hook-Anforderung. RVA bezeichnet den Abstand von der geladenen Modulbasis.

## Aufnahme, Hostrolle und Austritt

| Fix und Ort | Vertrag bei Übernahme | Nachweis |
| --- | --- | --- |
| `multiplayer_capacity`, `net+0x18E71` | Die native Duplikatprüfung und die Freigabe ihrer temporären ID sind abgeschlossen. Ein Roster-Zähler von 8 oder ein ungültiger unsigned Zähler nimmt den nativen Aufräumpfad vor der Allokation. Für gültige Kapazität führt der Adapter das verdrängte `push 0xB0` aus. Die Kapazitätskorrektur startet keine Lobby-Wiederherstellung. | [Kapazitätsfixture](../tests/capacity_tests.cpp), `multiplayer_capacity` |
| `multiplayer_join_lifetime`, vier `net`-CALLs ab `0x18FC9` | Der Wrapper rekonstruiert für jeden verdrängten CALL die ursprüngliche Rückkehradresse. Nur der noch unveröffentlichte Spieler aus der Ein-Element-Allokation wird bei einer Kopierexception über den zugehörigen nativen Destruktor freigegeben. Der Aufrufer erhält anschließend dieselbe Exception. Jeder der vier Wrapper braucht den zugehörigen Feldabstand zum Spielerobjekt. | [Multiplayer-Tests](Multiplayer_Test_Evidence.md#native-mehrspieler-fixtures), `multiplayer_host_roles_exceptions` |
| `multiplayer_host_roles`, `net` und `rise` | Änderungen werden erst auf die Roster-Einträge übertragen, wenn der veröffentlichte Host dort vorhanden ist. Die eigene Rolle wird gesetzt, sobald der lokale Spieler zugeordnet ist. Die EXE-Veröffentlichung meldet den Rollenwechsel vor dem Kopieren der neuen Owner-Daten. Der Staging-Hook prüft die exakte Join-Fortsetzung. Portiere die Spiel- und NetLib-Teile gemeinsam, wenn der gesamte Rollenvertrag benötigt wird. | [Zwei-PC-Lobby](Multiplayer_Test_Evidence.md#zwei-windows-pcs-bis-zur-lobby), `multiplayer_host_roles`, `multiplayer_host_roles_arrival`, `multiplayer_host_roles_full_join`, `multiplayer_host_roles_migration` |
| `multiplayer_departure_identity`, `net+0x19C42` | Leiht die vom Handler bereits besessene Absender-ID. Der Hook sucht die aktuelle Roster-Identität nach dem Logging neu und reicht Spieler bzw. Null an den nativen Abbau weiter. Die ID wird im Adapter weder gespeichert noch als besitzendes By-Value-Argument übergeben. | [Austrittsfixture](../tests/departure_identity_tests.cpp), `multiplayer_departure_identity` |
| `multiplayer_endpoint_identity`, `proxy+0x27EA6` | Vergleicht den Schlüssel-Treffer mit der Endpunktidentität des konkreten Zerstörungsereignisses. Beim Überspringen eines alten Treffers wird nur der zu diesem Zeitpunkt erzeugte Lookup-String zerstört. Der native Pfad für einen fehlenden Schlüssel und für den aktuellen Endpunkt bleibt zuständig. | [Endpunktfixture](../tests/endpoint_identity_tests.cpp), `multiplayer_endpoint_identity` |

## Mitglieder-Updates und gespeicherter Listenstand

| Fix und Ort | Vertrag bei Übernahme | Nachweis |
| --- | --- | --- |
| `multiplayer_member_batch`, `proxy+0xEA55` | Der Schleifenadapter benutzt den vorhandenen Stackframe und dieselbe temporäre `MemberDTO`-Ablage je Mitglied. Das EH-Zustandsbyte steht während der nativen Übergabe auf 2 und vor dem nativen Aufräumaufruf auf 1. Das Aufräumen erfolgt für jedes Element vor dem nächsten. Die nachfolgenden Einstellungen bleiben in der originalen Fortsetzung. | [Hook-Vertrag](Multiplayer_Member_Batch_Fix.md) und [3-/4-Spieler-Fixtures](Multiplayer_Test_Evidence.md#native-mehrspieler-fixtures), `multiplayer_member_batch`, `multiplayer_member_batch_unwind` |
| `multiplayer_member_removed`, `proxy+0x38EDD` | Vergleicht die geliehenen SDK-Felder ID und Typ nach Inhalt und überlässt die beiden Bereinigungszweige dem Spiel. Die Zeiger dürfen nicht über den Callback hinaus aufbewahrt werden. | [Callback-Adapter](../src/fixes/multiplayer_member_removed/module.cpp), `multiplayer_member_removed_identity` |
| `multiplayer_cache_replay`, `net+0x15995` mit Lebensdauer-Hooks | Kopiert 34 Bytes des Queue-Kopfs vor der nativen Übergabe. Verschachtelte Aufrufe für dieselbe Instanz benutzen einen Stack pro Thread. Disconnect, Konstruktion, Destruktion und externe Array-Eingriffe invalidieren ausstehende Löschungen. Der Replayschritt und seine Beobachter gehören zusammen. | [Cache- und Reset-Fixture](../tests/cache_replay_tests.cpp), `multiplayer_cache_replay` |
| `multiplayer_cache_session_reset`, `net+0x15DCB` | Setzt den Listenstand im erfolgreichen Disconnect-Pfad zurück und behält die Array-Kapazität. Benötigt `multiplayer_cache_replay`, damit die Löschung bei Wiedereintritt keine Daten einer neueren Sitzung erfasst. | [Cache- und Reset-Fixture](../tests/cache_replay_tests.cpp), `multiplayer_cache_replay` |

## Netzwerk-Zeitstempel und Timeout-Auswahl

`multiplayer_tick_wrap` ersetzt im selben nativen Ablauf zwei Zeitvergleiche. Der Sendepuls vergleicht den unsigned Abstand zum letzten Puls mit dem ursprünglichen Intervall. Der Peer-Timeout prüft die Differenz als signed Wert, damit ein vom Spiel absichtlich in die Zukunft gesetzter Puls seine Schonfrist behält. Die Fortsetzungen verwenden weiterhin die nativen Register und Stapeleinstellungen. [NetLib-Hook](../src/fixes/multiplayer_tick_wrap/module.cpp).

`multiplayer_timeout_identity` besitzt einen Stapelrahmen je aktivem Aufruf. Er kopiert ID und letzten Puls anhand der ursprünglichen Kandidatenliste und prüft vor Auswahl, Meldung und Entfernung erneut die aktuelle Roster-Zuordnung. Erkennung wiederverwendeter Adressen setzt den mitinstallierten Konstruktor-Hook voraus. Die ID-Kopie ist Eigentum des C++-Rahmens. Native Objekte werden nur gelesen, nachdem ihre Adresse aus der aktuellen Live-Liste erneut gefunden wurde. Der Fix verändert den nativen Ausschlusszeitpunkt nicht. Zusammen mit `multiplayer_tick_wrap` werden Auswahl und Frist getrennt geprüft. [Timeout-Fixture](../tests/timeout_identity_tests.cpp), `multiplayer_timeout_identity`.

Die angegebenen CTests prüfen isolierte Fälle einschließlich verlegtem Originalcode und ausgewählten Fehlerpfaden. Das [Zwei-PC-Lobby](Multiplayer_Test_Evidence.md#zwei-windows-pcs-bis-zur-lobby) hat eine eigene Schalterliste und eigene Nachweise. Für eine Portierung müssen reale Mehrclient-, Paketverlust- und Prozessgrenzen erneut geprüft werden, soweit sie für den vorgesehenen Fix relevant sind.
