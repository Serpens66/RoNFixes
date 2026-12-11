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
