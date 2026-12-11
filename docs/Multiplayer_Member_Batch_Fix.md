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
