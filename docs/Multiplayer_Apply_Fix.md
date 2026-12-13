[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Multiplayer: Apply remains available while changes are pending

`multiplayer_apply` is an experimental fix for EE 2024. It is off when not set; the shipped `RoNFixes.ini` enables it. The original code mixed up AND and OR when clearing one player's change marker. It disabled Apply even if other player or game settings were still pending, while Ready stayed locked. The fix preserves the current Apply state in that case and lets timers already in progress finish. When all markers are clear, the original code path runs.

An isolated regression test runs the game's original machine code with external UI effects replaced. Of 4,096 combinations, 1,024 incorrectly disabled Apply without the fix. The actual MidHook eliminated those incorrect deactivations. The test also covered invalid slot numbers, preservation of other markers, mismatched hook bytes and rollback. Eight CTests passed. A live test with multiple clients is still pending. This fix leaves the separate F3/C9 lobby creation failure outside its scope.

To enable the fix, set `multiplayer_apply=true` under `[fixes]` in a custom INI. The hook at `rise+0x1AE888` checks the remaining change markers and jumps to the verified original epilogue only if at least one is set. The adapter starts no new timer and sends no additional messages. [Hook plan and implementation](../src/fixes/multiplayer_apply/module.cpp) · [In-game evidence](Multiplayer_Test_Evidence.md#english).

---

<a name="deutsch"></a>

# Multiplayer: Apply bleibt bei ausstehenden Aenderungen verfuegbar

Experimenteller EE2024-Fix `multiplayer_apply`, standardmaessig aus. Behebt eine lokale UND/ODER-Verwechslung: Beim Loeschen eines einzelnen Spieler-Aenderungsmarkers wurde Apply auch deaktiviert, wenn noch andere Spieler- oder Spieleinstellungen ausstanden. Bereit blieb zugleich gesperrt. Der Fix erhaelt in diesem Fall den bisherigen Apply-Zustand; laufende Wartezeiten werden nicht umgangen. Ohne verbleibende Marker bleibt der Originalpfad erhalten.

Isolierter Regressionstest des originalen Maschinen-Codes mit ersetzten externen UI-Effekten:4096 Kombinationen,1024 falsche Deaktivierungen ohne Fix,0 mit realem MidHook. Ungueltige Slotnummern, unveraenderte andere Marker, abweichende Hookbytes und Ruecknahme geprueft. Acht CTests bestanden; keine praktische Mehrclient-Validierung. Dieser Fix behebt nicht die separat nachgewiesene Erstellungsblockade F3/C9.

Zum Aktivieren in einer eigenen INI `multiplayer_apply=true` unter `[fixes]` setzen. Der Hook wird bei `rise+0x1AE888` ausgeführt. Er prüft die verbleibenden Änderungsmarker und springt nur bei einem gesetzten Marker zum verifizierten ursprünglichen Epilog. Der Adapter setzt keinen neuen Timer und sendet nichts zusätzlich. [Hookplan und Implementierung](../src/fixes/multiplayer_apply/module.cpp) · [Laufzeitnachweise](Multiplayer_Test_Evidence.md).
