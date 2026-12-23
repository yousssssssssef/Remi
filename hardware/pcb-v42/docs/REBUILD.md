# Rebuilding the handheld

[Handbook](../IMPLEMENTATION.md) · [Research](RESEARCH.md) · [Test record](first-article.csv)

Work on a copy of the source tree. Run board commands from `hardware/pcb-v42`. The sources use relative paths to the firmware, fonts and brand assets. Do not move the board directory alone. The review archive preserves these paths.

## Design ownership

| Edit | Source | Outputs affected |
|---|---|---|
| Footprints, holes, net assignments and routes | [routing.py](../routing.py) | Every carrier output, pin audit, enclosure fit and wire guide |
| Board perimeter, pours, test points, design checks, Gerber export | [build_board.py](../build_board.py) | Factory files, model artwork and CNC input |
| Legends and true-size prints | [legend.py](../legend.py) and [inspection.py](../inspection.py) | Silkscreen, board preview and paper fit sheet |
| Assembly and procurement | [assembly.py](../assembly.py), [components.csv](../components.csv) and [make.py](../egypt/make.py) | Wiring booklet and shopping list. Review both languages after changes. |
| CNC artwork and paths | [cnc42.py](../cnc42.py) | 4.2C only. The script reads the verified factory ZIP and executes parts of the board generator. |
| Housing, clearances and assembly | [main.asm.txt](../case/project/main.asm.txt), individual part files and [build sequence](../case/project/build_it.tab.txt) | 3MF, STLs, renders and fit results |
| Firmware | [S3 configuration](../../firmware/Remi_Device/config.h) and [camera](../../firmware/Remi_Cam_Wired/) | Pin contract, timing and acceptance tests. Keep both copies of cam_link.h identical. |

## Rebuild in order

The recorded environment used Python 3.11.14, Shapely 2.2.0, Gerbonara 1.5.0, Matplotlib 3.10.8, NumPy 2.4.1 and ReportLab 5.2.0. Start from the archived files to review this revision. Some binary files include timestamps and may change between exports.

```sh
uv venv --python 3.11 .venv
uv pip install -r docs/requirements.txt
. .venv/bin/activate
python assembly.py
for f in model/*.svg; do cp "$f" "case/project/$(basename "$f").txt"; done
python case/check_fit.py --sync
python preflight.py
python case/check_fit.py
python case/check_print.py
```

The last check inspects the existing meshes. Regenerate them for changes with `CAD=/path/to/cad sh case/export.sh` using the SolidCraft CLI. Check both collision reports and the wall checks. Review the gap values against [FIT.md](../case/FIT.md). Update the report when the measurements change. The nominal collision test covers closed and pressed endpoints. It does not test the full travel or assembly path.

Run `python cnc42.py` only for the matching 4.2C revision. Inspect every warning, cutter sweep, artwork clearance, tab, drill and region count before replacing the existing CNC report and archives. The script writes live motion files to disk. The checked-in GRBL programs are for simulation only. There is no machine steering or automatic upload step.

## Reports, drawings and application tests

- [Firmware build instructions](../IMPLEMENTATION.md#firmware-and-commissioning) use the two local sketches. The archived test used an isolated copy of the example configuration without personal credentials. No production firmware image is supplied.
- From the repository root run `zsh hardware/test/run.sh` and `node --test hardware/test/*.test.mjs`. The Node wiring checks cover the older USB breadboard. Use the carrier preflight to check the handheld instead.
- Run `uv run docs/manual.py` and `sh egypt/render.sh` from the carrier directory. Set CHROME to the path of a Chromium executable outside macOS. Both build from local images. Inspect all PDF pages at print size and verify scale on paper before making parts.
- The [factory results](../verification.txt), [CNC results](../cnc/checks.txt) and [compiler records](checks/firmware.txt) are snapshots. The SHA printed at the beginning of the CNC log identifies its input factory ZIP. The CNC output hashes are in [cnc/SHA256SUMS](../cnc/SHA256SUMS).
- Run `python3 docs/check_release.py` to verify package consistency. Run `python3 docs/check_release.py --pack` in the repository to rebuild the offline review ZIP one directory above the board. The script packages existing exports. It refuses stale Gerber archives or mismatched CNC hashes. It does not regenerate or requalify design changes.

## Accepting a change

Record the hardware revision and the sketch hashes alongside the unit ID. Recheck mechanical and electrical interfaces against real specimens. File the completed first-article sheet and measurement images by unit. Keep unresolved tests open. Never reuse an earlier pass for a changed power path or engraving pocket.
