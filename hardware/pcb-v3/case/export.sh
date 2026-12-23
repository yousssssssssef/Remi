#!/bin/sh
# Set CAD to the path of the local SolidCraft CLI if it isn't on PATH.
set -eu
cd "$(dirname "$0")"
project="$PWD/project"
pose='front_opens=0,glass_opens=0,screen_opens=0,knob_opens=0,barrier_opens=0,power_opens=0,back_opens=0,ring_opens=0'
python3 check_fit.py
"${CAD:-cad}" "$project" --pose "$pose" --check 'no_collisions(sweep: [])' \
    --gap battery:booster,back,barrier,cam_cable --gap booster:back,barrier \
    --gap cam_cable:barrier,spacers --gap barrier:light_parts,s3 \
    --gap screen:charger,s3,amp --picture "$PWD/closed.png"
"${CAD:-cad}" "$project" --picture "$PWD/exploded.png"
"${CAD:-cad}" "$project" --3mf "$PWD/remi.3mf"
