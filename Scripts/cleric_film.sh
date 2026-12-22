#!/bin/bash
# Encode a local 30, 60 or 120 fps Development film and inspect frames from the same clock.
set -euo pipefail
cd "$(dirname "$0")/.."
folder="${1:?Pass a test label and one or more film names}"
shift
tool="${FFMPEG:-$PWD/Saved/ValeStudio/ffmpeg}"
outdir="${PRISTON_REPORT:-$HOME/Desktop/Priston-Cleric}/$folder"
for take in "$@"; do
  path="$HOME/Library/Containers/io.github.svoltolini.Priston/Data/Cleric/$folder/$take/Saved/Cleric"
  out="$outdir/$take"
  size=$(grep -oE 'BELL_VIEW [0-9]+x[0-9]+' "$out.log" | cut -d' ' -f2)
  frames=$(grep 'PristonTour PASS ' "$out.log" | sed -En 's/.*frames=([0-9]+).*/\1/p')
  test "$frames" -gt 0
  fps=$(grep -oE 'FPS=[0-9]+' "$out.args" | cut -d= -f2)
  case "$fps" in 30|60|120) ;; *) exit 2;; esac
  test "$(stat -f %z "$path.bgra")" -eq "$((${size%x*} * ${size#*x} * 4 * frames))"
  test "$(stat -f %z "$path.pcm")" -eq "$((96000 * frames / fps))"
  "$tool" -v error -y -f rawvideo -pix_fmt bgra -s "$size" -r "$fps" -i "$path.bgra" \
    -f s16le -ar 24000 -ac 2 -i "$path.pcm" -c:v libx264 -crf 16 -pix_fmt yuv420p \
    -c:a aac -b:a 192k -movflags +faststart "$out.mp4"
  "$tool" -v error -y -i "$out.mp4" -vf 'fps=2,scale=384:-2,tile=4x6' -frames:v 1 "$out.jpg"
  "$tool" -v info -i "$out.mp4" -af volumedetect -f null - 2>&1 | grep -E 'duration|mean_volume|max_volume'
done
