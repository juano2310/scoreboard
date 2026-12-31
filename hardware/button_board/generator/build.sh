#!/bin/sh
# Schematic, board, rule check and fab files. Needs KiCad 7 with its Python module.
# Run from this folder: sh build.sh
set -e
cd "$(dirname "$0")"
N=scoreboard_buttons; K=../kicad; F=../fab; W=$(mktemp -d)
cp *.py "$W"; ( cd "$W" && python3 gen_sch.py && python3 gen_pcb.py )
rm -rf "$K/scoreboard.pretty"; cp -r "$W/$N/scoreboard.pretty" "$K/"
cp "$W/$N/$N.kicad_sch" "$W/$N/$N.kicad_pcb" "$K/"
python3 check.py "$K/$N"
rm -rf "$F/gerbers"; mkdir -p "$F/gerbers"
kicad-cli pcb export gerbers -o "$F/gerbers/" --subtract-soldermask \
  -l F.Cu,B.Cu,F.Paste,B.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts "$K/$N.kicad_pcb" > /dev/null
kicad-cli pcb export drill -o "$F/gerbers/" --excellon-separate-th "$K/$N.kicad_pcb" > /dev/null
( cd "$F/gerbers" && rm -f "../gerbers_$N.zip" && zip -qX "../gerbers_$N.zip" * )
kicad-cli pcb export pos --format csv --units mm --side both --exclude-fp-th -o "$F/pos.csv" "$K/$N.kicad_pcb" > /dev/null
kicad-cli sch export pdf -o "../${N}_schematic.pdf" "$K/$N.kicad_sch" > /dev/null
rm -rf "$W"
echo "done: $F/gerbers_$N.zip"
