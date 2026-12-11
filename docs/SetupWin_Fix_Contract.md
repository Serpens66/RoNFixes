[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# setupwin_save_load and the early native participant check

Version 0.2.0, experimental test build. The early check fixes the observed rejection path. Accepted loads follow a separate contract.

## Implemented behavior

- An inline wrapper around SetupWin::open_save_game runs only in multiplayer. __try/__finally clears a stack-allocated POD context even during native exception unwinding. A thread-local pointer to the previous context separates nested calls.
- A mid-hook covers the contiguous mod block in GameInfo::walk_data. The exact call site, parent SetupWin frame, and DataWalk argument must match. Metadata reads and native string and SEH cleanup still run.
- The native participant check runs in the original frame and keeps the original rules, name comparisons, flags, and dialogs. The game determines which players are required.
- On rejection, the block skips unload, mod activation changes, init and load, and graphics-mode changes. The wrapper discards the pending transition and the original reset runs.
- When the check passes, the wrapper runs the full mod block with its own graphics-mode output slot, then resumes the existing native continuation. UI lifetime problems further along that path remain unverified.

## Verified behavior and test limits

The [fix module](../src/fixes/setupwin_save_load/module.cpp) lists the hook sites and expected bytes. The local headers describe state management and native calls. Before activation, the fix verifies the EXE identity and computes checksums of the protected native functions after normalizing relocations. The game EXE and third-party DLLs remain intact on disk.

Isolated tests cover real x86 inline and mid-hooks, a callable original trampoline, nested contexts, SEH unwinding, and repeated attempts. A private relocated copy of the validated game EXE serves only to check all three hook sites, byte guards, and rollback. The tests execute synthetic native frames to verify exact binding and the jump to the original cleanup.

Instrumented tests on 4 October 2026 confirmed three solo rejections in two processes. The runs show the original dialog, confirmation with OK, a complete reset, and completion of the UI path before child objects were destroyed when the lobby closed. Dump and heap evidence confirmed that the observed ComboBox objects survived the reset. The current mod package remained null. Manual exit succeeded after removing the relevant data breakpoints and resuming execution. The final run still used WinDbg. Accepted multiplayer saves, a control run without a debugger, and Proton remain open. [SetupWin fixtures](../tests/save_hook_contract_tests.cpp).

---

<a name="deutsch"></a>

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
