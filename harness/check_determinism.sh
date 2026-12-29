#!/bin/sh
set -u

vectors=100
keep=0
while getopts 'n:kh' option; do
    case "$option" in
        n) vectors=$OPTARG ;;
        k) keep=1 ;;
        h) printf 'Usage: %s [-n vectors] [-k] [family ...]\n' "$0"; exit 0 ;;
        *) exit 2 ;;
    esac
done
shift "$((OPTIND - 1))"

case "$vectors" in
    ''|*[!0-9]*) echo "A positive vector count is required." >&2; exit 2 ;;
esac
[ "$vectors" -gt 0 ] || exit 2
[ "$#" -gt 0 ] || set -- mlkem hqc mldsa slhdsa falcon xmss ascon-aead ascon-hash cross
for family do
    case "$family" in
        ''|*[!a-zA-Z0-9_-]*) printf 'Invalid family name: %s\n' "$family" >&2; exit 2 ;;
    esac
done

repo=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd) || exit 2
work=$(mktemp -d "${TMPDIR:-/tmp}/pqhedge-determinism.XXXXXX") || exit 2
cleanup() {
    if [ "$keep" -eq 1 ]; then
        printf '# Generated trees and logs were kept in %s\n' "$work"
    else
        rm -rf "$work"
    fi
}
trap cleanup 0
trap 'exit 1' HUP INT TERM

count_vectors() {
    find "$1" -type f -name '*.rsp' -exec grep -Hc '^count = ' {} + |
        awk -F: -v expected="$vectors" '
            $NF != expected { invalid = 1 }
            END { if (!NR || invalid) exit 1; print NR }
        '
}

failed=0
index=0
for family do
    index=$((index + 1))
    first="$work/$index/a"
    second="$work/$index/b"
    mkdir -p "$first" "$second" || exit 2

    # The output path is compiled into each generator, so both directories are isolated.
    if make -s -C "$repo" "BUILD=$first/build" "RSPDIR=$first/rsp" "KATNUM=$vectors" "gen-$family" > "$first/build.log" 2>&1 &&
       make -s -C "$repo" "BUILD=$second/build" "RSPDIR=$second/rsp" "KATNUM=$vectors" "gen-$family" > "$second/build.log" 2>&1 &&
       count=$(count_vectors "$first/rsp") &&
       diff -r "$first/rsp" "$second/rsp" > "$work/$index/diff.log" 2>&1; then
        printf 'ok %d - %s: %s files, %s vectors per file\n' "$index" "$family" "$count" "$vectors"
    else
        printf 'not ok %d - %s: generation, vector count or comparison failed\n' "$index" "$family"
        failed=1
        keep=1
    fi
done

printf '1..%s\n' "$index"
exit "$failed"
