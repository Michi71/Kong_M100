# Provenance

Kong M100 contains no ROM data and no code derived from Korg firmware. This
file lists where every table, curve and sample comes from. Policy and
clean-room rules: [KONZEPT.md, section 2](../KONZEPT.md#2-clean-room-regeln).

`tools/check_provenance.sh` enforces the mechanical part (CI job "Repository
checks"):

1. no references to M1 ROM chips, OS addresses or the PicoFaceM1 extraction
   tools in `engine/`, `plugin/`, `tests/`, `tools/`, `assets/`;
2. no ROM-like or SysEx files in the tree;
3. every audio file under `assets/samples/<source>/` is listed in that
   folder's `manifest.json` with license and attribution.

## Tables and curves

| What | Formula / method | Target shape from | Added |
|---|---|---|---|
| *(none yet, M0)* | | | |

## Samples

| Source folder | License | Origin |
|---|---|---|
| *(none yet, M0)* | | |
