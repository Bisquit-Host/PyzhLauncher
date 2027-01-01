#!/bin/zsh
# Renders Pyzh and writes the icon in every format. Needs Blender, ImageMagick and Xcode.
set -e; cd "${0:A:h}"; R=1024
${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender} -b --factory-startup --python-exit-code 1 -P pyzh.py -- "$PWD/pyzh.png" $R ${1:-256}
magick -size ${R}x${R} radial-gradient:"#9BEBFF-#2F6BE8" -distort SRT "$((R/2)),$((R/2)) 1.25 0 $((R*38/100)),$((R*34/100))" pyzh.png -composite full.png
swiftc -O render.swift -o /tmp/pyzh-render
python3 make.py ..
rm pyzh.png full.png
