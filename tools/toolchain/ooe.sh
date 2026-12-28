#!/bin/sh
# ooe.sh: an ooe-6502 build for the tests on the emulator (test/oo2, test/): ooe-6502 at the commit
# tools/toolchain/ooe-6502.pin names (its first line), fetched by sibling.sh, its source unpacked and its test API's
# library built (the target emu_test_api alone), once per pin, in ${XDG_CACHE_HOME:-~/.cache}/oodos/ooe-6502-PIN.
# The build's folder is printed: what OOE_6502_BUILD names. The tests boot the kits in the source beside it.
#
# tools/check.sh calls it when OOE_6502_BUILD is not set. Moving the pin: AGENTS.md, "Testing".
set -eu
here=$(cd "$(dirname "$0")" && pwd)
pin=$(sed -n '1{s/[[:space:]].*//;p;}' "$here/ooe-6502.pin")
[ -n "$pin" ] || { echo "ooe.sh: no commit in tools/toolchain/ooe-6502.pin" >&2; exit 1; }
cache=${XDG_CACHE_HOME:-$HOME/.cache}/oodos
dir=$cache/ooe-6502-$pin

if [ ! -f "$dir/.built" ]; then
    repo=$(sh "$here/sibling.sh" ooe-6502 "$pin")
    work=$(mktemp -d "$cache/ooe-6502-$pin.XXXXXX")
    mkdir "$work/src"
    git -c safe.directory='*' -C "$repo" archive --format=tar "$pin" | tar xf - -C "$work/src"
    # The build is made where it will stay: CMake's cache holds its paths, and the tests find the kits by them.
    if [ -e "$dir" ] || ! mv -T "$work" "$dir" 2>/dev/null; then
        rm -rf "$work"
        [ -f "$dir/.built" ] && { echo "$dir/build"; exit 0; }
        echo "ooe.sh: $dir is there and not built (another build, or one that failed): remove it" >&2
        exit 1
    fi
    jobs=$(nproc 2>/dev/null || echo 4)
    if ! { cmake -S "$dir/src" -B "$dir/build" -DCMAKE_BUILD_TYPE=Release -DEMU_BUILD_TESTS=ON -DEMU_SANITIZE=OFF \
               -DEMU_COVERAGE=OFF &&
           cmake --build "$dir/build" --target emu_test_api -j "$jobs"; } > "$dir/build.log" 2>&1
    then
        tail -30 "$dir/build.log" >&2
        echo "ooe.sh: ooe-6502 $pin didn't build (the log: $dir/build.log)" >&2
        exit 1
    fi
    echo "$pin" > "$dir/.built"
fi
echo "$dir/build"
