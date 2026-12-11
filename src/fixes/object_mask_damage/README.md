# Objektmasken-Schadensfaktoren in EE Juni 2024

`object_mask_damage=true` unter `[fixes]` in `RoNFixes.ini` aktiviert den Fix. Der Schalter ist standardmäßig aus und kann gemeinsam mit `bark_trireme_damage` verwendet werden. Der Fix ist für Originaldaten und Mods mit regulären `Flag_H_OBJMASK_HEAVY_INF`-Schlüsseln gedacht. Wer eine ausgerechnete Tabelle mit Einzelwerten oder eigene Alias-Schlüssel verwendet, sollte für diese Tabelle bei der bisherigen Einstellung bleiben, sofern deren Maskenwerte nicht für den Fix geprüft wurden. [Spieltest und Matrix](README.md#nachweis).

## In einen anderen Mod übernehmen

[module.cpp](module.cpp) enthält einen Mid-Hook für Steam-Build `14787288`. An `rise+0x182B6F` müssen die Bytes `50 E8 CB A8 49 00` stehen. Vor `push eax; call String::operator+=(const String&)` zeigt `EAX` auf den nativen XML-Trenner. Falls dessen Länge bei `+0x08` null ist, setzt der Callback `EAX` auf eine persistente, unveränderliche `String`-Ansicht eines UTF-16-Leerzeichens. Der Hook-Loader führt anschließend sowohl `push eax` als auch den verlegten nativen Aufruf aus. Der native Aufruf kopiert das Leerzeichen in die Zielzeichenkette. Das anschließende native Ersetzen von Leerzeichen ergibt den Unterstrich. Der Loader prüft vor der Installation die vollständige EXE-Identität (SHA-256, PE32 und CodeView-GUID/Age) anhand der [gemeinsamen Buildprüfung](../../game/ee2024/build.hpp) und die Hook-Bytes. Der Bootstrap installiert vor Spielcodeausführung. Die Literalansicht bleibt bis Prozessende gültig. Bei einem anderen Build sind RVA und `String`-Layout neu zu prüfen.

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
