#!/bin/sh
set -eu
root=$(CDPATH='' cd "$(dirname "$0")/.." && pwd)
bin=${CVM_BINDIR:-$root/bin}
usage() {
    cat <<'HELP'
Usage: cvmcc [options] input.c [more.c file.cvo ...]
  -o FILE             output path (default a.cvm when linking)
  -g                  emit source metadata (-O0), link a companion .cvmd
  -E                  preprocess one file (default stdout)
  -S                  write one syntax tree (.tree)
  -c                  compile one object (.cvo)
  -fsyntax-only       check syntax without generating code
  -I DIR              add a header directory, searched in order
  -D NAME[=VALUE]     define an object macro (default 1)
  -U NAME             undefine a macro
  -nostdinc           omit CVM's built-in header directory
  -mcvm1, -mcvm2      legacy or compact VM image (default -mcvm2)
  -O0, -O1, -O2       baseline, optimize temporaries, promote locals (default -O2)
  -std=c89            select the supported C dialect
  -v                  print stages on stderr
  -h, --help          show this help
  -L DIR, -l NAME     search DIR for libNAME.cva
  -Map FILE           write a linker symbol and resource report
  --gc-sections       keep only sections reachable from main
  --standalone        package the hosted VM and image as one executable
HELP
}
fail() { echo "cvmcc: $*" >&2; exit 2; }
stage() { if [ "$verbose" = yes ]; then echo "+ $*" >&2; fi; "$@"; }
headers=$root/include
scratch=$root/build
if [ -d "$root/share/cvm/include" ]; then
    headers=$root/share/cvm/include
    scratch=${TMPDIR:-/tmp}
fi
tmp=$(mktemp -d "$scratch/cvmcc.XXXXXXXX")
trap 'rm -rf "$tmp"' EXIT
listing= collect= standalone=
: > "$tmp/dirs"
: > "$tmp/libs"
mode=link target=-mcvm2 debug= opt= output= pending= verbose=no options=yes n=0
# Collect paths and options separately so flags can follow the input files.
# Read each argument back literally, including spaces and shell metacharacters.
parse() {
    for arg do
        if [ "$pending" ]; then
            [ -n "$arg" ] || fail "empty argument for $pending"
            arg=$pending$arg
            pending=
        elif [ "$options" = no ]; then
            case "$arg" in -*) arg=./$arg;; esac
        fi
        case "$arg" in
        --) options=no;;
        -h|--help) usage; exit 0;;
        -v) verbose=yes;;
        -std=c89|-std=c90|-ansi) ;;
        -E|-S|-c|-fsyntax-only)
            [ "$mode" = link ] || fail 'choose one stop option'
            mode=$arg;;
        -mcvm1|-mcvm2) target=$arg;;
        -g) debug=-g;;
        -O) opt=-O1;;
        -O0|-O1|-O2) opt=$arg;;
        -I|-D|-U|-o|-L|-l|-Map) pending=$arg;;
        -I*|-D*|-U*|-nostdinc) printf '%s\n' "$arg" >> "$tmp/ppargs";;
        -L*) printf '%s\n' "${arg#-L}" >> "$tmp/dirs";;
        -l*) printf '%s\n' "${arg#-l}" >> "$tmp/libs";;
        -Map*) listing=${arg#-Map};;
        --gc-sections) collect=--gc-sections;;
        --standalone) standalone=yes;;
        -o*) [ -z "$output" ] || fail 'duplicate -o'; output=${arg#-o};;
        -*) fail "unknown option $arg (try --help)";;
        *.c|*.cvo|*.cva)
            n=$((n+1))
            printf '%s\n' "$arg" >> "$tmp/inputs"
            first=$arg;;
        *) fail "unsupported input: $arg";;
        esac
    done
}
for arg do
    case "$arg" in *'
'*) fail 'newline in argument';; esac
done
: > "$tmp/ppargs"
parse "$@"
if [ "$debug" ]; then
    [ "${opt:--O0}" = -O0 ] || fail '-g requires -O0'
    opt=-O0
