[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Multiplayer test evidence

These observations apply to the tested configurations on Steam build `14787288` of Rise of Nations Extended Edition. The [fix catalog](Fix_Catalog.md#english) links to the module contracts. [Validation](Validation.md#english) describes which tests you can repeat from this checkout.

## Combined bootstrap

A Windows development build installed 43 EXE, 153 proxy, 28 NetLib and 6 PlayFab hooks using a combined multiplayer profile. Initialization reported status 0. The game reached the main menu and exited normally. This confirms installation and startup with the combined hooks on the tested binaries. To reproduce the check, record the game build, INI profile, enabled dependencies and bootstrap status. Lobby behavior, playing a match and Proton each require separate tests.

## Two Windows PCs in one lobby

An earlier combined build with the staging-owner fix, unique handle allocation, the member batch fix and Apply Changes was tested with two Windows PCs in the same lobby. The guest joined twice successfully. Both Ready checkmarks and the speed change from Normal to Fast were visible. Names and speed were still visible after a normal leave and rejoin. On the third join attempt the host exited while the guest was connecting. The guest received the native rejection and returned to the browser. The guest never reached setup or wrote lobby settings in that attempt. Testing ended before the map started. [Host roles and rejoin](Multiplayer_Sessions.md#english).

## Native multiplayer fixtures

The member fixture uses three or four unique player IDs and varies the local player's position in the event. A subsequent event changes several names and changes speed from Normal to Fast. The native code with the batch fix applies all affected members. The original code processes only the first entry and can still forward the new speed. The tests observe the roster, speed and Ready state in the proxy cache and at the callback into the game UI. SDK or UI calls are replaced at the documented test boundary. [Member batch](Multiplayer_Member_Batch_Fix.md#english) · [Roster fixture](../tests/codec_receive_roster_fixture.hpp).

A Windows test with a host and AI covered creating a lobby, starting, returning and creating again. That scenario exercises a different path from one with multiple clients. The specific Ready issue with three or four human players, intermittent failure on first joining the general lobby chat and the start of an online map still need their own tests.

## Search responses with oversized values

One test adds an oversized property value to a normal marked search response. With the fix, the native decode and search flow invokes the ordinary error handler exactly once. The previous result list and its metadata remain intact. A corrected follow-up attempt can publish results. The cases include ordinary characters and UTF-16 surrogate pairs. Game, invitation and chat routing each have their own hook contract. [Contracts and test targets](Multiplayer_Codec_Search.md#english) · [Fixture](../tests/codec_receive_search_tests.cpp).

---

<a name="deutsch"></a>

# Laufzeitnachweise für Multiplayer

Die folgenden Beobachtungen gelten für die jeweils geprüfte Konfiguration und für Rise of Nations Extended Edition auf Steam, Build `14787288`. Der [Fix-Katalog](Fix_Catalog.md) führt zu den Modulverträgen. [Validation](Validation.md) beschreibt, welche Tests sich aus diesem Checkout wiederholen lassen.

## Gemeinsamer Bootstrap

Der geprüfte Windows-Entwicklungsstand installierte mit einem kombinierten Multiplayer-Profil 43 EXE-, 153 Proxy-, 28 NetLib- und 6 PlayFab-Hooks. Die Initialisierung meldete Status 0. Das Spiel erreichte das Hauptmenü und ließ sich regulär beenden. Das belegt Installation und Start mit den kombinierten Hooks auf der geprüften Binärfassung. Für eine Reproduktion protokolliere den Build, das verwendete INI-Profil, die aktivierten abhängigen Module und den Bootstrap-Status. Eine Lobby, eine Partie und Proton sind eigene Prüfungen.

## Zwei Windows-PCs bis zur Lobby

Ein früherer Kombinationsstand mit der Staging-Owner-Korrektur, Handle-Vergabe, Mitglieder-Batch und „Änderungen übernehmen“ wurde in derselben Lobby mit zwei Windows-PCs geprüft. Der Gast trat zweimal erfolgreich bei. Normal → Schnell und beide Bereit-Häkchen waren sichtbar. Nach regulärem Austritt und Wiederbeitritt blieben Namen und Geschwindigkeit sichtbar. Beim dritten Beitritt endete der Host während „Connecting“. Der Gast erhielt die native Ablehnung und kehrte zum Browser zurück. Er erreichte dabei kein Setup und schrieb keine Lobby-Einstellungen. Der Test endete vor dem Kartenstart. [Hostrollen und Rejoin](Multiplayer_Sessions.md).

## Native Mehrspieler-Fixtures

Das Mitglieder-Fixture verwendet drei oder vier eindeutige Spielerkennungen und variiert die Position des eigenen Spielers im Ereignis. Ein Folgeereignis ändert mehrere Namen und die Geschwindigkeit von Normal auf Schnell. Der native Code mit Batch-Fix übernimmt alle betroffenen Mitglieder. Ohne Korrektur übernimmt er nur den ersten Eintrag und kann trotzdem die neue Geschwindigkeit weiterreichen. Die Tests erfassen Roster, Geschwindigkeit und Ready am Proxy-Cache und beim Rückruf an die Spieloberfläche. SDK- oder UI-Aufrufe werden an der dokumentierten Testgrenze ersetzt. [Mitglieder-Batch](Multiplayer_Member_Batch_Fix.md) · [Roster-Fixture](../tests/codec_receive_roster_fixture.hpp).

Ein Windows-Test mit Host und KI hat lobbyseitig Erstellen, Start, Rückkehr und erneutes Erstellen beobachtet. Das ist ein anderer Ablauf als der Mehrclient-Fall. Der konkrete Bereit-Fehler mit drei oder vier echten Teilnehmern, der sporadische Erstbeitritt zum allgemeinen Lobby-Chat und ein Online-Kartenstart benötigen eigene Nachweise.

## Suchantworten mit zu langen Werten

Ein Test erweitert die normale markierte Suchantwort um einen zu langen Property-Wert. Der native Decode-/Search-Ablauf erreicht nach der Korrektur die gewöhnliche Fehlerzustellung genau einmal. Die bisherige Ergebnisliste und ihre Metadaten bleiben erhalten. Ein korrigierter Folgeversuch kann veröffentlichen. Die Prüfungen umfassen normale Zeichen und UTF-16-Surrogatpaare. Spiel-, Einladungs- und Chat-Routing haben getrennte Hook-Verträge. [Verträge und Testziele](Multiplayer_Codec_Search.md) · [Fixture](../tests/codec_receive_search_tests.cpp).
