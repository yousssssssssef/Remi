# Hardware Lab

Wire, test and break the ESP32-S3 Remi in 3D before touching the real parts. It runs Remi's own interface code, compiled for the browser, on models drawn at real size.

## Open it

From the `hardware` folder:

```bash
python3 -m http.server 8766
```

Then open <http://localhost:8766/lab/>. If the port is taken, use another. The server must start in `hardware`, because the lab also loads `sim/remi.wasm`. It needs internet for three.js and the font.

## What's in it

| Mode | What it does |
|---|---|
| Play | The finished build. Turn and press the knob, and watch the signals on the scope. |
| Build | All 28 wires, one at a time. Click the ringed holes, or let the lab place them. Progress is saved in the browser. |
| Break it | Eleven common mistakes and what each one does, plus a hunt for a hidden fault. |
| Parts | Every part up close, with where each pin goes. |

Point at a hole to measure it. Cmd+K (Ctrl+K) finds any wire, part or mistake. **Connect board** needs Chrome or Edge, and sends knob moves to a real S3 over USB.

## What is simulated

- The wiring follows [`docs/s3-build.md`](../docs/s3-build.md) and `config.h`. A test fails if they disagree.
- The circuit check follows connections and power. It does not calculate currents, heat or noise.
- The kitchen data, the conversation and the microphone signal are samples. The lab does not contact Gemini or use your microphone.
- The board connection has not been tried with a real S3 yet.

## Change it

```bash
node --test lab/test/
```

- `js/circuit.js`: wires, checks and mistakes. `js/content.js`: text about the parts. `js/scene.js`: the 3D bench. `js/main.js`: modes and panels.
- After changing the firmware's screens, run `sim/build_wasm.sh`.
- To rebuild the 3D parts (needs Blender, Chrome and Node), run `lab/tools/build.sh`.
