#!/bin/sh
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export QA_GROUPS="$tmp/groups" QA_LOG="$tmp/log"
touch "$QA_GROUPS" "$QA_LOG"
cat > "$tmp/getent" <<'STUB'
#!/bin/sh
case "$1:$2" in
    passwd:vdr|group:audio) exit 0 ;;
    group:render) [ "${QA_RENDER:-1}" = 1 ] ;;
    *) exit 2 ;;
esac
STUB
cat > "$tmp/id" <<'STUB'
#!/bin/sh
printf 'vdr '
tr '\n' ' ' < "$QA_GROUPS"
echo
STUB
cat > "$tmp/adduser" <<'STUB'
#!/bin/sh
[ "$1" = vdr ]
echo "$2" >> "$QA_LOG"
echo "$2" >> "$QA_GROUPS"
STUB
chmod +x "$tmp/getent" "$tmp/id" "$tmp/adduser"
export PATH="$tmp:$PATH"
sh debian/postinst abort-upgrade
test ! -s "$QA_LOG"
QA_RENDER=0 sh debian/postinst configure
test "$(cat "$QA_LOG")" = audio
sh debian/postinst configure
sh debian/postinst configure
test "$(cat "$QA_LOG")" = "$(printf 'audio\nrender')"
echo PACKAGING_DEVICE_GROUPS=PASS