fi
opt=${opt:--O2}
[ -z "$pending" ] || fail "missing argument for $pending"
[ "$n" -gt 0 ] || fail 'missing input (try --help)'
if [ "$mode" != link ] && { [ -s "$tmp/libs" ] || [ "$standalone$collect$listing" ]; }; then fail 'link options require linking'; fi
[ "$mode" = link ] || [ "$n" = 1 ] || fail "$mode requires one source"
set --
while IFS= read -r arg; do set -- "$@" "$arg"; done < "$tmp/ppargs"
case "$mode" in
    -E) file=pre; output=${output:--};;
    -S) file=tree; output=${output:-${first%.c}.tree};;
    -c) file=1.cvo; output=${output:-${first%.c}.cvo};;
    -fsyntax-only) [ -z "$output" ] || fail '-o conflicts with -fsyntax-only';;
    link) file=image; output=${output:-a.cvm};;
esac
i=0
while IFS= read -r input; do
    i=$((i+1))
    case "$input" in
    *.cvo|*.cva)
        [ "$mode" = link ] || fail "$mode requires a C source"
        cp "$input" "$tmp/$i.cvo";;
    *.c)
        stage "$bin/cvmpp" "$input" "$headers" "$tmp/locations" "$@" > "$tmp/pre"
        [ "$mode" != -E ] || continue
        stage "$bin/cvmscan" < "$tmp/pre" > "$tmp/tok"
        stage "$bin/cvmparse" $debug --locations "$tmp/locations" < "$tmp/tok" > "$tmp/tree"
        if [ "$mode" != -S ] && [ "$mode" != -fsyntax-only ]; then
            stage "$bin/cvmgen" $debug "$opt" "$target" < "$tmp/tree" > "$tmp/$i.cvo"
        fi;;
    esac
done < "$tmp/inputs"
[ "$mode" != -fsyntax-only ] || exit 0
if [ "$mode" = link ]; then
    set --
    i=1
    while [ "$i" -le "$n" ]; do set -- "$@" "$tmp/$i.cvo"; i=$((i+1)); done
    printf '%s\n' "$root/lib" >> "$tmp/dirs"
    while IFS= read -r lib; do
        found=
        while IFS= read -r dir; do
            if [ -f "$dir/lib$lib.cva" ]; then
                set -- "$@" "$dir/lib$lib.cva"
                found=yes
                break
            fi
        done < "$tmp/dirs"
        [ "$found" ] || fail "library not found: $lib"
    done < "$tmp/libs"
    if [ "$debug" ]; then
        [ "$output" != - ] || fail '-g requires an output filename'
        set -- -g "$tmp/map" "$@"
    fi
    if [ "$listing" ]; then
        [ "$listing" != "$output" ] || fail 'link map conflicts with output'
        set -- -Map "$tmp/listing" "$@"
    fi
    stage "$bin/cvmld" "$target" $collect "$@" > "$tmp/image"
    if [ "$listing" ]; then cat "$tmp/listing" > "$listing"; fi
    if [ "$standalone" ]; then
        [ "$output" != - ] && [ -z "$debug" ] || fail 'standalone needs a filename and a non-debug build'
        stage "$bin/cvm" --pack "$tmp/image" > "$tmp/program"
        file=program
    fi
fi
case "$output" in
    -) cat "$tmp/$file"; exit 0;;
    -*) output=./$output;;
esac
cp "$tmp/$file" "$output"
if [ "$file" = program ]; then chmod +x "$output"; fi
if [ "$mode" = link ]; then
    companion=${output%.cvm}.cvmd
    if [ "$debug" ]; then
        cp "$tmp/map" "$companion"
    elif [ -f "$companion" ] && [ "$(head -n 1 "$companion")" = CVMD1 ]; then
        # Even a symbol rename can leave the executable byte-for-byte identical.
        rm -f "$companion"
    fi
fi
