# Laufzeit und Erweiterungsvertrag

## Bootstrap

Der x86-Starter erstellt ausschließlich seinen eigenen Zielprozess als Debuggee. Er lässt den Windows-Loader laufen und hält die Hauptausführung vor dem PE-Einstieg an. Ein temporäres INT3 wird nach dem Halt vollständig zurückgenommen; EIP und Instruktionscache werden wiederhergestellt. LoadLibraryW und die exportierte Initialisierung laufen auf separaten Bootstrap-Threads, während der Programmeinstieg gesperrt bleibt. Die Adresse des tatsächlichen LoadLibraryW-Moduls wird im Zielprozess per Modulbasis plus Export-RVA ermittelt; gemeinsame ASLR-Basen werden nicht angenommen.

Erst nach Status 0 trennt der Starter die Debug-Verbindung und gibt die Hauptausführung frei. Bei Fehlern beendet er ausschließlich seinen selbst gestarteten Prozess. DllMain installiert keine Hooks. Die initialisierte DLL wird bis Prozessende festgehalten; laufende Hooks werden nicht entladen. Kein Hot-Reload.

Die Bootstrap-Anforderung hat Magic, Version, Größe und begrenzte UTF-16-Pfade. Ergebniswerte: 0 bereit, 10 ungültige Anforderung, 11 unbekannter Build, 12 Konfiguration ungültig, 13 Auditvertrag offen, 14 Hookfehler, 15 interner Fehler. Der Starter selbst liefert 125 für seine Fehler. Bei normalem Ablauf übernimmt er den Exitcode des Spiels.

## Identität und Module

Die Produktions-DLL prüft vollständigen EXE-SHA-256, PE32-Maschine und RSDS-CodeView-GUID/Age. Nur die unter `src/game/ee2024/build.hpp` festgeschriebene Baseline ist zugelassen. Jeder Hook besitzt einen RVA und eine vollständige geprüfte Bytefolge; Adresse = geladene Modulbasis + RVA. Unbekannte Binärdateien erhalten keine Hooks.

Ein `FixModule` hat Kennung, Beschreibung, getrennte Zulässigkeitsprüfung und Hookplan. Die [EXE-Fix-Registry](../src/core/module.cpp) verweist auf unabhängige Implementierungen. Die [Laufzeitintegration](../src/core/runtime.cpp) verbindet zusätzlich Fixes, die eine Bibliothek, einen gemeinsamen Hook oder einen langlebigen Adapter brauchen. Der [Fix-Katalog](Fix_Catalog.md) beschreibt diese Zuordnungen und die INI-Abhängigkeiten. Vor der ersten Änderung werden alle ausgewählten Modulverträge gemeinsam auf Byteabweichungen, Grenzen und Überschneidungen geprüft. Auch der vollständige geprüfte Bereich zählt zur Konflikterkennung, nicht bloß die tatsächlich überschriebene Sprunglänge. Zwei Module benötigen für gemeinsame Stellen einen bewusst entworfenen gemeinsamen Adapter.

Jeder Inline-Hook mit Originalaufruf braucht einen eigenen, zunächst leeren Empfänger für das Trampolin. Der Empfänger lebt mindestens bis zur Rücknahme. Mehrere Hooks dürfen denselben Ersatzcode benutzen, aber ihre Originale nicht in dieselbe Variable schreiben. Andernfalls würde das zuletzt veröffentlichte Trampolin auch von den früheren Hooks aufgerufen. `HookManager` lehnt den Plan vor der Aktivierung ab.

SafetyHook bleibt hinter `HookManager` gekapselt. Hooks werden zunächst deaktiviert erzeugt, einschließlich Instruktionsdecoder und Trampoline. Überschreitet die benötigte Instruktionslänge den geprüften Bereich, wird abgebrochen. Alle Ressourcen werden vor Aktivierung reserviert. Bei Aktivierungsfehlern werden bereits aktivierte Hooks rückwärts deaktiviert, Originalbytes geprüft und der Instruktionscache geleert. Misslingt die Rücknahme, darf der Zielprozess nicht freigegeben werden. Vor Programmeinstieg zerstörte Manager räumen auch erfolgreiche frühere Module auf.

Die gewählte SafetyHook-Revision benutzt unter Windows zeitweilig gesperrte Speicherseiten mit einem Exception-Handler. Sie suspendiert nicht pauschal sämtliche Threads. Ihre eigenen VirtualProtect-Rückgabewerte sind teilweise ungeprüft und sie leert den Instruktionscache nicht selbst. Die gemeinsame Verwaltung ergänzt Cache-Flush, Aktivierungs- und Rücknahmeprüfungen; das ersetzt keinen Plattformnachweis. Aktivierung ist ausschließlich im Bootstrap vorgesehen. Eine Garantie für beliebige parallele Loader-/TLS-Arbeit oder Ressourcenfehler wird daraus nicht abgeleitet.

## Ein weiteres Modul hinzufügen

