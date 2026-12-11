# Spielversion, Dateiladen und lokale Mods

RoNFixes unterstützt die x86-Fassung von Rise of Nations Extended Edition, Steam-Build **14787288** (Juni 2024, Version `00.2024.06.2000`). Das Spiel wird über eine eigene Steam-Installation bereitgestellt. Die Produktion prüft vollständige SHA-256, PE-Maschine und CodeView-GUID/Age. Netzwerkmodule haben eigene Identitätsprüfungen. Pfade und Versionsnamen allein bestimmen keine Kompatibilität. [EXE-Identität](../src/game/ee2024/build.hpp) · [Prüfung der geladenen Module](../src/core/runtime.cpp).

## Modstatus beim Start

Die EXE lädt beim Aufbau des frühen Menüs bereits Ressourcen, bevor die spätere Workshop-Initialisierung die gespeicherten Mod-Schalter auswertet. Eine deaktivierte lokale Mod kann deshalb Menü-XML oder eine Textur liefern. Der Hook fordert den vorhandenen Statusleser vor dem Menüaufbau an und verwendet die native Prioritätssortierung. Der spätere Workshop-Abgleich gehört weiterhin dem Spiel. Die Release-Build-Prüfung und die unveränderten Kontrollbytes begrenzen diesen Adapter auf den dokumentierten Ablauf. [Quellen und Hookplan](../src/fixes/local_mod_startup/).

Unter Windows zeigte der deaktivierte Eintrag nach einem Neustart wieder die Original-Menüdateien. Ein separater Workshop-Kontrolllauf lud die freigegebenen Regeln einer aktiven Mod. Eine neue Implementierung kann diese beiden Fälle mit einem klar unterscheidbaren Menübild und einem einzelnen Regelwert prüfen.

## Reload Assets und Nachfolgeprozess

„Reload Assets“ beendet die laufende Spielinstanz und veranlasst einen Neustart. Der Adapter übergibt die native Neustartanforderung an den Launcher, der den nächsten Prozess wieder durch denselben Bootstrap startet. Der Mechanismus beruht auf einer beim eigenen Start bereitgestellten Speicherzuordnung und auf nachgewiesener nativer Bereinigung. Der Exitcode allein löst keinen Neustart aus. [Spieladapter](../src/fixes/game_restart/) · [Launcher](../src/launcher/).

Unter Windows wurde die Folge aus markierter Textur, Neuladen und Umschaltung auf die Originaldateien in einem neuen Prozess beobachtet. Das Ergebnis gilt für den Launcherpfad und den getesteten Build.

## Separates Solo-Skript

Für den BHS-Auswahldialog ist der tatsächliche Eintrag der lokalen Mod maßgeblich. Eine lokale Workshop-ID `0` reicht zur späteren Pfadauflösung nicht aus. Der Hook bindet den gewählten lokalen Pfad während des Listenaufbaus an den Eintrag. Der Kontext beschränkt die Änderung auf den Solo-BHS-Pfad. [Quellen und Hookplan](../src/fixes/local_mod_scripts/).

Der Windows-Spieltest lud ein lokales Skript aus der separaten Skriptauswahl und beobachtete dessen Marker. Zur Gegenprobe lassen sich zwei Pakete mit demselben relativen BHS-Namen und unterschiedlichen sichtbaren Markern verwenden.

## Kamerazoom

Die zusätzliche Stufe ist schon im nativen Kamerapfad vorhanden. `farther_zoom` ersetzt an der überprüften Stelle den engeren nativen Grenzwert `4` durch `3`. Die bereits weitere native Grenze `2` bleibt für die vorhandenen Kameraübergänge gültig. Der Hook benutzt die normale Kamera- und UI-Fortsetzung. Isolierte native Tests und eine Windows-Solo-Schlacht belegten den zusätzlichen Zoomschritt. [Quellen](../src/fixes/farther_zoom/) · [Automatisierter Test](../tests/farther_zoom_tests.cpp).
