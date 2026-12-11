[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Testing and release validation

RoNFixes targets Win32 with MSVC, C++23, and RelWithDebInfo. The launcher checks binary identity and installs hooks before the game's first instruction. Builds and tests start dedicated test programs and leave installed game files untouched.

## Test profiles

From the source directory, run the following commands.

```powershell
cmake --preset windows-x86
cmake --build --preset windows-x86
ctest --preset windows-x86 --output-on-failure
```

The default build registers standalone tests that require no Steam files. The suite covers configuration, PE identity, Win32 arguments, real inline and mid-hooks on test functions, complete byte guards, overlap detection, and rollback after simulated partial activation. The bootstrap test uses a dedicated test program and probe DLL.

Optional CMake configuration variables are listed below.

| Cache variable | Expected input and coverage |
| --- | --- |
| `RONFIXES_GAME_DIR` | Path to your unmodified installation containing `riseofnations.exe` and the matching DLLs from Steam build `14787288`. Tests check binary identity and can use a module loaded locally or mapped into test memory. |
| `RONFIXES_NATIVE_FIXTURE_DIR` | Optional directory with separately supplied native fixtures for the relevant research tests. The standard checkout and normal gameplay work without it. |
| `RONFIXES_PYTHON` | Optional path to the Python interpreter for additional wrapper and bootstrap tests. |

```powershell
cmake --preset windows-x86 -DRONFIXES_GAME_DIR="D:/Games/Rise of Nations"
cmake --build --preset windows-x86
ctest --preset windows-x86 -N
ctest --preset windows-x86 --output-on-failure
```

`ctest -N` lists the tests registered in the current build. After configuring, run an individual group with `ctest --preset windows-x86 -L game` or `ctest --preset windows-x86 -L native-fixture`. The historical full lab run and the default local run can have different test counts. Native fixtures execute only the defined original code paths. Depending on the fixture, controlled stubs replace UI, SDK, or allocator boundaries.

## Proton infrastructure test

Extract the installed build on Linux and use your existing Steam Proton prefix. Set this temporary launch option.

```text
python3 "/absolute/path/to/install/tests/proton_smoke.py" %command%
```

The test launches `RoNFixesFixture.exe` with the separate probe DLL under Proton and verifies that the arguments reach the test program. Expect `READY hooks=1`, `INITIALIZATION_STATUS=0`, `APPLICATION_RELEASED`, `APPLICATION_EXIT=0`, and the hook value 77. Remove the launch option afterwards. A live lobby and a game under Proton require separate tests.

## Save-loading fix

`save_attempt_scope` checks nested x86 thiscall invocations, native exception propagation, and context cleanup. `save_hook_contracts` requires the validated local EXE and checks complete guards, all three hook sites, and rollback on a relocated copy. Instrumented Windows runs observed the rejection dialog and a full reset three times. Accepted multiplayer saves and repeated mod transitions have their own test conditions. [Contract and observed limits](SetupWin_Fix_Contract.md#english).

## Receiving multiplayer descriptions (2026-10-05)

The original native receiver passes 180 bytes to the conversion routine for the 512-byte `mod_desc` and scenario description fields. Four validated EXE mid-hooks correct the capacity for the current and previous state. Tests cover up to 511 bytes of ASCII, multibyte UTF-8, guard mutations, and rollback. The separate name fields are 180 bytes. [EXE adapter](../src/fixes/multiplayer_mod_description/module.cpp) · [Test](../tests/mod_description_tests.cpp).

### Routing private multiplayer descriptions (EE 2024)

At proxy RVA `0xCDA7`, the proxy adapter routes the exact UTF-16 key `mod_desc` to the intended private lobby path. The native routing and rollback test distinguishes the key from strings with the same prefix. Receive capacity and proxy routing have separate tests. Long descriptions still need live server and UI verification. [Proxy adapter](../src/fixes/multiplayer_mod_description/routing.cpp).

## Multiplayer regression coverage

The full lab run passed 173 serial CTests using locally supplied original binaries and native test data. A core regression test confirms that the hook manager rejects two hook sites sharing the same original trampoline slot before activation. The CNG object buffer remains alive until after `BCryptDestroyHash`. [Windows API contract](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptcreatehash#parameters).

| Test | Checked failure path |
| --- | --- |
| `multiplayer_creation_rollback_controller` | A callback revokes ownership. Completion and a subsequent request leave the retired service memory untouched. |
| `multiplayer_rejoin_first_owner` | On first entry, only the selected thread creates the tracking structure. |
| `multiplayer_admission_native_recovery` | Allocation failures before notification preserve the original native exception. |
| `multiplayer_codec_receive_search` | A marked property that exceeds the length limit reports one error and preserves the previous list. A corrected retry publishes a new result. |
| `multiplayer_diagnostic_contracts` | Join diagnostics distinguish owner, non-owner, and an unavailable identity comparison. |

The combined local Windows bootstrap, earlier two-PC lobby tests, and isolated member fixtures each cover different paths. [Runtime evidence and limits](Multiplayer_Test_Evidence.md#english) · [Fix catalog](Fix_Catalog.md#english).

---

<a name="deutsch"></a>

# Prüfung und Freigabe

RoNFixes zielt auf Win32 mit MSVC, C++23 und RelWithDebInfo. Der Launcher prüft die Binäridentität und setzt Hooks vor dem ersten Spielcode. Die Builds und Tests starten eigene Testprogramme und verändern keine installierten Spieldateien.

## Prüfprofile

Im Quellverzeichnis:

```powershell
cmake --preset windows-x86
cmake --build --preset windows-x86
ctest --preset windows-x86 --output-on-failure
```

Der Standard registriert selbstständige Tests ohne Steam-Dateien. Die Suite prüft unter anderem Konfiguration, PE-Identität, Win32-Argumente, echte Inline- und Mid-Hooks an Testfunktionen, vollständige Byteguards, Überschneidungen und Rücknahme nach simulierter Teilaktivierung. Der Bootstrap-Test verwendet ein eigenes Testprogramm mit einer dafür erstellten Probe-DLL.

Weitere Profile bei der CMake-Konfiguration:

| Cache-Variable | Erwartete Eingabe und Abdeckung |
| --- | --- |
| `RONFIXES_GAME_DIR` | Ordner der eigenen unveränderten Installation mit `riseofnations.exe` und den zugehörigen DLLs von Steam-Build `14787288`. Die Tests prüfen die Identität und verwenden beispielsweise ein lokal geladenes oder in Testspeicher abgebildetes Modul. |
| `RONFIXES_NATIVE_FIXTURE_DIR` | Optionaler Ordner mit separat vorliegenden nativen Testdaten für die betreffenden Forschungstests. Der Standard-Checkout und der Spielbetrieb benötigen ihn nicht. |
| `RONFIXES_PYTHON` | Optionaler Pfad zum Python-Interpreter für zusätzliche Wrapper- und Bootstrap-Tests. |

```powershell
cmake --preset windows-x86 -DRONFIXES_GAME_DIR="D:/Spiele/Rise of Nations"
cmake --build --preset windows-x86
ctest --preset windows-x86 -N
ctest --preset windows-x86 --output-on-failure
```

`ctest -N` zeigt den im aktuellen Build registrierten Umfang. Nach der Konfiguration lassen sich die Gruppen mit `ctest --preset windows-x86 -L game` und `ctest --preset windows-x86 -L native-fixture` gezielt ausführen. Der historische vollständige Laborlauf und der lokale Standardlauf können verschiedene Testanzahlen haben. Native Fixture-Tests führen nur ihre definierten Originalpfade aus. An Schnittstellen zu UI, SDK oder Allokatoren stehen je nach Fixture kontrollierte Ersatzfunktionen.

## Proton-Infrastrukturtest

Die installierte Ausgabe auf Linux entpacken und Steams vorhandenes Proton-Präfix verwenden. Temporäre Startoption:

```text
python3 "/absoluter/Pfad/zur/Ausgabe/tests/proton_smoke.py" %command%
```

Der Test startet `RoNFixesFixture.exe` unter Proton mit der separaten Probe-DLL und überprüft die weitergereichten Testargumente. Erwartet werden `READY hooks=1`, `INITIALIZATION_STATUS=0`, `APPLICATION_RELEASED` und `APPLICATION_EXIT=0` sowie Hookwert 77. Entferne danach die Startoption. Eine echte Lobby und eine Partie unter Proton sind separate Prüfungen.

## Spielstand-Fix

`save_attempt_scope` prüft verschachtelte x86-Thiscall-Aufrufe, native Ausnahmeweitergabe und die anschließende Rücknahme des Kontextes. `save_hook_contracts` benötigt die geprüfte lokale EXE und kontrolliert vollständige Guards, alle drei Eingriffspunkte und Rollback an einer umadressierten Kopie. Instrumentierte Windows-Läufe belegten dreimal den Ablehnungsdialog und einen vollständigen Reset. Angenommene Multiplayer-Saves und mehrfache Modübergänge haben eigene Testbedingungen. [Vertrag und beobachtete Grenzen](SetupWin_Fix_Contract.md).

## Multiplayer description receive capacity (2026-10-05)

Die native Empfangsroutine übergibt ursprünglich 180 Byte an die Konvertierung der 512-Byte-Felder `mod_desc` und Szenariobeschreibung. Vier geprüfte EXE-Mid-Hooks ändern die Kapazität für Gegenwarts- und Vorzustand. Die getesteten Fälle umfassen bis zu 511 Byte ASCII, Mehrbyte-UTF-8, Guard-Mutationen und Rollback. Die 180-Byte-Namensfelder sind separat. [EXE-Adapter](../src/fixes/multiplayer_mod_description/module.cpp) · [Test](../tests/mod_description_tests.cpp).

### Multiplayer description private routing (EE2024)

Der Proxy-Adapter führt den exakten UTF-16-Schlüssel `mod_desc` bei Proxy-RVA `0xCDA7` in den vorgesehenen privaten Lobby-Pfad. Der native Ableitungs- und Rollback-Test unterscheidet den Schlüssel von gleich beginnenden Werten. Die Empfangskapazität und das Proxy-Routing haben getrennte Prüffälle. Live-Server- und UI-Nachweise mit langen Beschreibungen bleiben offen. [Proxy-Adapter](../src/fixes/multiplayer_mod_description/routing.cpp).

## Detailprüfung der Multiplayer-Fixes

Der vollständige Laborlauf mit lokal bereitgestellten Originaldaten und zusätzlichen nativen Testdaten bestand 173 serielle CTests. Der Core-Regressionsfall verifiziert, dass zwei Hook-Stellen mit demselben Speicherplatz für das Originaltrampolin vor Aktivierung abgewiesen werden. Der CNG-Zustandspuffer lebt bis nach `BCryptDestroyHash`. [Windows-Vertrag](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptcreatehash#parameters).

| Test | Geprüfter Fehlerpfad |
| --- | --- |
| `multiplayer_creation_rollback_controller` | Ein Rückruf entzieht die Besitzberechtigung. Der Abschluss und eine weitere Anfrage lassen den stillgelegten Service-Speicher unangetastet. |
| `multiplayer_rejoin_first_owner` | Nur der ausgewählte der zwei Threads legt beim ersten Einstieg die Tracking-Struktur an. |
| `multiplayer_admission_native_recovery` | Allokationsfehler vor der Benachrichtigung verdrängen die ursprüngliche native Ausnahme nicht. |
| `multiplayer_codec_receive_search` | Eine markierte Property oberhalb der Längengrenze erzeugt einen einzelnen Fehler und erhält die alte Liste. Ein korrigierter Folgeversuch veröffentlicht. |
| `multiplayer_diagnostic_contracts` | Die Join-Diagnose unterscheidet Owner, Nicht-Owner und einen nicht verfügbaren Identitätsvergleich. |

Der kombinierte lokale Windows-Bootstrap, frühere Lobby-Tests auf zwei PCs und die isolierten Mitglieder-Fixtures decken jeweils eigene Abläufe ab. [Laufzeitnachweise und Grenzen](Multiplayer_Test_Evidence.md) · [Fix-Katalog](Fix_Catalog.md).
