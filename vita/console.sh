#!/usr/bin/env bash
# The game on a PS Vita over Wi-Fi, and its logs back.
#
#   vita/console.sh ip <address>      remember the console's address (or set VITA_IP)
#   vita/console.sh vpk               upload Jet2-vita.vpk to ux0:data/, to install it in VitaShell
#   vita/console.sh install           replace the installed game's eboot.bin with the one just built (read back)
#   vita/console.sh pull [dir]        download the logs and the newest crash dump (vita/build/console/<date-time>)
#   vita/console.sh ls [path]         list a folder (ux0:/data/jet2/)
#   vita/console.sh get <path> [dir]  download one file
#   vita/console.sh run | stop        start or close the game (the vitacompanion plugin only)
#
# The FTP server is VitaShell's (SELECT, with START > Main settings > SELECT button set to FTP; stay in it) or the
# vitacompanion plugin's (always on). Both use port 1337 (VITA_FTP_PORT).
#
# vpk and install keep the build they send in vita/build/console/installed: a crash dump is read with its eboot.elf.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
TITLE=VJET2VITA
PACK=ux0:/data/jet2
OUT=$ROOT/vita/build/out
KEPT=$ROOT/vita/build/console
IP_FILE=$ROOT/vita/build/.vita_ip
PORT=${VITA_FTP_PORT:-1337}

usage() { sed -n '2,15p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }
[ $# -ge 1 ] || usage
if [ "$1" = ip ]; then
    [ -n "${2:-}" ] || usage
    mkdir -p "$(dirname "$IP_FILE")"
    echo "$2" > "$IP_FILE"
    exit
fi
IP=${VITA_IP:-$(cat "$IP_FILE" 2>/dev/null || true)}
[ -n "$IP" ] || { echo "no address yet: $0 ip <address> (VitaShell shows it after SELECT)" >&2; exit 2; }
URL=ftp://$IP:$PORT
ftp() { curl -sS --connect-timeout 5 --ftp-method nocwd "$@"; }
names() { curl -s --connect-timeout 5 "$URL/$1/" | tr -d '\r' | awk '{ print $NF }'; }
need_ftp() {
    curl -s --connect-timeout 5 -o /dev/null "$URL/" && return
    echo "no FTP at $IP:$PORT: open VitaShell and press SELECT, or check that vitacompanion is on" >&2
    exit 1
}
send() { timeout 3 bash -c 'printf "%s\n" "$2" > "/dev/tcp/$1/1338"' _ "$IP" "$1" 2>/dev/null; }
keep() { mkdir -p "$KEPT/installed"; cp -p "$OUT"/eboot.{elf,velf,bin} "$KEPT/installed/"; }

case "$1" in
vpk)
    need_ftp
    ftp -T "$ROOT/Jet2-vita.vpk" "$URL/ux0:/data/Jet2-vita.vpk"
    keep
    echo "in ux0:data/Jet2-vita.vpk: open it in VitaShell to install it"
    ;;
install)
    need_ftp
    names ux0:/app | grep -qx "$TITLE" || { echo "$TITLE is not installed: the first time needs the VPK ($0 vpk)" >&2; exit 1; }
    companion=""
    if send destroy; then companion=1; sleep 2; fi
    ftp -T "$OUT/eboot.bin" "$URL/ux0:/app/$TITLE/eboot.bin"
    back=$(mktemp); trap 'rm -f "$back"' EXIT
    ftp "$URL/ux0:/app/$TITLE/eboot.bin" -o "$back"
    cmp -s "$OUT/eboot.bin" "$back" || { echo "eboot.bin on the console differs: run install again" >&2; exit 1; }
    keep
    echo "eboot.bin installed and read back"
    [ -z "$companion" ] || { send "launch $TITLE" && echo "game started"; }
    ;;
pull)
    need_ftp
    TO=${2:-$KEPT/$(date +%Y%m%d-%H%M%S)}
    mkdir -p "$TO"
    ftp "$URL/$PACK/jsrf.log" -o "$TO/jsrf.log" 2>/dev/null && echo "got jsrf.log" || echo "no jsrf.log in $PACK: the game stopped before its first line, or its files are not there"
    last=$(names "$PACK/logs" | grep '\.log$' | sort | tail -1 || true)
    [ -z "$last" ] || { ftp "$URL/$PACK/logs/$last" -o "$TO/$last" && echo "got logs/$last"; }
    dump=$(names ux0:/data | grep -E '\.psp2dmp(\.gz)?$' | sort -t- -k2 | tail -1 || true)
    [ -z "$dump" ] || { ftp "$URL/ux0:/data/$dump" -o "$TO/$dump" && echo "got $dump"; }
    echo "in $TO"
    ;;
ls) need_ftp; p=${2:-$PACK}; curl -sS --connect-timeout 5 "$URL/${p%/}/" ;;   # (a listing needs the folder entered)
get)
    [ -n "${2:-}" ] || usage
    need_ftp
    mkdir -p "${3:-.}"
    ftp "$URL/$2" -o "${3:-.}/$(basename "$2")"
    ;;
run) send "launch $TITLE" || { echo "no vitacompanion at $IP: start the game on the console" >&2; exit 1; } ;;
stop) send destroy || { echo "no vitacompanion at $IP: close the game on the console" >&2; exit 1; } ;;
*) usage ;;
esac
