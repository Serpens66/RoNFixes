[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Object-mask damage factors in EE June 2024

Enable the fix with `object_mask_damage=true` under `[fixes]` in `RoNFixes.ini`. It is off by default and can run alongside `bark_trireme_damage`. The fix is intended for original data and mods that use standard keys such as `Flag_H_OBJMASK_HEAVY_INF`. For tables with precomputed per-target values or custom alias keys, keep the existing setting unless the table's mask values have been checked with the fix. [Game test and matrix](#verification).

## Porting to another mod

[module.cpp](module.cpp) contains a mid-hook for Steam build `14787288`. The bytes at `rise+0x182B6F` must be `50 E8 CB A8 49 00`. Before `push eax; call String::operator+=(const String&)`, `EAX` points to the native XML separator. If its length at `+0x08` is zero, the callback sets `EAX` to a persistent, immutable `String` view of a UTF-16 space. The hook loader then executes both `push eax` and the relocated native call. The native call copies the space into the destination string. The subsequent native space replacement produces the underscore. Before installation, the loader verifies the full EXE identity (SHA-256, PE32 and CodeView GUID/Age) against the [shared build check](https://github.com/Serpens66/RONModBase/blob/main/src/game/ee2024/build.hpp) and checks the hook bytes. The bootstrap installs the hook before game code runs. The literal view remains valid until process exit. Verify the RVA and `String` layout again for another build.

This INI isolates the fix from other configurable RoNFixes modules. The launcher restart adapter is part of the bootstrap.

```ini
[fixes]
setupwin_save_load=false
multiplayer_tick_wrap=false
farther_zoom=false
object_mask_damage=true
```

## Verification

Compare three fresh processes, each with a local package containing only `Data/balance.xml`. For the control launch without the fix and the launch with `object_mask_damage`, use the same byte-identical EE 2024 file. For the third launch, leave the fix off and use a test copy where `(?<=Flag_[A-Z1-6])_(?=OBJMASK_)` is replaced with an empty string. In the verified original file, this affects 9,344 occurrences across the row and attribute names for all 32 masks. The XML entry values stay the same.

Read the [damage matrix](../bark_trireme_damage/README.md#verification) in the menu and the first solo match. For Archers (ID `171`) → Hoplites (ID `132`), the control gives 290%, while the fix and the XML comparison each give 246%. The latter two runs match across all 243,049 matrix values. Another launch with both damage fixes confirmed 246% for Archers → Hoplites and 100% for Bark → Dromon. Multiplayer and matrices already stored in saves require separate tests.

---

<a name="deutsch"></a>

# Objektmasken-Schadensfaktoren in EE Juni 2024

`object_mask_damage=true` unter `[fixes]` in `RoNFixes.ini` aktiviert den Fix. Der Schalter ist standardmäßig aus und kann gemeinsam mit `bark_trireme_damage` verwendet werden. Der Fix ist für Originaldaten und Mods mit regulären `Flag_H_OBJMASK_HEAVY_INF`-Schlüsseln gedacht. Wer eine ausgerechnete Tabelle mit Einzelwerten oder eigene Alias-Schlüssel verwendet, sollte für diese Tabelle bei der bisherigen Einstellung bleiben, sofern deren Maskenwerte nicht für den Fix geprüft wurden. [Spieltest und Matrix](README.md#nachweis).

## In einen anderen Mod übernehmen

[module.cpp](module.cpp) enthält einen Mid-Hook für Steam-Build `14787288`. An `rise+0x182B6F` müssen die Bytes `50 E8 CB A8 49 00` stehen. Vor `push eax; call String::operator+=(const String&)` zeigt `EAX` auf den nativen XML-Trenner. Falls dessen Länge bei `+0x08` null ist, setzt der Callback `EAX` auf eine persistente, unveränderliche `String`-Ansicht eines UTF-16-Leerzeichens. Der Hook-Loader führt anschließend sowohl `push eax` als auch den verlegten nativen Aufruf aus. Der native Aufruf kopiert das Leerzeichen in die Zielzeichenkette. Das anschließende native Ersetzen von Leerzeichen ergibt den Unterstrich. Der Loader prüft vor der Installation die vollständige EXE-Identität (SHA-256, PE32 und CodeView-GUID/Age) anhand der [gemeinsamen Buildprüfung](https://github.com/Serpens66/RONModBase/blob/main/src/game/ee2024/build.hpp) und die Hook-Bytes. Der Bootstrap installiert vor Spielcodeausführung. Die Literalansicht bleibt bis Prozessende gültig. Bei einem anderen Build sind RVA und `String`-Layout neu zu prüfen.

Diese INI isoliert den Fix von anderen konfigurierbaren RoNFixes-Modulen. Der Launcher-Neustartadapter gehört zum Bootstrap.

```ini
[fixes]
setupwin_save_load=false
multiplayer_tick_wrap=false
farther_zoom=false
object_mask_damage=true
```

## Nachweis

Vergleiche drei neue Prozesse mit je einem aktiven lokalen Paket, das nur `Data/balance.xml` enthält. Verwende für den Kontrollstart ohne Fix und für den Start mit `object_mask_damage` dieselbe bytegleiche Datei aus EE 2024. Verwende im dritten Prozess ohne Fix eine Testkopie, in der `(?<=Flag_[A-Z1-6])_(?=OBJMASK_)` durch den leeren Text ersetzt wurde. In der geprüften Originaldatei betrifft das 9.344 Vorkommen in den Zeilen- und Attributnamen aller 32 Masken. Die Werte der XML-Einträge bleiben dabei gleich.

Lies die [Schadensmatrix](../bark_trireme_damage/README.md#nachweis) im Menü und in der ersten Solo-Partie. Für Archers (ID `171`) → Hoplites (ID `132`) ergibt der Kontrollstart 290 %, während der Fix und die XML-Gegenprobe jeweils 246 % ergeben. Diese beiden Läufe stimmen in allen 243.049 Matrixwerten überein. Ein weiterer Start mit beiden Schadensfixes bestätigte 246 % für Archers → Hoplites und 100 % für Bark → Dromon. Für Multiplayer und bereits gespeicherte Matrizen sind eigene Prüfungen erforderlich.
