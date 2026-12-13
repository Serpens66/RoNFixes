[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Game version, asset loading, and local mods

RONModBase owns the [game identity and local mod compatibility](https://github.com/Serpens66/RONModBase/blob/main/docs/Game_Build_And_Local_Mods.md#english) checks. RoNFixes verifies the gameplay modules it changes. [Multiplayer DLL validation](../src/fixes/multiplayer_fixes/plugin.cpp).

## Camera zoom

The extra step already exists in the native camera code. With the shared RONModBase service, `farther_zoom` requests level `3` for the tighter native limit. The wider native limit of `2` is retained and another mod may request it for both camera modes. Older hosts use the standalone hook. [Source](../src/fixes/farther_zoom/) · [Standalone hook test](../tests/farther_zoom_tests.cpp).

Native plugins can register a camera policy in startup and query the effective limit after bootstrap. The legacy `RoNFixesRequestCameraZoomV1(1)` still reports the status of `farther_zoom`. An early-loading proxy needs an explicit choice of owner before installing its own zoom patch. [Shared camera service](https://github.com/Serpens66/RONModBase/blob/main/docs/Camera_Zoom.md#english)

---

<a name="deutsch"></a>

# Spielversion, Dateiladen und lokale Mods

RONModBase prüft [Spielversion und lokale Mod-Kompatibilität](https://github.com/Serpens66/RONModBase/blob/main/docs/Game_Build_And_Local_Mods.md#deutsch). RoNFixes prüft die Spielmodule, in die es eingreift. [Prüfung der Multiplayer-DLLs](../src/fixes/multiplayer_fixes/plugin.cpp).

## Kamerazoom

Die zusätzliche Stufe ist schon im nativen Kamerapfad vorhanden. Mit dem gemeinsamen RONModBase-Dienst fordert `farther_zoom` Stufe `3` für die engere native Grenze an. Die weitere native Grenze `2` bleibt gültig und ein anderer Mod kann sie für beide Kameramodi anfordern. Ältere Hosts verwenden den eigenständigen Hook. [Quellen](../src/fixes/farther_zoom/) · [Test des eigenständigen Hooks](../tests/farther_zoom_tests.cpp).

Native Plugins können beim Start eine Kameragrenze anfordern und die wirksame Grenze nach dem Bootstrap abfragen. `RoNFixesRequestCameraZoomV1(1)` meldet weiterhin den Status von `farther_zoom`. Ein früh geladener Proxy muss den Besitzer vor der Installation eines eigenen Zoompatches per Profil festlegen. [Gemeinsamer Kameradienst](https://github.com/Serpens66/RONModBase/blob/main/docs/Camera_Zoom.md#deutsch)
