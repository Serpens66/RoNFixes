# Laufzeitnachweise für Multiplayer

Die folgenden Beobachtungen gelten für die jeweils geprüfte Konfiguration und für Rise of Nations Extended Edition auf Steam, Build `14787288`. Der [Fix-Katalog](Fix_Catalog.md) führt zu den Modulverträgen. [Validation](Validation.md) beschreibt, welche Tests sich aus diesem Checkout wiederholen lassen.

## Gemeinsamer Bootstrap

Der geprüfte Windows-Entwicklungsstand installierte mit einem kombinierten Multiplayer-Profil 43 EXE-, 153 Proxy-, 28 NetLib- und 6 PlayFab-Hooks. Die Initialisierung meldete Status 0. Das Spiel erreichte das Hauptmenü und ließ sich regulär beenden. Das belegt Installation und Start mit den kombinierten Hooks auf der geprüften Binärfassung. Für eine Reproduktion protokolliere den Build, das verwendete INI-Profil, die aktivierten abhängigen Module und den Bootstrap-Status. Eine Lobby, eine Partie und Proton sind eigene Prüfungen.

## Zwei Windows-PCs bis zur Lobby

Ein früherer Kombinationsstand mit der Staging-Owner-Korrektur, Handle-Vergabe, Mitglieder-Batch und „Änderungen übernehmen“ wurde in derselben Lobby mit zwei Windows-PCs geprüft. Der Gast trat zweimal erfolgreich bei. Normal → Schnell und beide Bereit-Häkchen waren sichtbar. Nach regulärem Austritt und Wiederbeitritt blieben Namen und Geschwindigkeit sichtbar. Beim dritten Beitritt endete der Host während „Connecting“. Der Gast erhielt die native Ablehnung und kehrte zum Browser zurück. Er erreichte dabei kein Setup und schrieb keine Lobby-Einstellungen. Der Test endete vor dem Kartenstart. [Historisches Profil und Abnahme](Multiplayer_Release_0.1.0.md) · [Hostrollen und Rejoin](Multiplayer_Sessions.md).

## Native Mehrspieler-Fixtures

Das Mitglieder-Fixture verwendet drei oder vier eindeutige Spielerkennungen und variiert die Position des eigenen Spielers im Ereignis. Ein Folgeereignis ändert mehrere Namen und die Geschwindigkeit von Normal auf Schnell. Der native Code mit Batch-Fix übernimmt alle betroffenen Mitglieder. Ohne Korrektur übernimmt er nur den ersten Eintrag und kann trotzdem die neue Geschwindigkeit weiterreichen. Die Tests erfassen Roster, Geschwindigkeit und Ready am Proxy-Cache und beim Rückruf an die Spieloberfläche. SDK- oder UI-Aufrufe werden an der dokumentierten Testgrenze ersetzt. [Mitglieder-Batch](Multiplayer_Member_Batch_Fix.md) · [Roster-Fixture](../tests/codec_receive_roster_fixture.hpp).

Ein Windows-Test mit Host und KI hat lobbyseitig Erstellen, Start, Rückkehr und erneutes Erstellen beobachtet. Das ist ein anderer Ablauf als der Mehrclient-Fall. Der konkrete Bereit-Fehler mit drei oder vier echten Teilnehmern, der sporadische Erstbeitritt zum allgemeinen Lobby-Chat und ein Online-Kartenstart benötigen eigene Nachweise.

## Suchantworten mit zu langen Werten

Ein Test erweitert die normale markierte Suchantwort um einen zu langen Property-Wert. Der native Decode-/Search-Ablauf erreicht nach der Korrektur die gewöhnliche Fehlerzustellung genau einmal. Die bisherige Ergebnisliste und ihre Metadaten bleiben erhalten. Ein korrigierter Folgeversuch kann veröffentlichen. Die Prüfungen umfassen normale Zeichen und UTF-16-Surrogatpaare. Spiel-, Einladungs- und Chat-Routing haben getrennte Hook-Verträge. [Verträge und Testziele](Multiplayer_Codec_Search.md) · [Fixture](../tests/codec_receive_search_tests.cpp).
