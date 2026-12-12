[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Bark and Trireme in EE June 2024

Enable the fix with `bark_trireme_damage=true` under `[fixes]` in `RoNFixes.ini`. It is off by default and has no fix dependencies. [Game test and matrix](#verification).

## Porting to another mod

The full correction is in [module.cpp](module.cpp). Use its build check and hook description as the basis for your own hook loader. The verified Win32 build is Steam `14787288`. The bytes at `rise+0x261A1A` must be `8b d8 85 db 78 5d` before installation. `EDI` holds the pointer to `ObjectTypeData`, with `TypeData` at the start of the object. `ESI` holds the prerequisite index and `EAX` holds the result of `TypeData::get_preq`. In the documented case, the callback may correct `EAX` from `578` to `572`. It runs before the displaced instructions, which the hook loader must then execute, including the conditional branch.

The game retains ownership of the original type. The callback checks the type ID at `EDI+0x04`, the raw prerequisites at `EDI+0x30` and the age fields of the current `Game`. It retains no object pointer. Before installation, the loader checks the full EXE SHA-256, PE32 and CodeView GUID/Age from the [shared build check](https://github.com/Serpens66/RONModBase/blob/main/src/game/ee2024/build.hpp). The bootstrap installs the hook before game code runs. When porting to another build, verify the hook site, register assignments, type IDs and field offsets against that build's original executable. The callback only writes to the CPU context. The module uses the original `unitrules.xml`, `balance.xml` and ship construction rules.

This INI isolates the fix from other configurable RoNFixes modules. The launcher restart adapter is part of the bootstrap.

```ini
[fixes]
setupwin_save_load=false
multiplayer_tick_wrap=false
farther_zoom=false
bark_trireme_damage=true
```

## Older saved games

The same option can repair the exact vanilla matrix produced by the startup reload bug when it is loaded from a save. It keeps a temporary copy only if the live matrix before loading matches the clean vanilla SHA-256. After a successful load it replaces the saved matrix in memory only if every value matches the reproduced bad vanilla matrix. Both checks require an empty dropdown mod path and ordinary game mode. Other matrix variants, including modified balance data, stay as loaded. The save file is never rewritten by this hook.

The second hook wraps `LoadGame::do_load` at `rise+0x1A6E30`. Its preferred-base bytes are `55 8b ec 51 a1 ec 61 c0 00`. The Windows loader relocates the four-byte operand at `rise+0x1A6E35` to the actual address of the native game pointer slot. The x86 `__thiscall` uses `ECX` for the loader, one pointer argument on the stack, return status in `EAX`, and `ret 4`. A status of zero is the success path. The temporary matrix belongs to the individual invocation and is released on return. On install failure the shared hook transaction rolls back both entry points.

## Verification

Use three fresh processes of the same game build with original data. First launch without a mod or the fix. Next enable a local mod whose only asset is a clearly visible TGA at `art/anim/anim_overlay.tga`. The verified test used an uncompressed 32-bit TGA measuring 1280 × 720 pixels and a uniform colour with an alpha value of 176. Run the same setup again with `bark_trireme_damage` enabled and the other configurable fixes disabled.

Use a debugger in your own test process to read the matrix at `rise+0x812BF4`. It holds 493 × 493 signed little-endian `int16` values. A cell's byte offset is `((attacker ID - 50) * 493 + target ID - 50) * 2`. Bark has ID `323` and Dromon has ID `324`. With the texture and without the fix, Bark → Dromon is 170% in the main menu and the first solo match. The launch without the texture, the second match in the same vanilla process and both matches with the fix give 100%. All 243,049 matrix values match in these cases. A solo game saved with the bad matrix was loaded in two fresh processes without the test texture. Vanilla reloaded all 243,049 bad values. RoNFixes restored the clean matrix. A second save with one extra cell change kept its entire matrix. Both input saves kept their original hashes. Multiplayer and the Workshop trigger require separate tests.

---

<a name="deutsch"></a>

# Bark und Trireme in EE Juni 2024

Der Fix ist in RoNFixes über `bark_trireme_damage=true` unter `[fixes]` in `RoNFixes.ini` aktivierbar. Der Schalter ist standardmäßig aus und braucht keinen anderen Fix. [Spieltest und Matrix](README.md#nachweis).

## In einen anderen Mod übernehmen

Die gesamte Korrektur steckt in [module.cpp](module.cpp). Für einen eigenen Hook-Loader dienen Buildprüfung und Hook-Beschreibung in dieser Datei als Vorlage. Der geprüfte Win32-Build ist Steam `14787288`. Die Bytes `8b d8 85 db 78 5d` an `rise+0x261A1A` müssen vor Installation übereinstimmen. `EDI` enthält den Zeiger auf `ObjectTypeData` mit `TypeData` am Objektanfang, `ESI` den Index der Voraussetzung und `EAX` das Ergebnis von `TypeData::get_preq`. Der Callback darf in dem dokumentierten Fall `EAX` von `578` auf `572` korrigieren. Er läuft vor den verdrängten Instruktionen, die der Hook-Loader anschließend ausführen muss, einschließlich des bedingten Sprungs.

Der originale Typ bleibt Eigentum des Spiels. Der Callback prüft die Typkennung bei `EDI+0x04`, die Rohvoraussetzungen bei `EDI+0x30` und die Altersfelder im aktuellen `Game`. Er behält keinen Objektzeiger. Der Loader prüft vor der Installation den vollständigen EXE-SHA-256, PE32 und CodeView-GUID/Age aus der [gemeinsamen Buildprüfung](https://github.com/Serpens66/RONModBase/blob/main/src/game/ee2024/build.hpp). Installiert wird vor Spielcodeausführung über den Bootstrap. Bei einer Portierung auf einen anderen Build müssen Hook-Stelle, Registerbelegung, Typkennungen und Feldpositionen anhand des konkreten Originals neu geprüft werden. Der Callback schreibt ausschließlich in den CPU-Kontext. `unitrules.xml`, `balance.xml` und die Regeln für den Bau der Schiffe werden vom Modul unverändert verwendet.

Diese INI isoliert den Fix von anderen konfigurierbaren RoNFixes-Modulen. Der Launcher-Neustartadapter gehört zum Bootstrap.

```ini
[fixes]
setupwin_save_load=false
multiplayer_tick_wrap=false
farther_zoom=false
bark_trireme_damage=true
```

## Ältere Spielstände

Derselbe Schalter kann die beim fehlerhaften Startup-Reload entstandene Vanilla-Matrix aus einem Spielstand korrigieren. Er sichert vor dem Laden kurz die laufende Matrix, wenn deren vollständige SHA-256 mit der unveränderten Vanilla-Referenz übereinstimmt. Nach erfolgreichem Laden ersetzt er die gespeicherte Matrix im RAM, wenn alle Werte genau zur reproduzierten fehlerhaften Vanilla-Matrix passen. Beide Prüfungen setzen einen leeren Dropdown-Mod-Pfad und einen normalen Spiellauf voraus. Andere Matrixvarianten, einschließlich geänderter Balancing-Daten, bleiben wie eingelesen. Der Hook schreibt die Spielstandsdatei nie um.

Der zweite Hook umschließt `LoadGame::do_load` bei `rise+0x1A6E30` mit den Bytes `55 8b ec 51 a1 ec 61 c0 00` zur bevorzugten Modulbasis. Windows relokalisiert den vier Byte großen Operanden bei `rise+0x1A6E35` auf die tatsächliche Adresse des nativen Spielzeigers. Der x86-`__thiscall` übergibt den Loader in `ECX` und einen Zeiger auf dem Stack. Null in `EAX` bedeutet Erfolg. Der Callee räumt den Parameter mit `ret 4` ab. Die temporäre Matrix gehört zum einzelnen Aufruf und wird bei der Rückkehr freigegeben. Bei einem Installationsfehler nimmt die gemeinsame Hook-Transaktion beide Einstiegspunkte zurück.

## Nachweis

Verwende drei frische Prozesse desselben Spielbuilds mit Originaldaten. Starte zuerst ohne Mod und ohne Fix. Aktiviere dann eine lokale Mod, die als einzige Ressource eine gut erkennbare TGA unter `art/anim/anim_overlay.tga` enthält. Der bestätigte Test nutzte eine unkomprimierte 32-Bit-TGA mit 1280 × 720 Pixeln und einem einheitlichen Farbton bei Alpha 176. Wiederhole denselben Start anschließend mit aktiviertem `bark_trireme_damage` und den übrigen auswählbaren Fixes deaktiviert.

Lies im Modultest mit einem Debugger die Matrix an `rise+0x812BF4` im eigenen Testprozess. Sie enthält 493 × 493 vorzeichenbehaftete Little-Endian-`int16`-Werte. Der Byteoffset einer Zelle ist `((Angreifer-ID - 50) * 493 + Ziel-ID - 50) * 2`. Bark hat ID `323`, Dromon `324`. Ohne Fix und mit Textur beträgt Bark → Dromon im Menü und in der ersten Solo-Partie 170 %. Der Start ohne Textur, die zweite Partie desselben Vanilla-Prozesses und beide Partien mit Fix ergeben 100 %. Ihre vollständigen 243.049 Matrixwerte stimmen überein. Ein betroffener Solo-Spielstand wurde in zwei frischen Prozessen ohne Testtextur geladen. Vanilla las alle 243.049 fehlerhaften Werte ein. RoNFixes stellte die Referenzmatrix her. Ein zweiter Spielstand mit einer zusätzlich geänderten Zelle behielt seine vollständige Matrix. Beide Eingabedateien behielten ihre ursprünglichen Hashes. Multiplayer und der Workshop-Auslöser erfordern eigene Prüfungen.
