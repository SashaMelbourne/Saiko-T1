# Run inside the same disposable DBus session, after normal captures.
mkdir -p clock
kill "$shellpid" 2>/dev/null || true
wait "$shellpid" || true
setfont 'Liberation Sans' 10
launch
measure clock/initial
for kerning in on off;do
    for value in 11:11 18:08;do
        key="clock/$kerning-${value/:/}"
        echo "$value $kerning" >"$XDG_RUNTIME_DIR/sample.tmp"
        mv "$XDG_RUNTIME_DIR/sample.tmp" "$XDG_RUNTIME_DIR/sample"
        sleep .5
        measure "$key"
        spectacle -b -n -m -o "$PWD/screen.png" >>screen.log 2>&1
        ffmpeg -y -loglevel error -i screen.png -vf "crop=140:72:0:0" -frames:v 1 "$key.png"
    done
done
