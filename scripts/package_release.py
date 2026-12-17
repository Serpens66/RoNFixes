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
terrain_vertex_growth=Graphics|Grafik|Retry terrain buffer growth|Geländepuffer erneut vergrößern|local
graphics_device_diagnostics=Graphics|Grafik|Log graphics device loss|Ausfall des Grafikgeräts protokollieren|local
setupwin_save_load=Multiplayer|Mehrspieler|Check saved participants early|Gespeicherte Teilnehmer frühzeitig prüfen|required
farther_zoom=Camera|Kamera|Extended camera zoom|Erweiterter Kamerazoom|local|||camera_zoom:level_3
build_shift_click=Controls|Steuerung|Rapid Shift clicks when building|Schnelle Umschaltklicks beim Bauen|local
build_right_click_cancel=Controls|Steuerung|Cancel placement with right click|Platzierung per Rechtsklick abbrechen|local
scale_click_drag_distance=Controls|Steuerung|Scale drag threshold to resolution|Ziehschwelle der Auflösung anpassen|local
bark_trireme_damage=Balance|Spielbalance|Bark and trireme damage|Schaden von Barken und Trieren|required
object_mask_damage=Balance|Spielbalance|Damage modifiers by object mask|Schadensfaktoren nach Objektmaske|required
multiplayer_apply=Multiplayer|Mehrspieler|Keep Apply available|Übernehmen aktiv halten|local
multiplayer_cache_replay=Multiplayer|Mehrspieler|Replay cached player lists|Spielerlisten aus dem Cache übernehmen|required
multiplayer_cache_session_reset=Multiplayer|Mehrspieler|Clear lists on disconnect|Listen beim Trennen löschen|required|multiplayer_cache_replay
multiplayer_callback_lifetime=Multiplayer|Mehrspieler|Protect delayed callbacks|Verzögerte Rückmeldungen prüfen|required
multiplayer_capacity=Multiplayer|Mehrspieler|Limit roster to eight slots|Spielerliste auf acht Plätze begrenzen|required
multiplayer_city_gather=Multiplayer|Mehrspieler|City rally orders|Sammelpunkte von Städten|required
multiplayer_connection_deadline=Multiplayer|Mehrspieler|Connection timeout recovery|Verbindungszeitlimit behandeln|required|multiplayer_start_attempt|multiplayer_ready_slot_guard
multiplayer_context_retention=Multiplayer|Mehrspieler|Reserve expired context addresses|Speicheradressen abgelaufener Vorgänge reservieren|required
multiplayer_create_error=Multiplayer|Mehrspieler|Lobby creation errors|Fehler beim Erstellen der Lobby|required
multiplayer_create_pre_submit=Multiplayer|Mehrspieler|Prepare lobby creation|Erstellen der Lobby vorbereiten|required
multiplayer_departure_identity=Multiplayer|Mehrspieler|Identify departing players|Ausscheidende Spieler zuordnen|required
multiplayer_diagnostics=Multiplayer|Mehrspieler|Multiplayer logging|Mehrspielerprotokoll|local
multiplayer_drop_decision=Multiplayer|Mehrspieler|Consistent drop decisions|Einheitlicher Ausschlussbeschluss|required
multiplayer_drop_quorum=Multiplayer|Mehrspieler|Drop vote quorum|Quorum bei Spielerausschluss|required
multiplayer_drop_resend=Multiplayer|Mehrspieler|Resend missing player packets|Fehlende Spielerpakete erneut senden|required
multiplayer_endpoint_identity=Multiplayer|Mehrspieler|Keep replacement endpoints|Ersetzte Verbindungen schützen|required
multiplayer_event_batch=Multiplayer|Mehrspieler|Process event batches|Ereignisse gemeinsam verarbeiten|required|multiplayer_callback_lifetime
multiplayer_group_cache=Multiplayer|Mehrspieler|Preserve group order targets|Ziele von Gruppenbefehlen erhalten|local
multiplayer_handle_uniqueness=Multiplayer|Mehrspieler|Unique lobby handles|Eindeutige Lobbykennungen|required
multiplayer_host_roles=Multiplayer|Mehrspieler|Synchronize host roles|Gastgeberrollen abgleichen|required
multiplayer_invitation_intent=Multiplayer|Mehrspieler|Preserve pending invitations|Offene Einladungen erhalten|required
multiplayer_join_failure=Multiplayer|Mehrspieler|Stop failed joins|Fehlgeschlagene Beitritte beenden|required
multiplayer_join_lifetime=Multiplayer|Mehrspieler|Clean up incomplete joins|Unvollständige Beitritte bereinigen|required
multiplayer_lifecycle=Multiplayer|Mehrspieler|Lobby lifecycle|Lebenszyklus der Lobby|required
multiplayer_lobby_admission=Multiplayer|Mehrspieler|Validate lobby admission|Lobbyaufnahme prüfen|required|multiplayer_lifecycle;multiplayer_callback_lifetime;multiplayer_event_batch;multiplayer_update_completion
multiplayer_lobby_initialization=Multiplayer|Mehrspieler|Initialize lobby|Lobby initialisieren|required
multiplayer_lock_order=Multiplayer|Mehrspieler|Order lobby locks|Lobby-Sperren der Reihe nach anwenden|required|multiplayer_start_attempt
multiplayer_log_capacity=Multiplayer|Mehrspieler|Limit log length|Protokolllänge begrenzen|local
multiplayer_member_batch=Multiplayer|Mehrspieler|Process all lobby members|Alle Lobbymitglieder verarbeiten|required
multiplayer_member_removed=Multiplayer|Mehrspieler|Match removed members|Entfernte Mitglieder zuordnen|required
multiplayer_mod_description=Multiplayer|Mehrspieler|Mod description|Modbeschreibung|required
multiplayer_name_slot=Multiplayer|Mehrspieler|Reserve player name slot|Namensplatz reservieren|required
multiplayer_offline_check=Multiplayer|Mehrspieler|Detect active connections|Aktive Verbindungen erkennen|local
multiplayer_oos_donor=Multiplayer|Mehrspieler|Choose recovery save by vote|Spielstand zur Wiederherstellung per Abstimmung wählen|required
multiplayer_owner_guard=Multiplayer|Mehrspieler|Check lobby owner|Lobbybesitzer prüfen|required
multiplayer_pump_counter=Multiplayer|Mehrspieler|Restore update depth|Aktualisierungstiefe wiederherstellen|required
multiplayer_ready_slot_guard=Multiplayer|Mehrspieler|Check player slot before Ready|Spielerplatz vor Bereitmeldung prüfen|required
multiplayer_receiver_array=Multiplayer|Mehrspieler|Release receiver arrays|Empfangsfelder freigeben|required
multiplayer_receiver_cache_move=Multiplayer|Mehrspieler|Transfer receiver cache|Empfangspuffer übertragen|required||multiplayer_receiver_array
multiplayer_rejected_clear_self=Multiplayer|Mehrspieler|Handle rejected self reset|Abgelehntes Zurücksetzen behandeln|required
multiplayer_rejected_create=Multiplayer|Mehrspieler|Handle rejected lobby creation|Abgelehnte Lobbyerstellung behandeln|required
multiplayer_rejected_find=Multiplayer|Mehrspieler|Handle rejected search|Abgelehnte Suche behandeln|required
multiplayer_rejected_join=Multiplayer|Mehrspieler|Handle rejected join|Abgelehnten Beitritt behandeln|required
multiplayer_rejected_kick=Multiplayer|Mehrspieler|Handle rejected removal|Abgelehnten Ausschluss behandeln|required
multiplayer_rejected_leave=Multiplayer|Mehrspieler|Handle rejected departure|Abgelehnten Austritt behandeln|required
multiplayer_rejected_lock=Multiplayer|Mehrspieler|Handle rejected lock|Abgelehnte Sperre behandeln|required
multiplayer_rejected_update=Multiplayer|Mehrspieler|Handle rejected update|Abgelehnte Aktualisierung behandeln|required
multiplayer_rejoin_cache=Multiplayer|Mehrspieler|Cache eight command packets|Acht Befehlspakete puffern|local
multiplayer_rejoin_chain=Multiplayer|Mehrspieler|Avoid duplicate reconnects|Doppelte Verbindungsversuche verhindern|local
multiplayer_rejoin_guard=Multiplayer|Mehrspieler|Discard stale reconnects|Veraltete Verbindungsversuche verwerfen|required|multiplayer_lifecycle
multiplayer_rejoin_window=Multiplayer|Mehrspieler|Allow 60 seconds to reconnect|60 Sekunden für erneute Verbindung|required
multiplayer_reserved_sentinel=Multiplayer|Mehrspieler|Preserve packet end marker|Paketende erhalten|required
multiplayer_rng_checksum=Multiplayer|Mehrspieler|Check simulation randomness|Simulationszufall in Prüfsumme einbeziehen|required
multiplayer_saved_transition=Multiplayer|Mehrspieler|Restore saved lobby roles|Rollen beim Laden wiederherstellen|required
multiplayer_script_seed=Multiplayer|Mehrspieler|Synchronize script random seed|Zufallsstartwert für Skripte abgleichen|required
multiplayer_search_failure=Multiplayer|Mehrspieler|Stop unsuccessful searches|Fehlgeschlagene Suche beenden|required
multiplayer_search_recovery=Multiplayer|Mehrspieler|Preserve previous search results|Vorherige Suchergebnisse erhalten|required|multiplayer_event_batch|multiplayer_search_failure
multiplayer_session_failure=Multiplayer|Mehrspieler|Clean up failed sessions|Fehlgeschlagene Sitzungen bereinigen|required
multiplayer_stall_guard=Multiplayer|Mehrspieler|Allow for local stalls|Lokale Verzögerungen berücksichtigen|local
multiplayer_start_attempt=Multiplayer|Mehrspieler|Check pending start attempts|Ausstehende Startversuche prüfen|required
multiplayer_text_transport=Multiplayer|Mehrspieler|Lobby text transport|Textübertragung in der Lobby|required|multiplayer_lobby_admission;multiplayer_update_completion;multiplayer_lifecycle;multiplayer_callback_lifetime;multiplayer_event_batch;multiplayer_search_recovery;multiplayer_rejected_create;multiplayer_rejected_update|multiplayer_create_pre_submit;multiplayer_receiver_array;multiplayer_receiver_cache_move
multiplayer_tick_wrap=Multiplayer|Mehrspieler|Handle network clock rollover|Überlauf der Netzwerkuhr behandeln|required
multiplayer_timeout_identity=Multiplayer|Mehrspieler|Recheck timed-out players|Spieler nach Zeitüberschreitung prüfen|required
multiplayer_update_completion=Multiplayer|Mehrspieler|Wait for lobby cache updates|Aktualisierung des Lobbycaches abwarten|required|multiplayer_lifecycle
multiplayer_vote_timer=Multiplayer|Mehrspieler|Drop vote timer|Zeitlimit bei Ausschlussabstimmungen|local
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
