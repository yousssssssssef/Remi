#!/bin/zsh
# Rebuilds models/parts.glb: draws the board artwork, models the parts in Blender, compresses the geometry.
set -euo pipefail
cd "${0:A:h}/.."
TMP=${TMP_DIR:-$(mktemp -d)}
node tools/make_textures.mjs "$TMP/tex"
blender -b --factory-startup --python-exit-code 1 -P tools/build_parts.py -- "$TMP/tex" "$TMP/parts.glb" --save | grep -E "TRIANGLES|Error|error" || true
npx -y @gltf-transform/cli@4 meshopt "$TMP/parts.glb" models/parts.glb --level medium
ls -la models
