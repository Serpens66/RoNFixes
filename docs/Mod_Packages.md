[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# RoNFixes mod packages

Keep the native package structure and native `info.xml` wherever the game expects it. Put `ronfixes-info.xml` at the package root for RoNFixes metadata. This file carries the same conventions for Workshop and local copies. It does not choose which files the engine will load. See the [package examples](../examples/mod-packages/) and [additive rules](Additive_Mods.md).

### Manifest

~~~xml
<ROOT format="2">
  <INFO id="example.more_farms" name="More farms" version="1.0.0"
        description="Seven farms per city." networkMode="1"/>
  <AFFECTS>
    <CONTEXT id="quick-battle"/>
    <CONTEXT id="campaign.ctw"/>
  </AFFECTS>
  <DEPENDENCIES>
    <MOD id="example.base_rules" minimumVersion="1.0.0" maximumVersion="2.0.0"/>
  </DEPENDENCIES>
</ROOT>
~~~

- `id` is a stable lowercase ASCII identifier. Start with a letter. Digits, dots, underscores and hyphens are allowed. Use a creator or organisation prefix. `version` is SemVer. The workshop item and a local copy may carry the same ID. Select one copy at a time.
- `networkMode="0"` declares a local presentation mod. It may be absent or have a different version on another peer. `networkMode="1"` declares content that all participants need. The mode is required. A disagreement about the same ID's mode is reported even when the version matches.
- `AFFECTS` describes the areas a mod is intended to change. Examples include `quick-battle`, `multiplayer`, `scenario`, `editor`, `campaign`, `campaign.ctw`, `save` and `replay`. Authors can add their own IDs. The tags never permit or block a mode, assign load order or promise compatibility.
- `DEPENDENCIES` is optional. Each `MOD` identifies a package and can give inclusive version bounds. A client-side dependency can vary within those bounds. A dependency does not move a package up or down the selected order.
- `INFO` also accepts `author`, `workshopId` (a positive decimal item ID) and `website`. An optional formatted `DESCRIPTION` supports the tags documented for additive mods.

### Inspect, compare and archive

Run `RoNFixesMods.exe` next to the installed RoNFixes launcher. Give it only the packages selected for the configuration you want to inspect, in the intended order. It reads files on disk, validates dependencies and reports overlapping relative paths. Its ordered package snapshot represents those explicit inputs. The program does not infer a live game's active package list or asset winner.

~~~powershell
.\RoNFixesMods.exe inspect .\mods\MoreFarms --context quick-battle
.\RoNFixesMods.exe capture .\match.ronmods .\mods\MoreFarms --context multiplayer
.\RoNFixesMods.exe compare .\match.ronmods .\peer.ronmods
~~~

`RoNFixesMods.exe fingerprint .\match.ronmods` prints a versioned digest of the declared gameplay inputs. This is the transport-independent value for a peer exchange. Local-only packages and the separate save/replay attachment are excluded.

Pass several peer snapshots to `compare` for one report. Each report section identifies its peer, and any gameplay difference makes the command return 2.

For a useful comparison, supply the additional gameplay inputs present in the session:

- `--file LOGICAL_NAME FILE` records the SHA-256 of a selected scenario, BHS script or resolved rule file. Use the same slash-separated logical name on each machine.
- `--setting ID VALUE` records a synchronized gameplay option using the same stable ID and canonical value on each peer. Keep local preferences outside the snapshot.
- `--feature ID CONTRACT` records a relevant active RoNFixes or external feature and the version of its behavior contract. The status API can tell a native mod what RoNFixes installed locally.
- `--artifact FILE` binds the snapshot to the final save or replay file. `verify-artifact SNAPSHOT FILE` checks that association. Capture after the game finishes writing the artifact. The tool holds the file open against concurrent writes and renames while hashing it, leaves its contents intact and creates an immutable sidecar at the path you supply to `capture`.

The comparison detects missing or extra networked packages, versions, mode disagreements, selected order, dependency contracts, changed package files and the declared session inputs. It reports differences in both directions. Result codes are `0` for a match, `2` for a difference and `1` for invalid input or an I/O failure. Unsynchronized UI preferences and client-side package versions do not change the networked package fingerprint. Put gameplay changes and optional cosmetic changes in separate packages if you want to vary the cosmetics independently. Review entries that overlap across client-side and networked packages.

In-game Mod Details shows metadata for packages discovered by the additive feature. The package tool compares explicit selections and final artifacts independently of game mode. [Engine observation](Mod_Observation.md) also records confirmed file use and can associate those observations with a native save or replay. Peer acknowledgement and a complete resolved gameplay inventory remain separate from this report.

### Start a native plugin

A trusted, installed Win32 DLL can opt into the launcher's startup and managed reload. For a profile named `RoNFixes.ini`, place `example.dll` in the `plugins` directory next to that INI and add the following section to the profile.

~~~ini
[plugins]
example=true
~~~

Use the supplied `Modding.ini` for a neutral host. With `[host]` and `fix_defaults=false`, every bundled feature starts disabled unless its own key under `[fixes]` enables it. Plugins keep their explicit selections. Enable `game_restart=true` to reapply the same plugin profile after Reload Assets. Existing profiles keep their current defaults.

The supplied `plugins/farther_zoom.dll` is an example of a shipped fix using the same SDK. Enable `farther_zoom=true` under `[plugins]` in `Modding.ini`. The plugin and the legacy bundled switch claim the same capability, so select one provider. Both serve the existing camera API.

Use the [V1 C header](../include/RoNFixes/plugins.h) and export the undecorated `RoNFixesGetPluginV1`. Its identifier must match the configured DLL name. Use lowercase ASCII letters, digits and underscores. Supply the plugin version and the same NetworkMode semantics as a data package. RoNFixes records these declarations at startup.

Keep the DLL entry point and the descriptor function free of game changes. The launcher pauses before the native entry point. RoNFixes first validates its hook plans, checks the plugin declarations and invokes each `prepare` callback. Use this stage to check data, executable identity and hook-site expectations. After its own hooks are installed, RoNFixes invokes `start` before releasing the game. A nonzero result from either stage refuses startup. Each stage can read the executable and profile paths during its call. Startup order within each stage is by plugin ID. Started code stays loaded for the life of the game process.

Set `required_feature` to an installed RoNFixes feature that the plugin depends on. An optional `exclusive_capability` identifies a service with one owner, for example `extra_nation`. RoNFixes refuses duplicate claims and claims already owned by an active built-in feature. A plugin that modifies native code still checks its own target bytes before applying changes in `start`. The loader finds explicitly enabled DLLs next to the profile. A managed reload uses the same profile.

### Prepare a native rules file

Build a complete rules file from explicit fragments and a chosen base. Supply the packages in merge order. For an overlapping attribute the later fragment wins, and the tool prints the winning package ID and final value. The output path is explicit and existing different content is protected.

~~~powershell
.\RoNFixesMods.exe build-rules .\Vanilla\rules.xml .\MyPackage\Data\rules.xml .\mods\MoreFarms
~~~

Use the resulting `Data/rules.xml` as a normal RoN asset. The native package layout and how the game selects that package determine its use in each mode. The command can prepare the same data for a regular override package without relying on the existing additive Solo hook.

<a name="deutsch"></a>

# RoNFixes-Modpakete

Die native Paketstruktur und `info.xml` bleiben dort, wo das Spiel sie erwartet. RoNFixes liest seine Metadaten aus `ronfixes-info.xml` im Paketstamm. Das Format gilt für lokale Ordner und Workshop-Kopien. Die Datei weist dem Spiel keine zusätzlichen Dateipfade zu. [Paketbeispiele](../examples/mod-packages/) · [Additive Regeln](Additive_Mods.md)

- `id` ist eine dauerhafte ASCII-Kennung in Kleinbuchstaben, etwa `example.more_farms`. Nach dem ersten Buchstaben sind Ziffern, Punkte, Unterstriche und Bindestriche erlaubt. Lokale und abonnierte Kopien dürfen dieselbe ID tragen. Pro Auswahl ist eine Kopie zulässig. `version` verwendet SemVer.
- `networkMode` ist Pflicht. `0` bedeutet rein lokal und erlaubt unterschiedliche Versionen je Teilnehmer. `1` bedeutet, dass alle Teilnehmer den wirksamen Inhalt brauchen. Unterschiedliche Modi derselben ID werden auch bei gleicher Version gemeldet.
- `AFFECTS` beschreibt betroffene Bereiche wie Kampagne, CtW, Szenario, Editor, Multiplayer, Save oder Replay. Eigene Kennungen sind möglich. Diese Angaben verändern die Modauswahl des Spiels nicht und sperren keine Spielmodi.
- `DEPENDENCIES` erlaubt optionale, inklusive Versionsgrenzen. Fehlende Pakete, Zyklen und ungültige Kombinationen meldet der Validator. Die angegebene Reihenfolge bleibt sichtbar und wird nicht automatisch umsortiert.

## Prüfung und Austausch

Mit `RoNFixesMods.exe inspect` prüfst du eine ausdrücklich ausgewählte Liste von Paketordnern und siehst überlappende Pfade. `capture` schreibt die Auswahl in eine lokale Snapshot-Datei. `compare` vergleicht zwei solcher Dateien und nennt Abweichungen. Die Beispielbefehle und Optionen stehen im [englischen Abschnitt](#inspect-compare-and-archive). Ein separat ausgewähltes BHS-Skript, wirksame Regeln, synchronisierte Host-Einstellungen und aktive Gameplay-Funktionen können als zusätzliche Eingaben erfasst werden.

Mit `build-rules` lassen sich Regelfragmente vor dem Spielstart in eine vollständige native `Data/rules.xml` schreiben. So kann dieselbe Datei über die normale RoN-Paketauflösung genutzt werden. Der Befehl meldet Konflikte und schützt vorhandene Dateien mit anderem Inhalt.

Mit `--artifact` lässt sich die Momentaufnahme an den fertig geschriebenen Spielstand oder Replay binden. `verify-artifact` prüft die Dateizuordnung. Die Snapshot-Datei liegt getrennt vom Spielstand. Der Vergleich wirkt auf die expliziten Eingaben. Die [Engine-Beobachtung](Mod_Observation.md) kann tatsächlich beobachtete Dateizugriffe automatisch einem Save oder Replay zuordnen. Der Abgleich aller Lobby-Teilnehmer bleibt eine eigene Integration.

## Native Plugins

Eine vertrauenswürdige Win32-DLL kann über `[plugins]` im Profil für den Spielstart und „Assets neu laden“ aktiviert werden. Bei `example=true` lädt RoNFixes die Datei `plugins/example.dll` relativ zur verwendeten INI. Der C-Header definiert die Vorprüfung, den Startaufruf und die optionale Reservierung eines Dienstes wie `extra_nation` für genau einen Anbieter. Die Prüfung aller Plugin-Deklarationen erfolgt vor dem ersten RoNFixes-Hook. Erst nach erfolgreichem Bootstrap gibt der Launcher das Spiel frei. [V1-Header](../include/RoNFixes/plugins.h) · [Ablauf und Profilbeispiel](#start-a-native-plugin)

`Modding.ini` startet die Basis ohne Standardfixes. Unter `[plugins]` lässt sich mit `farther_zoom=true` der mitgelieferte Kamera-Fix über dieselbe Schnittstelle wie ein Drittanbieter-Mod aktivieren. Vorhandene Profile behalten ihre bisherigen Standardwerte.
