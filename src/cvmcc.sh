#!/bin/sh
set -eu
root=$(CDPATH='' cd "$(dirname "$0")/.." && pwd)
if [ "$#" = 1 ] && [ "$1" = --version ]; then
    exec "$root/bin/cvmpp" --version
fi
bin=${CVM_BINDIR:-$root/bin}
usage() {
    cat <<'HELP'
Usage: cvmcc [options] input.c [more.c module.bas file.cvo ...]
  -o FILE             output path (default a.cvm when linking)
  -g                  emit source metadata (-O0 or -O1), link a companion .cvmd
  -E                  preprocess one file (default stdout)
  -S                  write one syntax tree (.tree)
  -c                  compile one object (.cvo)
  -fsyntax-only       check syntax without generating code
  -I DIR              add a header directory, searched in order
  -D NAME[=VALUE]     define an object macro (default 1)
  -U NAME             undefine a macro
  -MD, -MMD [-MF F]   write Make dependencies with -c (MMD skips built-ins)
  -Wall, -Wshadow     warn about shadowed declarations
  -Werror             fail on enabled warnings
  -fno-link-locations  omit source paths for linker diagnostics in objects
  -nostdinc           omit CVM's built-in header directory
  -gdata              emit global C data types without source stepping
  --basic-pico2       check BASIC functions against Pico 2 resource limits
  -mcvm1, -mcvm2      legacy or compact VM image (default -mcvm2)
  -O0, -O1, -O2       baseline, optimize temporaries, promote locals (default -O2)
  -std=c89            select the supported C dialect
  -v                  print stages on stderr
  --version           print the SDK version
  -h, --help          show this help
  -L DIR, -l NAME     search DIR for libNAME.cva
  -Map FILE           write a linker symbol and resource report
  --check-frame       warn on unsent graphics at normal return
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
link_sites=--link-locations
data_symbols= basic_limits= listing= collect= frame_check= standalone= deps= depfile= shadow= fatal=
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
        --basic-pico2) basic_limits=$arg;;
        -mcvm1|-mcvm2) target=$arg;;
        -gdata) data_symbols=-gdata;;
        -g) debug=-g;;
        -fno-link-locations) link_sites=;;
        -O) opt=-O1;;
        -O0|-O1|-O2) opt=$arg;;
        -I|-D|-U|-o|-L|-l|-Map|-MF) pending=$arg;;
        -I*|-D*|-U*|-nostdinc) printf '%s\n' "$arg" >> "$tmp/ppargs";;
        -L*) printf '%s\n' "${arg#-L}" >> "$tmp/dirs";;
        -l*) printf '%s\n' "${arg#-l}" >> "$tmp/libs";;
        -MD|-MMD) deps=$arg;;
        -MF*) depfile=${arg#-MF};;
        -Wall|-Wshadow) shadow=-Wshadow;;
        -Werror) fatal=-Werror;;
        -Map*) listing=${arg#-Map};;
        --check-frame) frame_check="--wrap-if-used cvm_gfx_dirty __cvm_check_frame";;
        --gc-sections) collect=--gc-sections;;
        --standalone) standalone=yes;;
        -o*) [ -z "$output" ] || fail 'duplicate -o'; output=${arg#-o};;
        -*) fail "unknown option $arg (try --help)";;
        *.c|*.bas|*.cvo|*.cva)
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
    [ "$opt" != -O2 ] || fail '-g requires -O0 or -O1'
    opt=${opt:--O0}
fi
locations=$debug
if [ "$shadow" ] && [ "$mode" != -S ]; then locations=-g; fi
if [ "$mode" != link ] && [ "$mode" != -c ]; then link_sites=; fi
opt=${opt:--O2}
[ -z "$pending" ] || fail "missing argument for $pending"
[ "$n" -gt 0 ] || fail 'missing input (try --help)'
if [ "$mode" != link ] && { [ -s "$tmp/libs" ] || [ "$standalone$collect$listing" ]; }; then fail 'link options require linking'; fi
[ "$mode" = link ] || [ "$n" = 1 ] || fail "$mode requires one source"
set --
oled=
while IFS= read -r arg; do
    set -- "$@" "$arg"
    case "$arg" in
        -DCVM_OLED_ADDRESS=*) oled=$arg;;
        -UCVM_OLED_ADDRESS) oled=;;
    esac
done < "$tmp/ppargs"
case "$mode" in
    -E) file=pre; output=${output:--};;
    -S) file=tree; output=${output:-${first%.*}.tree};;
    -c) file=1.cvo; output=${output:-${first%.*}.cvo};;
    -fsyntax-only) [ -z "$output" ] || fail '-o conflicts with -fsyntax-only';;
    link) file=image; output=${output:-a.cvm};;
esac
if [ "$deps$depfile" ]; then
    [ "$deps" ] && [ "$mode" = -c ] && [ "$output" != - ] || fail 'dependencies require -MD or -MMD with -c and a named output'
    depfile=${depfile:-${output%.*}.d}
    [ "$depfile" != "$output" ] && [ "$depfile" != "$first" ] || fail 'dependency path conflicts with input or output'
fi
i=0
while IFS= read -r input; do
    i=$((i+1))
    case "$input" in
    *.cvo|*.cva)
        [ "$mode" = link ] || fail "$mode requires a C source"
        cp "$input" "$tmp/$i.cvo";;
    *.bas)
        [ -z "$deps" ] || fail 'BASIC has no preprocessor dependencies'
        case "$mode" in -S|-E) fail 'this stage requires C';; esac
        omit=
        [ "$link_sites" ] || omit=-fno-link-locations
        stage "$bin/cvmbasic" ${oled:+"$oled"} $basic_limits $debug $omit "$opt" "$target" "$input" > "$tmp/$i.cvo";;
    *.c)
        stage "$bin/cvmpp" "$input" "$headers" "$tmp/locations" "$@" > "$tmp/pre"
        [ "$mode" != -E ] || continue
        stage "$bin/cvmscan" < "$tmp/pre" > "$tmp/tok"
        stage "$bin/cvmparse" $locations $link_sites --locations "$tmp/locations" < "$tmp/tok" > "$tmp/tree"
        if [ "$mode" != -S ] && [ "$mode" != -fsyntax-only ]; then
            stage "$bin/cvmgen" $debug $data_symbols $shadow $fatal "$opt" "$target" < "$tmp/tree" > "$tmp/$i.cvo"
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
    stage "$bin/cvmld" "$target" $collect $frame_check "$@" > "$tmp/image"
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
if [ "$deps" ]; then
    # Consume the actual include trace, including headers with no tokens.
    TARGET=$output OMIT="$headers/" MODE=$deps awk '
    function quote_path(s,    i,c,out) {
        for(i=1;i<=length(s);i++) {
            c=substr(s,i,1)
            if(c=="$") out=out "$"
            if(c==" " || c=="#" || c==":" || c=="\t") out=out "\\"
            out=out c
        }
        return out
    }
    BEGIN { printf "%s:", quote_path(ENVIRON["TARGET"]) }
    /^@/ {
        path=substr($0,2)
        if(NR>1 && ENVIRON["MODE"]=="-MMD" && index(path,ENVIRON["OMIT"])==1) next
        if(!seen[path]++) printf " %s", quote_path(path)
    }
    END { print "" }
    ' "$tmp/locations" > "$depfile"
fi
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
