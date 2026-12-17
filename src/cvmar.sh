#!/bin/sh
# CVA1 members are complete newline-terminated CVM object streams.
set -eu
root=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
if [ "$#" = 1 ] && [ "$1" = --version ]; then
    exec "$root/bin/cvmpp" --version
fi
[ "$#" -ge 2 ] || { echo 'usage: cvmar archive.cva member.cvo ...' >&2; exit 2; }
out=$1
shift
case "$out" in -*) out=./$out;; esac
tmp=$(mktemp "$out.XXXXXXXX")
trap 'rm -f "$tmp"' EXIT
printf 'CVA1\n' >"$tmp"
for member do
    case "$(head -n 1 <"$member")" in
        CVO1|CVO2) ;;
        *) echo "invalid object: $member" >&2; exit 1;;
    esac
    cat <"$member" >>"$tmp"
done
mv "$tmp" "$out"
