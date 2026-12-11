# Bark und Trireme in EE Juni 2024

Der Fix ist in RoNFixes über `bark_trireme_damage=true` unter `[fixes]` in `RoNFixes.ini` aktivierbar. Der Schalter ist standardmäßig aus und braucht keinen anderen Fix. [Spieltest und Matrix](README.md#nachweis).

## In einen anderen Mod übernehmen

Die gesamte Korrektur steckt in [module.cpp](module.cpp). Für einen eigenen Hook-Loader dienen Buildprüfung und Hook-Beschreibung in dieser Datei als Vorlage. Der geprüfte Win32-Build ist Steam `14787288`. Die Bytes `8b d8 85 db 78 5d` an `rise+0x261A1A` müssen vor Installation übereinstimmen. `EDI` enthält den Zeiger auf `ObjectTypeData` mit `TypeData` am Objektanfang, `ESI` den Index der Voraussetzung und `EAX` das Ergebnis von `TypeData::get_preq`. Der Callback darf in dem dokumentierten Fall `EAX` von `578` auf `572` korrigieren. Er läuft vor den verdrängten Instruktionen, die der Hook-Loader anschließend ausführen muss, einschließlich des bedingten Sprungs.

Der originale Typ bleibt Eigentum des Spiels. Der Callback prüft die Typkennung bei `EDI+0x04`, die Rohvoraussetzungen bei `EDI+0x30` und die Altersfelder im aktuellen `Game`. Er behält keinen Objektzeiger. Der Loader prüft vor der Installation den vollständigen EXE-SHA-256, PE32 und CodeView-GUID/Age aus der [gemeinsamen Buildprüfung](../../game/ee2024/build.hpp). Installiert wird vor Spielcodeausführung über den Bootstrap. Bei einer Portierung auf einen anderen Build müssen Hook-Stelle, Registerbelegung, Typkennungen und Feldpositionen anhand des konkreten Originals neu geprüft werden. Der Callback schreibt ausschließlich in den CPU-Kontext. `unitrules.xml`, `balance.xml` und die Regeln für den Bau der Schiffe werden vom Modul unverändert verwendet.

Diese INI isoliert den Fix von anderen konfigurierbaren RoNFixes-Modulen. Der Launcher-Neustartadapter gehört zum Bootstrap.

```ini
[fixes]
setupwin_save_load=false
multiplayer_tick_wrap=false
farther_zoom=false
bark_trireme_damage=true
```

## Nachweis

Verwende drei frische Prozesse desselben Spielbuilds mit Originaldaten. Starte zuerst ohne Mod und ohne Fix. Aktiviere dann eine lokale Mod, die als einzige Ressource eine gut erkennbare TGA unter `art/anim/anim_overlay.tga` enthält. Der bestätigte Test nutzte eine unkomprimierte 32-Bit-TGA mit 1280 × 720 Pixeln und einem einheitlichen Farbton bei Alpha 176. Wiederhole denselben Start anschließend mit aktiviertem `bark_trireme_damage` und den übrigen auswählbaren Fixes deaktiviert.

Lies im Modultest mit einem Debugger die Matrix an `rise+0x812BF4` im eigenen Testprozess. Sie enthält 493 × 493 vorzeichenbehaftete Little-Endian-`int16`-Werte. Der Byteoffset einer Zelle ist `((Angreifer-ID - 50) * 493 + Ziel-ID - 50) * 2`. Bark hat ID `323`, Dromon `324`. Ohne Fix und mit Textur beträgt Bark → Dromon im Menü und in der ersten Solo-Partie 170 %. Der Start ohne Textur, die zweite Partie desselben Vanilla-Prozesses und beide Partien mit Fix ergeben 100 %. Ihre vollständigen 243.049 Matrixwerte stimmen überein. Für Multiplayer, den Workshop-Auslöser und bereits gespeicherte Matrizen sind eigene Prüfungen erforderlich.