1. Vanilla-Funktion einschließlich Zuständen, ABI, Lebensdauer, SEH-Aufräumen und Wiedereintritt auditieren. Kurzbeleg und Testgrenzen im jeweiligen Modul dokumentieren.
2. Buildabhängige RVAs, vollständige erwartete Instruktionsbytes, Register/Stapel und Besitz an der Hook-Stelle dokumentieren. Behalte nur von einem Fix verwendete Verträge bei seiner Implementierung. Gemeinsame native Daten und Adapter gehören unter `game/ee2024`.
3. Modul unter `fixes/<kennung>` implementieren. INI-Kennung und Default in `core/config.hpp` aufnehmen. Eigenständige EXE-Hooks über `core/module.cpp` registrieren und zusammengesetzte Hookpläne in `core/runtime.cpp` anbinden. `check` prüft die Zulässigkeit, `hooks` beschreibt den Plan, und `HookManager` installiert ihn.
4. Pro-Ladeversuch-Zustände gehören zum jeweiligen Fix, getrennt nach SetupWin-Instanz und verschachteltem Aufruf. Die Core-Laufzeit stellt keinen globalen Ersatz für unbekannte Vanilla-Verträge bereit.
5. Reproduktion, korrigierten Ablauf, Wiederholung und Rücknahme prüfen. Bei gemeinsam genutzten Stellen die kombinierte Installation prüfen. Dokumentiere den reproduzierbaren Test und seine Grenzen im Modulordner oder in einem Leitfaden dieses Repositories.

Die Test-DLL `RoNFixesProbe.dll` ist ein separates Buildziel mit einem Marker-gesteuerten Testadapter. Diese Zulassung existiert nicht in `RoNFixes.dll`; sie kann keine Spielbaseline autorisieren.

## Additional optional multiplayer proxy fixes

The 2024 runtime accepts multiplayer_member_removed and multiplayer_context_retention in [fixes]. Both default to false. They use the existing exact host/proxy identity checks and the common proxy HookManager transaction. The first fixes local-member classification using entity ID and type contents. The second reserves each expired56-byte callback allocation until process exit to prevent an old SDK context address from matching a later request; callback captures are still destroyed by the native timeout path. Reserved allocations consume56bytes plus allocator overhead per timeout.

These switches are compiled into the development DLL but are not enabled in the diagnostics distribution. Native fixture tests and combined hook installation pass; real Steam multiplayer validation remains outstanding. The creation/close lifecycle bundle is controlled separately by multiplayer_lifecycle (default false).

The lifecycle option installs the complete26-hook creation/close bundle. Before activation it verifies the PlayFab DLL SHA-256, CodeView GUID/age and x86 machine type in addition to the existing game/proxy gates. PFLobbyLeave must resolve to the audited export RVA and match the proxy import slot. The proxy and SDK modules are pinned for process lifetime. The observer is prepared before hooks, binds its owner thread on the first native creation callback, and is retained on successful initialization. Failed installation removes hooks before clearing/destroying the unused observer. This assumes the existing launcher bootstrap before gameplay; hot attachment to an active multiplayer session is not supported.

Six relevant regression targets pass in lifecycle-runtime-ctest.log, including the probe launcher bootstrap. That probe does not activate game hooks: the actual lifecycle runtime path still needs an in-game integration test. Diagnostics distribution remains unchanged.

Lifecycle invariant failures are logged once per affected state as "protection degraded", with component, operation and thread ID. This reports reduced protection without claiming that every installed hook was disabled. The existing failure/forwarding behavior is preserved. Thread binding tests verify one log entry per failed observer, including competing callers.

The optional multiplayer_create_error switch (default false) reports a completed failed lobby creation using the existing localized native popup. It checks both the negative result byte and local completion state4 before redirecting to the audited error block. When diagnostics are also enabled, runtime composes their shared create-result interception into one hook and invokes the diagnostic observer first. The original branch/dialog fixture passes45cases, including incomplete states and observer ordering; real popup rendering and full native cleanup remain outside this fixture. The diagnostics distribution has not been replaced.

The optional multiplayer_session_failure switch (default false) corrects the Party setup failure completion after its existing native cleanup. It changes only Starting(1) to Stopped(0) before native error delivery, matching the existing authentication-failure convention and retaining the reusable PF object. It performs no additional SDK teardown.256original/patched native completion cases pass; configuration tests and combined32proxy-hook installation also pass. SDK fault injection and an actual Steam login retry remain untested. This does not add generation tracking for competing login attempts. The diagnostics distribution remains unchanged.

The optional multiplayer_owner_guard switch (default false) handles the audited PFLobbyGetOwner success-with-null contract. It skips only the owner refresh before any temporary owner string is constructed, reusing the native failed-query continuation. Other lobby processing continues; the previous cached owner is retained. This prevents the null dereference but does not implement full host migration. Eight original/patched native SDK-getter/proxy-consumer cases reproduce the original access violation and verify the guard. Core configuration and combined33proxy-hook installation pass (owner-guard-ctest.log). Real Steam validation remains outstanding; the diagnostics distribution is unchanged.
