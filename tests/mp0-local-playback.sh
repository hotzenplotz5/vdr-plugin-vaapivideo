#!/usr/bin/env bash
# MP.0 local baseline. Run interactively on an idle yaVDR host.
set -euo pipefail
export LC_ALL=C
d=$(mktemp -d /var/tmp/MP0.XXXXXXXX)
trap 'rm -rf -- "$d"' EXIT
cd "$d"
printf '1\n00:00:01,000 --> 00:00:27,000\nMP.0 Untertitel\n' > test.srt
ffmpeg -nostdin -loglevel error -f lavfi -i testsrc2=size=640x360:rate=25 \
  -f lavfi -i sine=frequency=440 -f lavfi -i sine=frequency=880 -i test.srt \
  -map 0:v -map 1:a -map 2:a -map 3:s -t 30 -c:v libx264 -preset ultrafast \
  -threads 2 -g 25 -c:a aac -c:s srt -metadata:s:a:0 language=deu \
  -metadata:s:a:1 language=eng -metadata:s:s:0 language=deu test.mkv
ffmpeg -nostdin -loglevel error -i test.mkv -map 0:v -map 0:a:0 -t 6 -c copy test.mp4
printf 'MP0 invalid input\n' > broken.mkv
for f in test.mkv test.mp4; do
  ffprobe -v error -show_entries stream=codec_name -of csv=p=0 "$f"
done
chmod 644 test.mkv test.mp4 broken.mkv
chmod 755 "$d"
echo "Testdatei: $d/test.mkv"
if [[ ${1:-} = --fixtures ]]; then exit 0; fi
[[ ${1:-} = --tv ]] || exit 2
systemctl is-active --quiet vdr
dpkg-query -W vdr vdr-plugin-vaapivideo vdr-plugin-suiteosd
grep '^OSDSkin =' /var/lib/vdr/setup.conf || true
svdrpsend PLUG vaapivideo STAT
journalctl -u vdr -n 1 --no-pager -o cat | grep -q .
idle() {
  local t
  t=$(svdrpsend LSTT)
  if ! grep -Eq '^250[ -]|^550 No (active )?timers' <<< "$t" ||
     awk '/^250[ -]/ {sub(/^250[ -][0-9]+ +/, ""); if (!/^[0-9]+:/ || int(($0+0)/8)%2) busy=1} END {exit !busy}' <<< "$t"; then
    echo "Abbruch: laufender Aufnahmetimer oder Timerstatus unklar."
    return 1
  fi
}
idle
echo "Nur bei freiem VDR ohne laufende Aufnahme oder Wiedergabe fortfahren."
echo "Optional zuerst test.mkv im vaapivideo-Browser testen, falls erreichbar."
echo "Danach zu Live-TV wechseln. Beim MKV-Test OK, Pause, Play, Audio und Untertitel prüfen."
read -r -p "Live-TV aktiv und Test starten? ja eingeben: " answer </dev/tty
[[ $answer = ja ]] || exit 1
for f in test.mkv test.mp4 broken.mkv missing.mkv; do
  idle
  start=$(date '+%Y-%m-%d %H:%M:%S')
  echo "=== $f ==="
  reply=$(svdrpsend PLUG vaapivideo PLAY "$d/$f") || true
  echo "$reply"
  if ! grep -q '^900 ' <<< "$reply"; then echo "Start nicht bestätigt"; exit 1; fi
  for i in {1..12}; do
    sleep 1
    log=$(journalctl -u vdr --since "$start" -o cat --no-pager |
      grep -F "vaapivideo/mediaplayer:" | grep -F "'$d/$f'" || true)
    if grep -Eq "opened '|avformat_open_input.*failed|avformat_find_stream_info.*failed|no video or audio stream" <<< "$log"; then break; fi
  done
  echo "$log"
  result=UNGEPRUEFT
  if grep -Fq "opened '$d/$f'" <<< "$log"; then
    result=OPENED
  elif grep -Eq 'avformat_open_input.*failed|avformat_find_stream_info.*failed|no video or audio stream' <<< "$log"; then
    result=OPEN_FAILED
  fi
  echo "MP0 $f $result"
  echo "Ende abwarten oder stoppen, ggf. Dateibrowser verlassen."
  read -r -p "Zurück im Live-TV? ja eingeben: " answer </dev/tty
  [[ $answer = ja ]] || exit 1
done
echo "MP.0 beendet. OPENED bestätigt nur das Öffnen der Datei."
