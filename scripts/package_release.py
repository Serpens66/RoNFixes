"""Package a staged RoNFixes install for manual or Steam Workshop distribution."""

import argparse
import configparser
import hashlib
import io
from pathlib import Path
import re
import zipfile


PACKAGE_ID = "serp.ronfixes"


# The original standalone profile sets host options as well as plug-in defaults.
# Both managed package types leave host options to the user's RONModBase profile.
BASE_OPTIONS = {
    "additive_mods", "game_restart", "local_mod_scripts", "local_mod_startup",
    "mod_observation", "mod_settings", "multiplayer_fingerprint", "multiplayer_mod_acquisition",
}


# Shared by the portable and Workshop manifests. The multiplayer DLL is a container.
RULES = dict(row.split("=", 1) for row in """
terrain_vertex_growth=Graphics|Grafik|Retry terrain buffer growth|Geländepuffer erneut vergrößern|local|||||Retries failed graphics memory allocation for terrain while keeping the work already completed.|Versucht nach einem Speicherfehler erneut, Platz für die Geländegrafik zu reservieren. Bisherige Arbeit bleibt erhalten.
graphics_device_diagnostics=Diagnostics|Diagnose|Log graphics device loss|Ausfall des Grafikgeräts protokollieren|local|||||Logs the first graphics device failure to help investigate display problems.|Protokolliert den ersten Ausfall des Grafikgeräts, um Anzeigeprobleme zu untersuchen.
setupwin_save_load=Multiplayer|Mehrspieler|Check saved participants early|Gespeicherte Teilnehmer frühzeitig prüfen|required|||||Checks for missing players before switching mods when loading a multiplayer save. Experimental.|Prüft beim Laden eines Mehrspielerspielstands vor dem Modwechsel, ob Spieler fehlen. Experimentell.
farther_zoom=Camera|Kamera|Extended camera zoom|Erweiterter Kamerazoom|local|||camera_zoom:level_3||Zoom out one extra step to see more of the map.|Zoome eine weitere Stufe heraus, um mehr von der Karte zu sehen.
build_shift_click=Controls|Steuerung|Rapid Shift clicks when building|Schnelle Umschaltklicks beim Bauen|local|||||Keeps rapid Shift-clicks from being lost when placing multiple buildings.|Verhindert, dass schnelle Klicks mit gedrückter Umschalttaste beim Platzieren mehrerer Gebäude verloren gehen.
build_right_click_cancel=Controls|Steuerung|Cancel placement with right click|Platzierung per Rechtsklick abbrechen|local|||||Lets you cancel building placement reliably with the right mouse button.|Bricht die Gebäudeplatzierung auch bei schnellen Eingaben mit der rechten Maustaste ab.
scale_click_drag_distance=Controls|Steuerung|Scale drag threshold to resolution|Ziehschwelle der Auflösung anpassen|local|||||Adjusts how far the mouse must move to count as dragging rather than clicking at your resolution.|Passt an deine Auflösung an, wie weit du die Maus bewegen musst, damit ein Klick als Ziehen gilt.
bark_trireme_damage=Balance|Spielbalance|Bark and trireme damage|Schaden von Barken und Trieren|required|||||Keeps the correct age for barks and triremes when reloading damage rules.|Erhält beim erneuten Laden der Schadensregeln das richtige Zeitalter für Barken und Trieren.
object_mask_damage=Balance|Spielbalance|Damage by target class|Schaden nach Zielklasse|required|||||Restores damage multipliers defined for groups of units or buildings in balance.xml.|Stellt die in balance.xml festgelegten Schadensfaktoren für Einheiten- und Gebäudegruppen wieder her.
multiplayer_apply=Multiplayer|Mehrspieler|Keep Apply available|Übernehmen aktiv halten|local|||||Keeps Apply available while lobby settings still have pending changes.|Hält „Übernehmen“ verfügbar, solange noch Änderungen an Lobbyeinstellungen anstehen.
multiplayer_cache_replay=Multiplayer|Mehrspieler|Replay cached player lists|Spielerlisten aus dem Cache übernehmen|required|||||Applies a complete player list that arrived before the game was ready to use it, if still valid.|Übernimmt eine zu früh eingetroffene vollständige Spielerliste, sofern sie noch aktuell ist.
multiplayer_cache_session_reset=Multiplayer|Mehrspieler|Clear lists on disconnect|Listen beim Trennen löschen|required|multiplayer_cache_replay||||Discards old player lists after disconnecting so they cannot affect the next session.|Entfernt nach dem Trennen alte Spielerlisten, damit sie die nächste Partie nicht beeinflussen.
multiplayer_callback_lifetime=Multiplayer|Mehrspieler|Protect delayed callbacks|Verzögerte Rückmeldungen prüfen|required|||||Frees memory for pending replies if processing stops with an error.|Gibt bei einem Verarbeitungsfehler Speicher für ausstehende Rückmeldungen frei.
multiplayer_capacity=Multiplayer|Mehrspieler|Limit roster to eight slots|Spielerliste auf acht Plätze begrenzen|required|||||Stops the game from adding another player when all eight slots are taken.|Verhindert, dass bei acht belegten Plätzen ein weiterer Spieler hinzugefügt wird.
multiplayer_city_gather=Multiplayer|Mehrspieler|City rally orders|Sammelpunkte von Städten|required|||||Keeps the previous rally point when no matching city building is found. Older solo replays may differ.|Behält den Sammelpunkt bei, wenn kein passendes Stadtgebäude gefunden wird. Ältere Soloaufnahmen können abweichen.
multiplayer_connection_deadline=Multiplayer|Mehrspieler|Connection timeout recovery|Verbindungszeitlimit behandeln|required|multiplayer_start_attempt|multiplayer_ready_slot_guard|||Keeps connection timeouts and cancellation consistent when the connection window closes.|Stimmt beim Schließen des Verbindungsfensters Zeitlimit und Abbruch aufeinander ab.
multiplayer_context_retention=Multiplayer|Mehrspieler|Reserve expired context addresses|Speicheradressen abgelaufener Vorgänge reservieren|required|||||Reserves some memory until the game exits so very late replies cannot affect newer requests.|Reserviert etwas Speicher bis zum Spielende, damit sehr späte Antworten keine neueren Anfragen beeinflussen.
multiplayer_create_error=Multiplayer|Mehrspieler|Lobby creation errors|Fehler beim Erstellen der Lobby|required|||||Shows the usual error message when creating a lobby fails.|Zeigt bei fehlgeschlagener Lobbyerstellung die übliche Fehlermeldung an.
multiplayer_create_pre_submit=Multiplayer|Mehrspieler|Prepare lobby creation|Erstellen der Lobby vorbereiten|required|||||Prepares lobby creation data before it is sent. Also included in lobby text transport.|Bereitet die Daten zur Lobbyerstellung vor dem Senden auf. Auch in der Lobby-Textübertragung enthalten.
multiplayer_departure_identity=Multiplayer|Mehrspieler|Identify departing players|Ausscheidende Spieler zuordnen|required|||||Matches a departing player by identity even when the remaining player slots move.|Ordnet einen Austritt auch bei verschobenen Spielerplätzen der richtigen Person zu.
multiplayer_diagnostics=Diagnostics|Diagnose|Multiplayer logging|Mehrspielerprotokoll|local|||||Logs lobby setup, errors and departures to troubleshoot multiplayer sessions.|Protokolliert Lobbyaufbau, Fehler und Austritte zur Fehlersuche im Mehrspieler.
multiplayer_drop_decision=Multiplayer|Mehrspieler|Consistent drop decisions|Einheitlicher Ausschlussbeschluss|required|||||Makes all players use the same outcome after a player drops, even if decisions differ.|Sorgt nach einem Verbindungsverlust trotz unterschiedlicher Entscheidungen bei allen Spielern für dasselbe Ergebnis.
multiplayer_drop_quorum=Multiplayer|Mehrspieler|Drop vote quorum|Quorum bei Spielerausschluss|required|||||Accepts a drop reported by at least half the other players ten seconds after the network timeout.|Übernimmt zehn Sekunden nach Ablauf der Netzwerkfrist einen Ausfall, den mindestens die Hälfte der anderen Spieler gemeldet hat.
multiplayer_drop_resend=Multiplayer|Mehrspieler|Resend missing player packets|Fehlende Spielerpakete erneut senden|required|||||Resends the dropped player’s last packets in their original format so others can process them.|Sendet die letzten Daten eines ausgefallenen Spielers erneut im ursprünglichen Format, damit andere sie verarbeiten können.
multiplayer_endpoint_identity=Multiplayer|Mehrspieler|Keep replacement endpoints|Ersetzte Verbindungen schützen|required|||||Protects a new connection from late cleanup messages for a previous one.|Schützt eine neue Verbindung vor verspäteten Aufräumaktionen einer alten Verbindung.
multiplayer_event_batch=Multiplayer|Mehrspieler|Process event batches|Ereignisse gemeinsam verarbeiten|required|multiplayer_callback_lifetime||||Finishes processing online service events even if an error interrupts the update.|Schließt Ereignisse des Onlinedienstes auch dann ab, wenn ein Fehler die Aktualisierung unterbricht.
multiplayer_group_cache=Multiplayer|Mehrspieler|Preserve group order targets|Ziele von Gruppenbefehlen erhalten|local|||||Keeps group orders consistent when a full turn cannot fit another command.|Verhindert fehlerhafte Gruppenzuordnungen, wenn ein Spielzug keinen weiteren Befehl aufnehmen kann.
multiplayer_handle_uniqueness=Multiplayer|Mehrspieler|Unique lobby handles|Eindeutige Lobbykennungen|required|||||Prevents two active lobbies from sharing the same internal reference.|Verhindert, dass zwei aktive Lobbys dieselbe interne Kennung verwenden.
multiplayer_host_roles=Multiplayer|Mehrspieler|Synchronize host roles|Gastgeberrollen abgleichen|required|||||Keeps the host role in sync with lobby ownership, including when a joining player becomes host.|Gleicht die Gastgeberrolle mit dem Lobbybesitz ab, auch wenn ein beitretender Spieler Gastgeber wird.
multiplayer_invitation_intent=Multiplayer|Mehrspieler|Preserve pending invitations|Offene Einladungen erhalten|required|||||Keeps an invitation pending while the game waits for a complete player list.|Behält eine Einladung, solange das Spiel auf die vollständige Spielerliste wartet.
multiplayer_join_failure=Multiplayer|Mehrspieler|Stop failed joins|Fehlgeschlagene Beitritte beenden|required|||||Stops an unsuccessful connection attempt after reporting the error.|Beendet einen erfolglosen Verbindungsversuch nach der Fehlermeldung.
multiplayer_join_lifetime=Multiplayer|Mehrspieler|Clean up incomplete joins|Unvollständige Beitritte bereinigen|required|||||Releases an unfinished player entry if joining fails while copying player details.|Gibt einen unvollständigen Spielereintrag frei, wenn beim Beitritt die Übernahme der Spielerdaten scheitert.
multiplayer_lifecycle=Multiplayer|Mehrspieler|Lobby lifecycle|Lebenszyklus der Lobby|required|||||Keeps old lobby closures separate from new attempts and reverses failed creation attempts.|Trennt alte Lobbyschließungen von neuen Versuchen und macht fehlgeschlagene Erstellungen rückgängig.
multiplayer_lobby_admission=Multiplayer|Mehrspieler|Validate lobby admission|Lobbyaufnahme prüfen|required|multiplayer_lifecycle;multiplayer_callback_lifetime;multiplayer_event_batch;multiplayer_update_completion||||Restores the previous state and reports the error when lobby admission fails.|Stellt bei fehlgeschlagener Lobbyaufnahme den vorherigen Zustand wieder her und meldet den Fehler.
multiplayer_lobby_initialization=Multiplayer|Mehrspieler|Initialize lobby|Lobby initialisieren|required|||||Gives new lobbies a consistent initial state for incoming updates.|Sorgt bei neuen Lobbys für einen eindeutigen Ausgangszustand für Aktualisierungen.
multiplayer_lock_order=Multiplayer|Mehrspieler|Order lobby locks|Lobby-Sperren der Reihe nach anwenden|required|multiplayer_start_attempt||||Processes lobby locking requests in order, even when the local display already shows the requested state.|Verarbeitet Lobby-Sperranfragen der Reihe nach, auch wenn die Anzeige bereits den gewünschten Zustand zeigt.
multiplayer_log_capacity=Multiplayer|Mehrspieler|Limit log length|Protokolllänge begrenzen|local|||||Limits the length of network log entries to fit the available space.|Begrenzt die Länge einzelner Netzwerkprotokolleinträge auf den verfügbaren Platz.
multiplayer_member_batch=Multiplayer|Mehrspieler|Process all lobby members|Alle Lobbymitglieder verarbeiten|required|||||Updates every affected player when the lobby receives several changes at once.|Aktualisiert alle betroffenen Spieler, wenn mehrere Lobbyänderungen gleichzeitig eintreffen.
multiplayer_member_removed=Multiplayer|Mehrspieler|Match removed members|Entfernte Mitglieder zuordnen|required|||||Checks player identity and type to remove the correct lobby member.|Prüft Kennung und Typ, damit das richtige Lobbymitglied entfernt wird.
multiplayer_mod_description=Multiplayer|Mehrspieler|Mod description|Modbeschreibung|required|||||Routes private mod and scenario descriptions to the correct recipient with room for their text.|Übermittelt private Mod- und Szenariobeschreibungen mit passender Textlänge an den richtigen Empfänger.
multiplayer_name_slot=Multiplayer|Mehrspieler|Reserve player name slot|Namensplatz reservieren|required|||||Keeps room for an empty public player name when sending lobby data.|Hält beim Senden der Lobbydaten Platz für einen leeren öffentlichen Spielernamen frei.
multiplayer_offline_check=Multiplayer|Mehrspieler|Detect active connections|Aktive Verbindungen erkennen|local|||||Counts a response from any other player as evidence that you are still connected.|Wertet die Antwort eines beliebigen Mitspielers als Zeichen, dass deine Verbindung noch besteht.
multiplayer_oos_donor=Multiplayer|Mehrspieler|Choose recovery save by vote|Spielstand zur Wiederherstellung per Abstimmung wählen|required|||||Uses a majority of present human players to choose whose save restores a game after a desync.|Nach einem Synchronisationsfehler bestimmt die Mehrheit der anwesenden Menschen, wessen Spielstand die Partie wiederherstellt.
multiplayer_owner_guard=Multiplayer|Mehrspieler|Check lobby owner|Lobbybesitzer prüfen|required|||||Handles a missing owner during a lobby refresh without reading invalid player details.|Vermeidet bei fehlendem Lobbybesitzer den Zugriff auf ungültige Spielerdaten.
multiplayer_pump_counter=Multiplayer|Mehrspieler|Restore update depth|Aktualisierungstiefe wiederherstellen|required|||||Allows game updates to recover their internal state when an error interrupts processing.|Stellt nach einem Fehler beim Aktualisieren des Spiels den internen Verarbeitungszustand wieder her.
multiplayer_ready_slot_guard=Multiplayer|Mehrspieler|Check player slot before Ready|Spielerplatz vor Bereitmeldung prüfen|required|||||Requires an assigned player slot before you can mark yourself ready.|Erlaubt die Bereitmeldung erst, wenn dir ein Spielerplatz zugewiesen wurde.
multiplayer_receiver_array=Multiplayer|Mehrspieler|Release receiver arrays|Empfangsfelder freigeben|required|||||Releases temporary receive memory if reading lobby information fails.|Gibt beim fehlerhaften Lesen von Lobbydaten vorübergehend belegten Empfangsspeicher frei.
multiplayer_receiver_cache_move=Multiplayer|Mehrspieler|Transfer receiver cache|Empfangspuffer übertragen|required||multiplayer_receiver_array|||Stores fully decoded lobby data without an extra copy. Includes receive memory cleanup.|Speichert vollständig gelesene Lobbydaten ohne weitere Kopie und gibt temporären Empfangsspeicher frei.
multiplayer_rejected_clear_self=Multiplayer|Mehrspieler|Handle rejected self reset|Abgelehntes Zurücksetzen behandeln|required|||||Cleans up when the online service immediately rejects resetting your player details.|Räumt die Anfrage auf, wenn der Onlinedienst das Zurücksetzen deiner Spielerdaten sofort ablehnt.
multiplayer_rejected_create=Multiplayer|Mehrspieler|Handle rejected lobby creation|Abgelehnte Lobbyerstellung behandeln|required|||||Cleans up when the service immediately rejects creating a lobby.|Gibt Anfragedaten frei, wenn der Dienst die Lobbyerstellung sofort ablehnt.
multiplayer_rejected_find=Multiplayer|Mehrspieler|Handle rejected search|Abgelehnte Suche behandeln|required|||||Cleans up when the service immediately rejects searching for lobbies.|Gibt Anfragedaten frei, wenn der Dienst die Lobbysuche sofort ablehnt.
multiplayer_rejected_join=Multiplayer|Mehrspieler|Handle rejected join|Abgelehnten Beitritt behandeln|required|||||Cleans up when the service immediately rejects joining a lobby.|Gibt Anfragedaten frei, wenn der Dienst den Lobbybeitritt sofort ablehnt.
multiplayer_rejected_kick=Multiplayer|Mehrspieler|Handle rejected removal|Abgelehnten Ausschluss behandeln|required|||||Cleans up when the service immediately rejects removing a player.|Gibt Anfragedaten frei, wenn der Dienst das Entfernen eines Spielers sofort ablehnt.
multiplayer_rejected_leave=Multiplayer|Mehrspieler|Handle rejected departure|Abgelehnten Austritt behandeln|required|||||Cleans up when the service immediately rejects leaving a lobby.|Gibt Anfragedaten frei, wenn der Dienst den Austritt aus der Lobby sofort ablehnt.
multiplayer_rejected_lock=Multiplayer|Mehrspieler|Handle rejected lock|Abgelehnte Sperre behandeln|required|||||Cleans up when the service immediately rejects a lobby lock request.|Gibt Anfragedaten frei, wenn der Dienst eine Lobby-Sperranfrage sofort ablehnt.
multiplayer_rejected_update=Multiplayer|Mehrspieler|Handle rejected update|Abgelehnte Aktualisierung behandeln|required|||||Cleans up when the service immediately rejects a lobby update.|Gibt Anfragedaten frei, wenn der Dienst eine Lobbyänderung sofort ablehnt.
multiplayer_rejoin_cache=Multiplayer|Mehrspieler|Cache eight command packets|Acht Befehlspakete puffern|local|||||Keeps the last eight command broadcasts instead of three for delivery after reconnecting.|Hält die letzten acht statt drei Befehlssendungen für die Übertragung nach dem Wiederverbinden bereit.
multiplayer_rejoin_chain=Multiplayer|Mehrspieler|One reconnect sequence per outage|Eine Wiederverbindungsserie pro Ausfall|local|||||Keeps one retry sequence per outage. No new attempt starts after 60 seconds. Pending replies may still arrive.|Verhindert doppelte Versuchsreihen bei Ausfällen. Ab 60 Sekunden startet kein neuer Versuch. Laufende Antworten bleiben zulässig.
multiplayer_rejoin_guard=Multiplayer|Mehrspieler|Discard stale reconnects|Veraltete Verbindungsversuche verwerfen|required|multiplayer_lifecycle||||Keeps late replies, retries and buffered orders tied to their original connection.|Ordnet verspätete Antworten, neue Versuche und gepufferte Befehle ihrer ursprünglichen Verbindung zu.
multiplayer_rejoin_window=Multiplayer|Mehrspieler|Allow 60 seconds to reconnect|60 Sekunden für erneute Verbindung|required|||||Waits 60 seconds for peers and 55 seconds locally before giving up. The game may pause longer.|Wartet 60 Sekunden auf Mitspieler und lokal 55 Sekunden. Das Spiel kann dadurch länger pausieren.
multiplayer_reserved_sentinel=Multiplayer|Mehrspieler|Preserve network message endings|Nachrichtenenden schützen|required|||||Keeps the end marker intact when writing network messages.|Schützt beim Schreiben von Netzwerknachrichten die Kennzeichnung des Nachrichtenendes.
multiplayer_rng_checksum=Multiplayer|Mehrspieler|Check simulation randomness|Simulationszufall in Prüfsumme einbeziehen|required|||||Detects differing random number states during turn checks to report desyncs sooner.|Erkennt bei der Spielzugprüfung abweichende Zufallszustände, um Synchronisationsfehler früher zu melden.
multiplayer_saved_transition=Multiplayer|Mehrspieler|Restore saved lobby roles|Rollen beim Laden wiederherstellen|required|||||Uses the current host role when resetting the player list for a saved game.|Nutzt beim Zurücksetzen der Spielerliste für einen Spielstand die aktuelle Gastgeberrolle.
multiplayer_script_seed=Multiplayer|Mehrspieler|Synchronize script random seed|Zufallsstartwert für Skripte abgleichen|required|||||Uses shared randomness instead of each PC’s clock for negative script seeds in multiplayer and replays.|Verwendet bei negativen Skript-Startwerten im Mehrspieler und in Aufnahmen gemeinsame Zufallswerte statt der jeweiligen PC-Uhr.
multiplayer_search_failure=Multiplayer|Mehrspieler|Stop unsuccessful searches|Fehlgeschlagene Suche beenden|required|||||Handles a failed lobby search as an error rather than showing it as successful.|Meldet eine fehlgeschlagene Lobbysuche als Fehler, damit sie nicht als erfolgreich erscheint.
multiplayer_search_recovery=Multiplayer|Mehrspieler|Preserve previous search results|Vorherige Suchergebnisse erhalten|required|multiplayer_event_batch|multiplayer_search_failure|||Keeps the previous lobby list if new search results cannot be read or stored.|Behält die bisherige Lobbyliste, wenn neue Suchergebnisse nicht gelesen oder gespeichert werden können.
multiplayer_session_failure=Multiplayer|Mehrspieler|Clean up failed sessions|Fehlgeschlagene Sitzungen bereinigen|required|||||Clears the starting indicator after a failed multiplayer session setup.|Beendet nach fehlgeschlagenem Sitzungsaufbau die Anzeige des laufenden Spielstarts.
multiplayer_stall_guard=Multiplayer|Mehrspieler|Allow for local stalls|Lokale Verzögerungen berücksichtigen|local|||||Accounts for local freezes over three seconds when checking connection timeouts.|Berücksichtigt bei der Verbindungsprüfung lokale Spielhänger von mehr als drei Sekunden.
multiplayer_start_attempt=Multiplayer|Mehrspieler|Check pending start attempts|Ausstehende Startversuche prüfen|required|||||Matches start and cancel replies to the correct lobby attempt and setup window.|Ordnet Antworten zu Start und Abbruch dem richtigen Lobbyversuch und Startfenster zu.
multiplayer_text_transport=Multiplayer|Mehrspieler|Lobby text transport|Textübertragung in der Lobby|required|multiplayer_lobby_admission;multiplayer_update_completion;multiplayer_lifecycle;multiplayer_callback_lifetime;multiplayer_event_batch;multiplayer_search_recovery;multiplayer_rejected_create;multiplayer_rejected_update|multiplayer_create_pre_submit;multiplayer_receiver_array;multiplayer_receiver_cache_move|||Uses a shared format for marked lobby messages. All players in those games need compatible support.|Verwendet ein gemeinsames Format für markierte Lobbynachrichten. Alle Spieler dieser Partien benötigen kompatible Unterstützung.
multiplayer_tick_wrap=Multiplayer|Mehrspieler|Handle network clock rollover|Überlauf der Netzwerkuhr behandeln|required|||||Keeps connection checks working when the network clock rolls over after about 49.7 days.|Hält Verbindungsprüfungen beim Zählerüberlauf nach etwa 49,7 Tagen funktionsfähig.
multiplayer_timeout_identity=Multiplayer|Mehrspieler|Recheck timed-out players|Spieler nach Zeitüberschreitung prüfen|required|||||Keeps track of the correct players when several connections time out together.|Prüft bei mehreren gleichzeitigen Zeitüberschreitungen weiterhin die richtigen Spieler.
multiplayer_update_completion=Multiplayer|Mehrspieler|Wait for lobby cache updates|Aktualisierung des Lobbycaches abwarten|required|multiplayer_lifecycle||||Waits for an accepted lobby change to appear locally before considering it complete.|Wartet nach einer bestätigten Lobbyänderung auf die lokale Aktualisierung, bevor sie als abgeschlossen gilt.
multiplayer_vote_timer=Multiplayer|Mehrspieler|Drop vote timer|Zeitlimit bei Ausschlussabstimmungen|local|||||Keeps the 90-second drop vote limit working when the system timer rolls over.|Erhält die 90-Sekunden-Frist für Ausschlussabstimmungen beim Überlauf der Systemuhr.
""".strip().splitlines())


