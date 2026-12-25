[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Original-game faults fixed after IRoN findings

**Soul (soul-builds)** documented and fixed these faults in [IRoN / RoN-Fix](https://github.com/soul-builds/RoN-Fix/tree/b12f1112bba1e21ed5c49092ecd457f0d43af34c) 2.5.2, commit `b12f111`, MIT License. The entries marked CBP were fixed earlier in the [Community Balance/Bugfix Patch](https://github.com/MHLoppy) Alpha 11 by **MHLoppy** and the CBP contributors; IRoN reimplemented them for EE 2024. We checked each fault statically in the original files of Steam build `14787288` before adding a fix.

`single_collector` adapts IRoN's rule and search radius, and `multiplayer_login_wait` its ticket approach. Their [license notice](../src/fixes/single_collector/IRoN-LICENSE.md) is part of the package. The other fixes are separate implementations.

Required settings must match for all players. RVAs refer to `riseofnations.exe` (rise), `dssl.dll` and `d3dgl.dll`.

| Setting | Mode | Sites | Fault in the original | Correction | Source |
| --- | --- | --- | --- | --- | --- |
| [`offmap_lookup`](../src/fixes/offmap_lookup/) | required | rise+0x209920, rise+0x2B52E0 | `UnitData::needs_transport` and `WorldData::get_tregion` index their map arrays without a bounds check. | Clamps coordinates outside the map to the nearest cell. The second site uses the shared RONModBase service, which other mods can request too. | IRoN |
| [`missing_gather_target`](../src/fixes/missing_gather_target/) | required | rise+0x300B90 | `Group::action_gather` dereferences the target object and its building type without checking for null. | Skips only orders with an empty target slot or a missing type. | IRoN |
| [`chinese_assimilation`](../src/fixes/chinese_assimilation/) | required | rise+0x338F52 (RONModBase service) | `City::assimilate` turns every city into a Large City for the Chinese bonus, including Major Cities and the Forbidden City. | Allows the upgrade only for a Small City. | CBP, IRoN |
| [`persian_capitals`](../src/fixes/persian_capitals/) | required | rise+0x2DC74C | `Leader::lost_a_city` checks the second-capital exemption in one elimination mode, but not before a World Government defeat in the default mode. | Applies the same native check there. | CBP, IRoN |
| [`nomad_attrition`](../src/fixes/nomad_attrition/) | required | rise+0x33739D | Nation bonuses do not count without a city. Founding the first city does not request new unit stats, so the Russian attrition bonus stays missing until a later trigger. | Sets the native request flag for the city owner. | CBP, IRoN |
| [`single_collector`](../src/fixes/single_collector/) | required | rise+0x209180, 0x2093B8, 0x2094D1, 0x209822, 0x20984C | `UnitData::calc_gather` detects a second Merchant or Fishing Boat only by distance and within two map cells. Two collectors on opposite sides of one resource both earn full income. | Also counts collectors on the same resource, up to four map cells away. | IRoN |
| [`random_start_spread`](../src/fixes/random_start_spread/) | required | rise+0x18A6C0 and eight more nation draws, 0x1ACDC7, 0x28AB64, 0x18C2A6 | `Random::get` returns the low half of its generator. A remainder by 24, 8 or 2 is strongly patterned: two random nations form 74 of 552 possible pairs. Player colors use a constant seed. | Uses the high half for these draws and the game seed for colors. The generator state advances as before. Starts differ from the original for the same seed. | IRoN |
| [`capital_move_notice`](../src/fixes/capital_move_notice/) | local | rise+0x224A9D | `Build::activate` announces another player's moved capital with a text of the capital countdown. | Uses the text that the owner already receives. | CBP, IRoN |
| [`recording_shutdown`](../src/fixes/recording_shutdown/) | local | rise+0x6491FE | At process exit, `TheModManager` is destroyed before `record_game`. An open recording then asks for a folder through a null table. | Returns the native blank name. | IRoN |
| [`sound_path_lifetime`](../src/fixes/sound_path_lifetime/) | local | dssl+0x17254; loader rise+0x13FC28, 0x13FB55 | `DSSLSound::play` replaces its playback path without detaching the old one. The old path later writes to the sound, even after it was freed. | Clears the stale owner when the path is replaced. Inactive with `xasl.dll`. | IRoN |
| [`display_mode_index`](../src/fixes/display_mode_index/) | local | d3dgl+0x1B465 | `D3D11Context::change_resolution` corrects a negative mode index, but not one past the end of the list. | Selects the desktop resolution or the largest listed one. | IRoN |
| [`multiplayer_lobby_window_guard`](../src/fixes/multiplayer_lobby_window_guard/) | local | rise+0x1BD254, 0x1BC60E, 0x1BC773 | `SetupWin::check_local_connected` reads the text of a player without a name through null. `SetupWin::countdown` uses a control lookup without checking the result. | Treats the name as empty and skips the missing control. | IRoN |
| [`multiplayer_team_rules`](../src/fixes/multiplayer_team_rules/) | local | rise+0x1C8BC5 | `SetupWin::validate_start` reads a ranked-game byte that no code initializes. Leftover memory can reject teams of 2, 3 or 4. | Clears the byte in the constructor. | IRoN |
| [`multiplayer_package_guard`](../src/fixes/multiplayer_package_guard/) | local | rise+0x53FCD0, 0x558C20 | `process_command_package_data` uses a signed length and player slot unchecked. `process_drop_vote` uses a slot byte unchecked as array index. | Rejects slots outside 0 to 7 and negative lengths. Lengths above the native buffer of 518 bytes are not rejected. | IRoN |
| [`multiplayer_login_wait`](../src/fixes/multiplayer_login_wait/) | local | rise+0x19E2F0, 0x19E860, 0x05B110 | The login error callback keeps a pointer to a text on the stack of `validate_online_status`. A later Steam message can run it after that function returned. | Writes the error only while the wait that started the login still runs. | IRoN |

## Evidence and limits

- Each `iron_findings_tests` case installs its hooks in a relocated copy of the original file, checks the callback, restores every byte and refuses changed instructions. `offmap_lookup` runs the original function; `random_start_spread` runs the original generator. The other cases use controlled inputs or replacement functions. `chinese_assimilation` has a DLL contract check only.
- These tests do not show the effect in a running match. Online sessions with several PCs, replays and old saves have not been tested with these fixes.
- IRoN reports crashes on exit from stale sound owners. The stale pointer in `DSSLSound::play` explains such a crash, but it has not been matched to one of those dumps. IRoN clears the owners at exit, while this fix detaches the path when it is replaced.
- A lookup that returns no countdown control has not been observed. Other callers of the same lookup check for that result.

---

<a name="deutsch"></a>

# Nach IRoN-Befunden behobene Fehler des Originalspiels

**Soul (soul-builds)** dokumentierte und behob diese Fehler in [IRoN / RoN-Fix](https://github.com/soul-builds/RoN-Fix/tree/b12f1112bba1e21ed5c49092ecd457f0d43af34c) 2.5.2, Commit `b12f111`, MIT-Lizenz. Die mit CBP gekennzeichneten Einträge korrigierten **MHLoppy** und die CBP-Mitwirkenden bereits in Alpha 11 des [Community Balance/Bugfix Patch](https://github.com/MHLoppy). IRoN setzte sie für EE 2024 neu um. Vor der Übernahme haben wir jeden Fehler statisch in den Originaldateien des Steam-Builds `14787288` geprüft.

`single_collector` übernimmt in angepasster Form Regel und Suchradius aus IRoN, `multiplayer_login_wait` den Ansatz mit Kennzeichen. Der zugehörige [Lizenzhinweis](../src/fixes/single_collector/IRoN-LICENSE.md) liegt dem Paket bei. Die übrigen Fixes sind eigene Umsetzungen.

Pflichtschalter müssen bei allen Spielern übereinstimmen. Die RVAs beziehen sich auf `riseofnations.exe` (rise), `dssl.dll` und `d3dgl.dll`.

| Schalter | Modus | Stellen | Fehler im Original | Korrektur | Quelle |
| --- | --- | --- | --- | --- | --- |
| [`offmap_lookup`](../src/fixes/offmap_lookup/) | Pflicht | rise+0x209920, rise+0x2B52E0 | `UnitData::needs_transport` und `WorldData::get_tregion` greifen ohne Grenzprüfung auf ihre Kartenfelder zu. | Begrenzt Koordinaten außerhalb der Karte auf die nächste Zelle. Die zweite Stelle nutzt den gemeinsamen Dienst von RONModBase, den auch andere Mods anfordern können. | IRoN |
| [`missing_gather_target`](../src/fixes/missing_gather_target/) | Pflicht | rise+0x300B90 | `Group::action_gather` dereferenziert Zielobjekt und Gebäudetyp ohne Nullprüfung. | Überspringt nur Befehle mit leerem Zielplatz oder fehlendem Typ. | IRoN |
| [`chinese_assimilation`](../src/fixes/chinese_assimilation/) | Pflicht | rise+0x338F52 (Dienst von RONModBase) | `City::assimilate` macht mit dem chinesischen Bonus jede Stadt zur Großstadt, auch Metropolen und die Verbotene Stadt. | Erlaubt die Aufwertung nur für eine Kleinstadt. | CBP, IRoN |
| [`persian_capitals`](../src/fixes/persian_capitals/) | Pflicht | rise+0x2DC74C | `Leader::lost_a_city` prüft die Ausnahme für eine zweite Hauptstadt in einem Niederlagemodus, vor der Niederlage durch Weltregierung im Standardmodus aber nicht. | Wendet dort dieselbe originale Prüfung an. | CBP, IRoN |
| [`nomad_attrition`](../src/fixes/nomad_attrition/) | Pflicht | rise+0x33739D | Volksboni zählen ohne Stadt nicht. Die erste Stadtgründung fordert keine neuen Einheitenwerte an, daher fehlt der russische Zermürbungsbonus bis zu einem späteren Auslöser. | Setzt das originale Anforderungsbit für den Stadtbesitzer. | CBP, IRoN |
| [`single_collector`](../src/fixes/single_collector/) | Pflicht | rise+0x209180, 0x2093B8, 0x2094D1, 0x209822, 0x20984C | `UnitData::calc_gather` erkennt einen zweiten Händler oder ein zweites Fischerboot nur über den Abstand und innerhalb von zwei Kartenzellen. Zwei Sammler auf gegenüberliegenden Seiten erhalten beide den vollen Ertrag. | Zählt auch Sammler am selben Rohstoff bis zu vier Kartenzellen entfernt. | IRoN |
| [`random_start_spread`](../src/fixes/random_start_spread/) | Pflicht | rise+0x18A6C0 und acht weitere Völkerziehungen, 0x1ACDC7, 0x28AB64, 0x18C2A6 | `Random::get` liefert die untere Hälfte des Generatorzustands. Der Rest bei Division durch 24, 8 oder 2 folgt starken Mustern: Zwei Zufallsvölker bilden nur 74 von 552 möglichen Paaren. Spielerfarben verwenden einen festen Startwert. | Verwendet für diese Ziehungen die obere Hälfte und für Farben den Startwert der Partie. Der Generatorzustand läuft unverändert weiter. Bei gleichem Startwert entstehen andere Starts als im Original. | IRoN |
| [`capital_move_notice`](../src/fixes/capital_move_notice/) | lokal | rise+0x224A9D | `Build::activate` meldet die verlegte Hauptstadt eines anderen Spielers mit einem Text des Hauptstadt-Countdowns. | Verwendet den Text, den der Besitzer bereits erhält. | CBP, IRoN |
| [`recording_shutdown`](../src/fixes/recording_shutdown/) | lokal | rise+0x6491FE | Beim Prozessende wird `TheModManager` vor `record_game` zerstört. Eine offene Aufnahme fragt danach einen Ordner über einen Nullzeiger ab. | Gibt den originalen leeren Namen zurück. | IRoN |
| [`sound_path_lifetime`](../src/fixes/sound_path_lifetime/) | lokal | dssl+0x17254; Laden rise+0x13FC28, 0x13FB55 | `DSSLSound::play` ersetzt den Wiedergabepfad, ohne den alten zu lösen. Der alte Pfad schreibt später in den Klang, auch nach dessen Freigabe. | Löscht den veralteten Verweis beim Ersetzen. Mit `xasl.dll` inaktiv. | IRoN |
| [`display_mode_index`](../src/fixes/display_mode_index/) | lokal | d3dgl+0x1B465 | `D3D11Context::change_resolution` korrigiert einen negativen Modusindex, aber keinen hinter dem Listenende. | Wählt die Desktopauflösung oder die größte aufgeführte Auflösung. | IRoN |
| [`multiplayer_lobby_window_guard`](../src/fixes/multiplayer_lobby_window_guard/) | lokal | rise+0x1BD254, 0x1BC60E, 0x1BC773 | `SetupWin::check_local_connected` liest den Text eines Spielers ohne Namen über einen Nullzeiger. `SetupWin::countdown` verwendet eine Feldsuche ohne Prüfung des Ergebnisses. | Behandelt den Namen als leer und überspringt das fehlende Feld. | IRoN |
| [`multiplayer_team_rules`](../src/fixes/multiplayer_team_rules/) | lokal | rise+0x1C8BC5 | `SetupWin::validate_start` liest ein Ranglisten-Byte, das kein Code initialisiert. Speicherreste können Teams aus 2, 3 oder 4 ablehnen. | Setzt das Byte im Konstruktor auf null. | IRoN |
| [`multiplayer_package_guard`](../src/fixes/multiplayer_package_guard/) | lokal | rise+0x53FCD0, 0x558C20 | `process_command_package_data` verwendet Länge und Spielerplatz mit Vorzeichen ungeprüft. `process_drop_vote` verwendet ein Platzbyte ungeprüft als Feldindex. | Lehnt Plätze außerhalb von 0 bis 7 und negative Längen ab. Längen über dem originalen Puffer von 518 Bytes werden nicht abgelehnt. | IRoN |
| [`multiplayer_login_wait`](../src/fixes/multiplayer_login_wait/) | lokal | rise+0x19E2F0, 0x19E860, 0x05B110 | Die Fehlerrückmeldung der Anmeldung behält einen Zeiger auf einen Text im Stack von `validate_online_status`. Eine spätere Steam-Nachricht kann sie nach dem Ende der Funktion ausführen. | Schreibt den Fehler nur, solange das zugehörige Warten läuft. | IRoN |

## Nachweise und Grenzen

- Jeder Fall aus `iron_findings_tests` installiert seine Hooks in einer verschobenen Kopie der Originaldatei, prüft den Callback, stellt alle Bytes wieder her und lehnt veränderte Befehle ab. `offmap_lookup` führt die Originalfunktion aus, `random_start_spread` den originalen Generator. Die übrigen Fälle verwenden kontrollierte Eingaben oder Ersatzfunktionen. Für `chinese_assimilation` gibt es nur die Schnittstellenprüfung der DLL.
- Diese Tests belegen keine Wirkung in einer laufenden Partie. Onlinepartien mit mehreren PCs, Aufnahmen und alte Spielstände sind mit diesen Fixes ungeprüft.
- IRoN berichtet von Abstürzen beim Beenden durch veraltete Klangverweise. Der veraltete Zeiger in `DSSLSound::play` erklärt einen solchen Absturz, wurde aber keinem dieser Dumps zugeordnet. IRoN löscht die Verweise beim Beenden, dieser Fix löst den Pfad bereits beim Ersetzen.
- Eine Suche ohne gefundenes Countdown-Feld wurde nicht beobachtet. Andere Aufrufer derselben Suche prüfen diesen Fall.
