#!/usr/bin/env bash
# Keep the original pixels. Omit only the empty wallpaper between the panels.
set -eu
data=$(realpath "$1")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
images=()
for family in Inter Noto_Sans Adwaita_Sans Cantarell DejaVu_Sans Liberation_Sans;do
    sides=()
    for theme in light dark;do
        file="$tmp/$theme-$family.png"
        ffmpeg -y -loglevel error -i "$data/restart/$theme-1.25-$family-10.png" \
             -filter_complex "[0:v]split=3[a][b][c];[a]crop=136:68:0:0[l];[b]crop=250:68:835:0[m];[c]crop=194:68:1726:0[r];[l][m][r]hstack=inputs=3" \
             -frames:v 1 "$file"
        sides+=(-i "$file")
    done
    ffmpeg -y -loglevel error "${sides[@]}" -filter_complex hstack -frames:v 1 "$tmp/$family.png"
    images+=(-i "$tmp/$family.png")
done
ffmpeg -y -loglevel error "${images[@]}" -filter_complex vstack=inputs=6 -frames:v 1 panels.png
ffmpeg -y -loglevel error -i "$data/clock/on-1111.png" -i "$data/clock/on-1808.png" \
    -i "$data/clock/off-1111.png" -i "$data/clock/off-1808.png" -filter_complex \
    "[0:v][1:v]hstack[a];[2:v][3:v]hstack[b];[a][b]vstack" -frames:v 1 clock.png
