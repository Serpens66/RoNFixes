# Map input fixes

These independent switches are enabled in the standard profile and when omitted. Set any to `false` under `[fixes]` and restart the game through the launcher. `AllesAus.ini` and the multiplayer test profiles explicitly disable all three.

| Setting | Effect |
| --- | --- |
| `build_shift_click` | A fast second click during building placement still reaches the game's ordinary placement validation when Shift is held on release. |
| `build_right_click_cancel` | If the player uses right-click to cancel building placement, the release cancels even after movement classified as a drag. The preference to use right-click to choose an order target retains its native behavior. |
| `scale_click_drag_distance` | Uses the existing low and high left-drag and right-drag sensitivities as 1080p reference values. At 1:1 UI scale, 1440p scales the default right threshold from 6 to 8, and 2160p to 12. Both axes use the same height factor. Other UI scales, nonpositive settings and an unrecognized graphics DLL use the original threshold. |

The corrections use the ordinary local input and native command path. They require no protocol extension or matching peer setting.

## Native contract

Target is the PE32 Steam EE 2024 executable, build 14787288. EXE SHA-256 `30478a44b577cb11ebcbbbf53d3e93ba02fd2aacf3bdefa6552c9b6449625079`, CodeView GUID `51d4f219-61c6-4f84-9d5b-c3361b0d291f`, age 1. The scaling adapter also checks the loaded `d3dgl.dll` identity once before reading GraphSys fields. DLL SHA-256 `d1addb9096cf9dd0f8f7d54c8f1a80f19b22e58b92c9af4089689e1500f036da`, GUID `bd52ea04-7a13-4ba0-b95c-c7c0dce4a6f6`, age 1.

- **Left release, EXE RVA `0x3CDF8C`**, bytes `83 BB F4 02 00 00 00`. EBX points to Console. With only the left button in its drag state, active build placement and Shift down, the adapter clears the existing suppression flag at `+0x2F4`. The displaced comparison and native release continue normally.
- **Right release, EXE RVA `0x3CD590`**, bytes `E8 AB 72 0A 00`. EDI points to Console. The native right-only drag and active group gates have passed. With active build placement and the right-click-target preference off, the adapter sets the click flag at `+0x2F0`. The displaced call converts the release coordinates. The original handler then dispatches the cancellation and clears the drag state.
- **Distance comparison, EXE RVA `0x3CF184`**, bytes `8B 4D D8 3B 45 DC`. The native distance remains in EAX. The adapter updates only the current threshold at `[EBP-0x24]`. The original comparison retains its strict greater-than test. GraphSys provides the current coordinate height so there is no cached resolution to refresh.

The first two hooks require the native placement state and one of the three build option IDs, with a selected building type. The rollback path restores the checked instructions. No adapter retains a game object pointer between events.

Cristian Anastasescu and Rj Simas (RON Revived) documented the adjacent rally drag and airstrike hooks. The locations above were verified independently and chosen to avoid those two hook ranges in source revision `7c35c2ab8b46ec54ce5f44c1ea6b0d935bedbf09`. [RON Revived research](https://github.com/anastasescucristian93-max/RON-Revived/blob/7c35c2ab8b46ec54ce5f44c1ea6b0d935bedbf09/camera-smooth/ENGINE_NOTES.md)

## Verification

`input_corrections` exercises the adapters without game files. With `RONFIXES_GAME_DIR` set, `input_native_sites` also verifies the module identities and runs the native comparisons with the hooks installed and rolled back. An isolated Solo match verified cancellation after 35 pixels of right-button movement at 1600 × 900. Physical Shift-click timing, fullscreen resolution changes and a mixed-client multiplayer session remain open.
