[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Game version, asset loading, and local mods

RONModBase owns the [game identity and local mod compatibility](https://github.com/Serpens66/RONModBase/blob/main/docs/Game_Build_And_Local_Mods.md#english) checks. RoNFixes verifies the gameplay modules it changes. [Multiplayer DLL validation](../src/fixes/multiplayer_fixes/plugin.cpp).

## Camera zoom

The extra step already exists in the native camera code. `farther_zoom` changes the tighter native limit from `4` to `3` at the validated hook site. The existing wider limit of `2` still applies to the native camera transitions that use it. The hook resumes normal camera and UI processing. Isolated native tests and a Windows solo battle verified the additional step. [Source](../src/fixes/farther_zoom/) · [Automated test](../tests/farther_zoom_tests.cpp).

A native mod can request one extra step through `RoNFixesRequestCameraZoomV1(1)`. Resolve the export from the already loaded `RONModBase.dll` and call it after bootstrap. `RF_FEATURE_ACTIVE` confirms RoNFixes owns the extension for this process. A disabled or missing service leaves the decision to the mod's standalone profile. An early-loading proxy needs an explicit choice of owner before installing its own zoom patch. [C header](https://github.com/Serpens66/RONModBase/blob/main/include/RoNFixes/camera_zoom.h)

---

<a name="deutsch"></a>

# Spielversion, Dateiladen und lokale Mods

RONModBase prüft [Spielversion und lokale Mod-Kompatibilität](https://github.com/Serpens66/RONModBase/blob/main/docs/Game_Build_And_Local_Mods.md#deutsch). RoNFixes prüft die Spielmodule, in die es eingreift. [Prüfung der Multiplayer-DLLs](../src/fixes/multiplayer_fixes/plugin.cpp).

## Kamerazoom

Die zusätzliche Stufe ist schon im nativen Kamerapfad vorhanden. `farther_zoom` ersetzt an der überprüften Stelle den engeren nativen Grenzwert `4` durch `3`. Die bereits weitere native Grenze `2` bleibt für die vorhandenen Kameraübergänge gültig. Der Hook benutzt die normale Kamera- und UI-Fortsetzung. Isolierte native Tests und eine Windows-Solo-Schlacht belegten den zusätzlichen Zoomschritt. [Quellen](../src/fixes/farther_zoom/) · [Automatisierter Test](../tests/farther_zoom_tests.cpp).

Ein nativer Mod kann eine zusätzliche Zoomstufe über `RoNFixesRequestCameraZoomV1(1)` anfragen. Dazu den Export aus der geladenen `RONModBase.dll` beziehen und nach dem Bootstrap aufrufen. `RF_FEATURE_ACTIVE` bestätigt, dass RoNFixes die Erweiterung in diesem Prozess bereitstellt. Für einen deaktivierten oder fehlenden Dienst gilt das eigenständige Profil des Mods. Ein früh geladener Proxy muss den Eigentümer vor der Installation seines eigenen Zoompatches per Profil festlegen. [C-Header](https://github.com/Serpens66/RONModBase/blob/main/include/RoNFixes/camera_zoom.h)
