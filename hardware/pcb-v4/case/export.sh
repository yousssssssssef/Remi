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
    --gap knob_board:capacitor,lead_vcc,lead_gnd,lead_lr,lead_sck,lead_ws,lead_sd,shell \
    --gap capacitor:amp,screen,lead_sd --gap lead_vcc:s3,lead_gnd --gap lead_lr:lead_gnd,lead_sck,knob_board --gap knob:shell \
    --gap screen:charger,s3,amp --picture "$PWD/closed.png"
"${CAD:-cad}" "$project" --pose "$pose" --show board,print_front,s3,knob_board,amp,charger,capacitor,mic,lead_vcc,lead_gnd,lead_lr,lead_sck,lead_ws,lead_sd --view top,iso --picture "$PWD/assembly.png"
"${CAD:-cad}" "$project" --picture "$PWD/exploded.png"
"${CAD:-cad}" "$project" --3mf "$PWD/remi.3mf"
for part in board knob shell; do
    file="$part"
    if [ "$part" = board ]; then file=fit-blank; fi
    "${CAD:-cad}" "$project" --only "$part.part" --stl "$PWD/$file.stl" --on-bed
done
for part in shell knob; do
    "${CAD:-cad}" "$project" --only "$part.part" --check 'min_wall >= 1.2 mm'
done
python3 press_check.py
python3 check_print.py
"${CAD:-cad}" "$project" --pose "$pose" --show mic,lead_lr,lead_gnd,lead_vcc,lead_sck,lead_ws,lead_sd --view top,under --picture "$PWD/microphone.png"
