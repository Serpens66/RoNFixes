# setupwin_save_load: früher nativer Teilnehmercheck

Version 0.2.0, experimenteller Teststand. Der frühe Check korrigiert den nachgewiesenen Ablehnungspfad. Akzeptierte Ladeversuche haben einen eigenen Vertrag.

## Implementiertes Verhalten

- Inline-Wrapper um SetupWin::open_save_game, ausschließlich im Multiplayerkontext wirksam. Ein POD-Kontext auf dem Stack wird über __try/__finally auch beim nativen Exception-Unwind entfernt; ein threadlokaler Vorgänger trennt verschachtelte Aufrufe.
- Mid-Hook am zusammenhängenden Modblock von GameInfo::walk_data. Exakte Aufrufstelle, SetupWin-Elternframe und DataWalk-Argument müssen passen. Metadatenlesen und natives String-/SEH-Aufräumen bleiben erhalten.
- Native Teilnehmerprüfung im Originalframe, einschließlich ursprünglicher Regeln, Namensvergleiche, Flags und Dialoge. Keine eigene Interpretation der erforderlichen Spieler.
- Ablehnung: kein Unload, keine Modaktivitätsänderung, kein Init/Load und keine Grafikumschaltung aus diesem Block. Der Wrapper verwirft den ausstehenden Übergang und der originale Reset folgt.
- Bestehen der Prüfung: Nachholen des vollständigen Modblocks mit eigenem Grafikmodus-Ausgabeplatz. Anschließend läuft die bestehende native Fortsetzung. Deren weitere UI-Lebensdauerfehler sind nicht als behoben behauptet.

## Belegte Grenzen und Tests

Hookpunkte und erwartete Bytes stehen im [Fixmodul](../src/fixes/setupwin_save_load/module.cpp). Die Zustandsführung und nativen Aufrufe sind in den lokalen Headern des Moduls beschrieben. Vor der Aktivierung werden die EXE-Identität und die nach Relokationsnormalisierung berechneten Prüfsummen der abgesicherten nativen Funktionen verglichen. Das Projekt ersetzt keine EXE oder fremde DLL auf Datenträger.

Isolierte Tests prüfen echte x86-Inline-/MidHooks, ein aufrufbares Originaltrampolin, verschachtelte Kontexte, SEH-Unwind und Wiederholung. Eine private relocierte Kopie der geprüften Spiel-EXE dient ausschließlich zum Prüfen aller drei Hookstellen, Byteguards und Rücknahme; kein Spielcode daraus wird ausgeführt. Synthetische native Frames prüfen die exakte Bindung und den Sprung zum originalen Aufräumen.

Instrumentiert bestätigt am 04.10.2026 sind drei Solo-Ablehnungen in zwei Prozessen. Die Läufe zeigen den Originaldialog, OK, vollständigen Reset und den UI-Abschluss vor dem Kinderabbau am Lobbyende. Dump- und Heapbelege bestätigen erhaltene beobachtete ComboBox-Objekte nach dem Reset. Das aktuelle Modpaket blieb null. Das manuelle Beenden gelang nach dem Entfernen relevanter Datenbreakpoints und dem Fortsetzen. Der letzte Lauf stand weiterhin unter WinDbg. Angenommene Multiplayer-Saves, ein Gegenversuch ohne Debugger und Proton bleiben offen. [SetupWin-Fixtures](../tests/save_hook_contract_tests.cpp).
