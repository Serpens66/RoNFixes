# Festgeschriebene Abhängigkeiten

| Komponente | Stand | Vollständige Git-Revision |
|---|---|---|
| SafetyHook | v0.6.10 | `302d409419bf6c64b142093f44a32bc274865609` |
| Zydis | v4.1.0 | `569320ad3c4856da13b9dbf1f0d9e20bda63870e` |
| Zycore | durch Zydis-Submodul festgeschrieben | `74620eefd233bec20daeb66e78e744ff06e273b7` |

Abruf mit CMake FetchContent; keine unversionierten Branches. Lokale FetchContent-Overrides müssen dieselben Revisionen haben. Der lokale Quellcache ist ignoriert und gehört nicht zum Paket. SafetyHook verwendet die Boost Software License 1.0; Zydis und Zycore verwenden MIT-Lizenzen. Alle werden separat mitgeliefert.

Primärquellen: [SafetyHook](https://github.com/cursey/safetyhook/tree/302d409419bf6c64b142093f44a32bc274865609), [Zydis](https://github.com/zyantific/zydis/tree/569320ad3c4856da13b9dbf1f0d9e20bda63870e), [Zycore](https://github.com/zyantific/zycore-c/tree/74620eefd233bec20daeb66e78e744ff06e273b7).

Gezielte Quellenprüfung: InlineHook/MidHook-Erzeugung, deaktivierter Start, Enable/Disable, Originalbytes, x86-Registerkontext und Windows-Seitenschutz. Dies ist kein vollständiger Audit der Bibliotheken. Die Einschränkungen des Windows-Trapping stehen in Architecture.md. Proton-Kompatibilität ist nicht durch die Bibliotheksbeschreibung bewiesen.