def native_files(root, version, *, local):
    profile = configparser.ConfigParser(interpolation=None, delimiters=("=",),
                                        empty_lines_in_values=False)
    profile.optionxform = str
    with (root / "RoNFixes.ini").open(encoding="utf-8-sig") as source:
        profile.read_file(source)
    if set(profile.sections()) != {"plugins", "fixes"} or profile.defaults():
        raise ValueError("Expected the installed RoNFixes profile with [plugins] and [fixes]")

    def options(section):
        entries = dict(profile[section])
        if any(not re.fullmatch(r"[a-z0-9_]{1,64}", key) or value not in {"true", "false"}
               for key, value in entries.items()):
            raise ValueError(f"Invalid option in [{section}]")
        return entries

    plugins = options("plugins")
    fixes = {key: value for key, value in options("fixes").items() if key not in BASE_OPTIONS}
    if "multiplayer_fixes" in plugins:
        # Standalone defaults omit the diagnostics and the pre-submit option
        # supplied by text transport. Keep their direct switches disabled.
        fixes.setdefault("multiplayer_diagnostics", "false")
        fixes.setdefault("multiplayer_create_pre_submit", "false")
    expected = {f"{key}.dll" for key in plugins}
    installed = {path.name: path for path in (root / "plugins").iterdir()}
    if not expected or expected != set(installed) or any(not path.is_file() for path in installed.values()):
        raise ValueError("Plugin inventory must match the installed RoNFixes profile exactly")

    lines = ["[package]", "format=4", f"id={PACKAGE_ID}", f"version={version}",
             "game_build=14787288", "sdk_abi=1"]
    lines.extend(("name=RoNFixes", "github=Serpens66/RoNFixes",
                  "description=Multiplayer, balance, controls and graphics fixes for EE 2024.",
                  "description_de=Korrekturen für Mehrspieler, Spielbalance, Steuerung und Grafik in EE 2024."))
    lines.extend(("", "[plugins]"))
    lines.extend(f"{key}={value}" for key, value in plugins.items())
    if fixes:
        lines.extend(("", "[fixes]"))
        lines.extend(f"{key}={value}" for key, value in fixes.items())
    lines.extend(("", "[rules]"))
    lines.extend(f"{key}={RULES[key]}" for key in (*plugins, *fixes) if key != "multiplayer_fixes")
    manifest = "ronmodbase-mod.ini" if local else "ronmodbase-workshop.ini"
    files = {manifest: ("\r\n".join(lines) + "\r\n").encode("utf-8")}
    files.update({f"plugins/{name}": path.read_bytes() for name, path in installed.items()})
    licenses = root / "licenses"
    files.update({f"licenses/{path.relative_to(licenses).as_posix()}": path.read_bytes()
                  for path in licenses.rglob("*") if path.is_file()})
    if "licenses/RoNFixes-LICENSE.txt" not in files:
        raise ValueError("The staged add-on is missing the RoNFixes license")
    return files


