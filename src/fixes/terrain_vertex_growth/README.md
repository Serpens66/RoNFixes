# Terrain vertex buffer growth

The optional `terrain_vertex_growth` setting defaults to `false`. It handles allocation failures while expanding an existing terrain stream in EE June 2024, Steam build 14787288. Enable it under `[fixes]` and restart through the launcher.

The replacement allocates CPU and Direct3D resources before publishing them. Failure releases temporary resources and retains every existing stream field. Success preserves the logical CPU data, replaces the descriptor and upload state, releases the old resources and adjusts the native byte counter and profiler. The stream object and both registration lists retain their entries. CPU allocation and release use the graphics DLL's allocator.

On failure the terrain consumer keeps completed entries and invalidates the frame and bucket ID of the remaining entries together. It recomputes Highwater from visible, existing buckets. An empty set receives `ffff`, which the native index builder treats as empty. Native unlocking, pending-list clearing, index construction and frame completion then run normally. A new visibility pass determines which coordinates still need geometry, preventing stale pending entries after camera movement.

After the native end-of-frame flag reset, the module requests a new visibility pass at most once per second while a failure remains outstanding. This includes a stationary camera. A successful full terrain pass or terrain clear cancels the request. The module retains no coordinate pointers between frames. Ordinary visibility changes can also cause native attempts during this interval.

## Binary and calling contract

All six sites are installed as one HookManager transaction before game execution. A preparation or activation failure restores every modified site. Hooks live until process exit. The setting is published active only after normal bootstrap succeeds.

| Module | SHA-256 | CodeView GUID | Age |
| --- | --- | --- | --- |
| riseofnations.exe | `30478a44b577cb11ebcbbbf53d3e93ba02fd2aacf3bdefa6552c9b6449625079` | `51d4f219-61c6-4f84-9d5b-c3361b0d291f` | 1 |
| d3dgl.dll | `d1addb9096cf9dd0f8f7d54c8f1a80f19b22e58b92c9af4089689e1500f036da` | `bd52ea04-7a13-4ba0-b95c-c7c0dce4a6f6` | 1 |

The graphics file beside the executable is checked during preflight. The game loads that library after bootstrap. Its loaded identity and the exact D3D11 stream vtable at RVA `e784c` are checked before using its layout. Both modules must be PE32 x86. An unsupported loaded stream cannot enter the replacement allocation operation.

| EXE RVA | Complete expected bytes | Callback contract |
| --- | --- | --- |
| `4b26f0` | `55 8b ec 83 ec 24` | Pending-pass entry, mode at ESP+4. |
| `4b0fe8` | `8b 01 52 ff 50 10` | ECX stream, EDX requested vertices. Success continues at `4b0fee`. Failure returns bucket `ffff` through `4b0f7a`, which restores saved registers and FS exception state. The skipped PUSH has not executed. |
| `4b2856` | `8b 5d fc 0f b7 d0` | AX bucket, EDI terrain. EBP locals hold type at -c, stride at -4, effective frame at -8, pending position at -14, bucket offset at -20 and frame offset at -24. Failure restores EBX type and ESI stride, then continues through native unlock at `4b28b1`. |
| `4b2926` | `c7 87 38 01 00 00 00 00 00 00` | Completed pass, mode at EBP+8. |
| `4b3dfc` | `5e 8b e5 5d c3` | Scene in ESI, native flag reset already complete. |
| `4b1480` | `55 8b ec 6a ff` | Terrain clear cancels pending retry state. |

The 0x5c-byte stream has GPU pointer at 14, manual CPU pointer at 18, owned CPU pointer at 1c, stride at 20, length at 24, capacity at 28, flags at 2c, usage at 30, upload state at 34 through 3c, descriptor at 40 and upload booleans at 58/59. The replacement accepts an unlocked stream or a manual pointer equal to the CPU base. It checks size arithmetic before allocating. CPU copies exclude Direct3D alignment padding.

The device comes from graphics global RVA `fb3a0`, system offset `478`. Allocator IAT slots are `c42ac` and `c42a8`. Native resource bytes are at `fbbfc`. Optional profiler `fdc9c` receives old and new aligned sizes through slots 78 and 74. Resource count and object registration do not change during replacement.

## Validation

The default CTest cases `terrain_vertex_growth` and `terrain_vertex_growth_adapters` use a simulated device and synthetic terrain records. They exercise success, CPU and Direct3D failures, partial-resource cleanup, partial terrain progress, repeat failures, delayed retry, final cleanup, empty visibility and installation rollback at every activation position. Duplicate pending pointers preserve an already successful assignment, while an obsolete owner reference is invalidated. An installed frame hook is executed through a synthetic x86 entry, including checks that ESP and ESI are restored. Each test has a ten-second timeout. Both run from this repository alone.

The tests cover deterministic resource and adapter behavior. Initial stream creation, a failure while restoring a lost device, real memory pressure and driver behavior require their own evidence. The option remains experimental and defaults off.

### Controlled game test, 12 December 2026

The matching game build loaded its supplied Solo skirmish scenario with this feature enabled. A private debugger probe advanced the free-bucket scan cursor after one completed pending entry to request growth, then supplied `E_OUTOFMEMORY` at exactly one pending Direct3D allocation call. Array lengths and existing GPU capacity were retained during preparation.

The old 92-byte stream object and all 220,000 logical CPU bytes remained identical across the failed request. The game reached native unlocking and pass completion. After the delayed visibility request, a further controlled growth request expanded that same stream from 5000 to 6550 vertices using real replacement resources. Screenshots after recovery showed rendered terrain and simulation time advancing from 00:01 to 00:06. The final run took 38.7 seconds including startup, scenario selection and cleanup. The runner verified profile restoration and desktop isolation.

The error status was supplied by the probe. This test establishes the in-game recovery path for that controlled case. It does not measure real driver memory exhaustion. The test process was explicitly stopped after the observations.

## Deutsch

`terrain_vertex_growth=false` ist die Voreinstellung. Bei fehlgeschlagenem Wachstum bleiben die vorhandenen Grafikressourcen und bereits verarbeitete Terrain-Einträge gültig. Offene Einträge erhalten gemeinsam eine ungültige Frame-Marke und Bucket-ID. Der native Abschluss entsperrt den Stream und baut ausschließlich gültige Indizes auf.

Bei weiterhin offenem Fehler fordert der Fix nach dem Bildabschluss höchstens einmal pro Sekunde eine neue Sichtbarkeitsrunde an. Dadurch kann fehlende Geometrie auch bei ruhender Kamera erneut erstellt werden. Ein erfolgreicher vollständiger Durchlauf oder das Leeren des Terrains beendet die Wiederholung. Der Fix speichert keine Koordinatenzeiger über mehrere Bilder.

Die beiden Standardtests verwenden ein simuliertes Grafikgerät und künstliche Terrain-Einträge. Am 12. Dezember 2026 bestand zusätzlich ein kontrollierter Solo-Spieltest mit einmalig vorgegebenem `E_OUTOFMEMORY`, unveränderten alten Ressourcen und anschließender erfolgreicher Vergrößerung desselben Streams. Der Lauf dauerte einschließlich Start und Bereinigung 38,7 Sekunden. Geräteverluste, Erstinitialisierung und echter Speicherdruck sind eigene Prüfumfänge. Das Modul ist experimentell.
