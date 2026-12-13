[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Processing batches of lobby member updates (2024)

The fix is implemented, covered by automated tests, off when not set and enabled in the shipped `RoNFixes.ini`. A live test with multiple clients is still pending. The existing `out/multiplayer-diagnostics` package predates this fix.

The 2024 CrossplayProxy DLL processes only the first changed member in a `PFLobbyUpdatedStateChange` event. The fix runs the existing member block for every entry, then resumes the original settings, Ready and ELO processing once. The hook leaves the SDK event intact and sends no extra lobby notifications.

To opt in, use a dedicated RoNFixes configuration.

    [fixes]
    setupwin_save_load=false
    multiplayer_diagnostics=true
    multiplayer_apply=false
    multiplayer_member_batch=true

This option is available in newly built RoNFixes binaries. The original `mpdiag2` DLL predates it. To disable the fix, set `multiplayer_member_batch=false` and restart the game. Restarting is required to unload the fix.

The runtime checks the full SHA-256, GUID and Age of the supported 2024 EXE and matching CrossplayProxy DLL. It validates every byte in the replaced block before installing the hook. It checks the diagnostic and fix hooks together for overlaps and rolls back any hooks already installed if an error occurs.

The 576 original-code and hooked cases cover 0 to 8 members, eight orderings and four combinations of changes to private and search attributes. They execute the original selection block and the original Ready/ELO decision block. Test stubs stand in for the SDK, containers and the Ready/ELO effects themselves. Thirty-two exception injection cases use the original exception handling frame and unwind data. Exceptions from Get/Add propagate and already constructed objects are cleaned up. All ten tests in that suite passed.

Testing has yet to establish whether this fix resolves the F3/C9 failure to recreate a lobby. The outer handler's use of the first member for local-versus-remote classification and other multiplayer issues are being audited separately. Live tests with several clients, simultaneous changes to settings and Ready, and transitions to a saved-game lobby are still needed.

[Register, stack and ownership contract](Multiplayer_Roster.md#member-updates-and-cached-roster) · [Hook plan](../src/fixes/multiplayer_member_batch/module.cpp).

---

<a name="deutsch"></a>

# Multiplayer Member-Batch-Fix (2024)

Status: implementiert und automatisiert getestet; praktischer Mehrclient-Test ausstehend. Standardmaessig AUS. Das bestehende Paket out/multiplayer-diagnostics wurde nicht veraendert.

Die 2024-CrossplayProxy-DLL verarbeitet in einem PFLobbyUpdatedStateChange nur den ersten geaenderten Member. Der Fix wiederholt den vorhandenen Memberblock fuer alle Eintraege und setzt anschliessend die normale Einstellungen-/Ready-/ELO-Verarbeitung einmal fort. Keine Mutation des SDK-Ereignisses und keine zusaetzlichen Lobby-Benachrichtigungen durch diesen Hook.

Opt-in in einer eigens dafuer verwendeten RoNFixes-Konfiguration:

    [fixes]
    setupwin_save_load=false
    multiplayer_diagnostics=true
    multiplayer_apply=false
    multiplayer_member_batch=true

Diese Option ist im neu gebauten RoNFixes verfuegbar, nicht in der unveraenderten ausgelieferten mpdiag2-DLL. Zum Ausschalten multiplayer_member_batch=false setzen und das Spiel neu starten. Kein Hot-Unload.

Runtime verlangt die bekannte 2024-EXE und die passende CrossplayProxy-DLL mit vollem SHA-256, GUID und Age. Der ganze ersetzte Block wird vor Installation bytegenau geprueft. Diagnose und Reparatur werden gemeinsam auf Ueberlappung geprueft; Fehler rollen die installierten Hooks zurueck.

Nachweise: 576 kombinierte Original-/Hookfaelle fuer Memberzahlen0..8, acht Reihenfolgen und vier private/Suchattribut-Differenzkombinationen. Originaler Auswahlblock und originaler Ready/ELO-Entscheidungsblock werden ausgefuehrt; SDK, Container und konkrete Ready/ELO-Effekte sind Messstubs. 32 Ausnahmepositionsfaelle verwenden originalen EH-Rahmen und Unwinddaten; Get/Add-Ausnahmen werden korrekt weitergereicht und vorhandene Objekte aufgeraeumt. Gesamte Testsuite: zehn Tests bestanden.

Grenzen: kein Nachweis einer Reparatur der F3/C9-Host-Neuerstellungsblockade. Die Selbst-/Fremdzuordnung anhand des ersten Members im aeusseren Handler und weitere Multiplayerfehler werden separat auditiert. Die Tests ersetzen keinen Mehrclient-Spieltest mit gleichzeitigen Einstellungen, Ready-Aenderungen und Savegame-Lobbywechsel.

[Register-, Stack- und Besitzvertrag](Multiplayer_Roster.md#mitglieder-updates-und-gespeicherter-listenstand) · [Hookplan](../src/fixes/multiplayer_member_batch/module.cpp).