def write_workshop(files, output):
    output.mkdir(parents=True, exist_ok=False)
    for name, data in files.items():
        path = output / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)


def archive(files):
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w", compression=zipfile.ZIP_DEFLATED) as output:
        for name, data in sorted(files.items()):
            entry = zipfile.ZipInfo(f"{PACKAGE_ID}/{name}", (1980, 1, 1, 0, 0, 0))
            output.writestr(entry, data, zipfile.ZIP_DEFLATED)
    return buffer.getvalue()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--install-directory", type=Path, required=True)
    parser.add_argument("--version", required=True)
    output = parser.add_mutually_exclusive_group(required=True)
    output.add_argument("--output", type=Path, help="New directory for the portable add-on ZIP")
    output.add_argument("--workshop-dir", type=Path, help="New directory for the loose Workshop payload")
    args = parser.parse_args()
    if len(args.version) > 80 or not re.fullmatch(r"(?:0|[1-9][0-9]*)(?:\.(?:0|[1-9][0-9]*)){2}", args.version):
        parser.error("--version must be stable, canonical SemVer")
    destination = args.workshop_dir or args.output
    if destination.exists():
        parser.error("choose a new output directory")

    files = native_files(args.install_directory, args.version, local=args.output is not None)
    if args.workshop_dir:
        write_workshop(files, destination)
    else:
        root = args.install_directory
        files.update({path.relative_to(root).as_posix(): path.read_bytes()
                      for path in (root / "docs").rglob("*") if path.is_file()})
        contents = archive(files)
        name = f"RoNFixes-{args.version}.zip"
        destination.mkdir(parents=True, exist_ok=False)
        (destination / name).write_bytes(contents)
        checksum = f"{hashlib.sha256(contents).hexdigest()}  {name}\r\n"
        (destination / "SHA256SUMS.txt").write_bytes(checksum.encode("ascii"))
    print(destination)


if __name__ == "__main__":
    main()
