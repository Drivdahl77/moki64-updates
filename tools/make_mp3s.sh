#!/bin/bash
# Sounds for tests/mp3.cpp, made with ffmpeg; each .pcm is what ffmpeg makes of the .mp3. Usage: make_mp3s.sh DIR
set -e; D=$1; mkdir -p "$D"; F="ffmpeg -hide_banner -loglevel error -y"
$F -f lavfi -i "aevalsrc='0.35*sin(2*PI*(200+90*t)*t)+0.25*sin(2*PI*1870*t)*lt(mod(t,0.5),0.06)+0.2*random(0)*lt(mod(t,0.7),0.03)|0.35*sin(2*PI*(330+40*t)*t)+0.3*random(1)*lt(mod(t+0.2,0.9),0.05)':s=48000:d=11" "$D/src.wav"
one(){ n=$1; shift; $F -i "$D/src.wav" "$@" -map_metadata -1 "$D/$n.mp3"; $F -i "$D/$n.mp3" -f s16le "$D/$n.pcm"; }
one cbr320 -ar 44100 -c:a libmp3lame -b:a 320k; one cbr128 -ar 44100 -c:a libmp3lame -b:a 128k; one vbr -ar 48000 -c:a libmp3lame -q:a 2; one low -ar 44100 -c:a libmp3lame -b:a 48k
one mono -ac 1 -ar 32000 -c:a libmp3lame -b:a 64k; one m2 -ar 22050 -c:a libmp3lame -b:a 32k; one m25 -ar 11025 -ac 1 -c:a libmp3lame -b:a 8k; one plain -ar 44100 -c:a libshine -b:a 192k; one noinfo -ar 44100 -c:a libmp3lame -write_xing 0 -b:a 160k
