# Multiplayer: Apply bleibt bei ausstehenden Aenderungen verfuegbar

Experimenteller EE2024-Fix `multiplayer_apply`, standardmaessig aus. Behebt eine lokale UND/ODER-Verwechslung: Beim Loeschen eines einzelnen Spieler-Aenderungsmarkers wurde Apply auch deaktiviert, wenn noch andere Spieler- oder Spieleinstellungen ausstanden. Bereit blieb zugleich gesperrt. Der Fix erhaelt in diesem Fall den bisherigen Apply-Zustand; laufende Wartezeiten werden nicht umgangen. Ohne verbleibende Marker bleibt der Originalpfad erhalten.

Isolierter Regressionstest des originalen Maschinen-Codes mit ersetzten externen UI-Effekten:4096 Kombinationen,1024 falsche Deaktivierungen ohne Fix,0 mit realem MidHook. Ungueltige Slotnummern, unveraenderte andere Marker, abweichende Hookbytes und Ruecknahme geprueft. Acht CTests bestanden; keine praktische Mehrclient-Validierung. Dieser Fix behebt nicht die separat nachgewiesene Erstellungsblockade F3/C9.

Zum Aktivieren in einer eigenen INI `multiplayer_apply=true` unter `[fixes]` setzen. Der Hook wird bei `rise+0x1AE888` ausgeführt. Er prüft die verbleibenden Änderungsmarker und springt nur bei einem gesetzten Marker zum verifizierten ursprünglichen Epilog. Der Adapter setzt keinen neuen Timer und sendet nichts zusätzlich. [Hookplan und Implementierung](../src/fixes/multiplayer_apply/module.cpp) · [Laufzeitnachweise](Multiplayer_Test_Evidence.md).
