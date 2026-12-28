#!/bin/sh
# sibling.sh: another OOCS repository at a pinned commit, fetched from the forge once per pin and kept in the cache;
# its path is printed. What is kept is a bare git repository holding that one commit (and any REF asked for), which
# is all the build reads: `git archive PIN`, or a clone of a tag.
#
#   sibling.sh NAME PIN [REF...]    NAME: oocc, oofs, oobasic, ooap, ooe-6502; PIN: the whole commit id;
#                                   REF: a ref to fetch too (refs/tags/ooap-0.5)
#
# Where from, the first that is there:
#   SIBLING_URL          where the repositories are: NAME is put after it. An address, or a folder of checkouts (on a
#                        machine with no login for the forge, the copies it was sent)
#   origin's address     with oodos replaced by NAME: at a desk, with the login this checkout uses
#   GITHUB_SERVER_URL    and the owner's part of GITHUB_REPOSITORY, which the fleet's Actions runner gives every step
#                        of a job: a job's clone has no origin, and the siblings are the same owner's on the same
#                        server, read there with no login
# No address is written in this repository. The cache is ${XDG_CACHE_HOME:-~/.cache}/oodos/NAME-PIN.git.
set -eu
[ $# -ge 2 ] || { echo "usage: sibling.sh NAME PIN [REF...]" >&2; exit 2; }
name=$1
pin=$2
shift 2
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
cache=${XDG_CACHE_HOME:-$HOME/.cache}/oodos
dir=$cache/$name-$pin.git

if [ ! -f "$dir/.fetched" ]; then
    if [ -n "${SIBLING_URL:-}" ]; then
        url=${SIBLING_URL%/}/$name
    elif o=$(git -c safe.directory='*' -C "$root" remote get-url origin 2>/dev/null); then
        url=$(echo "$o" | sed "s#/oodos\(\.git\)*\$#/$name.git#")
    elif [ -n "${GITHUB_SERVER_URL:-}" ] && [ -n "${GITHUB_REPOSITORY:-}" ]; then
        url=$GITHUB_SERVER_URL/${GITHUB_REPOSITORY%/*}/$name.git
    else
        echo "sibling.sh: no origin, and no GITHUB_SERVER_URL and GITHUB_REPOSITORY (a job's): set SIBLING_URL" >&2
        exit 1
    fi
    mkdir -p "$cache"
    # fetched beside the cache's folder, then moved into place: two fetches at once never share a half-made one
    work=$(mktemp -d "$cache/$name-$pin.XXXXXX")
    echo "sibling.sh: $name $pin from $url" >&2
    refs=
    for r in "$@"; do refs="$refs $r:$r"; done
    # shellcheck disable=SC2086 # (refs is words)
    if ! { git init -q --bare "$work" && GIT_TERMINAL_PROMPT=0 git -C "$work" fetch -q --depth 1 "$url" "$pin" $refs; } >&2
    then
        echo "sibling.sh: no $name $pin from $url" >&2
        rm -rf "$work"
        exit 1
    fi
    touch "$work/.fetched"
    if ! mv -T "$work" "$dir" 2>/dev/null; then
        [ -f "$dir/.fetched" ] || { echo "sibling.sh: can't put $name at $dir" >&2; exit 1; }
        rm -rf "$work"                  # (another fetch put it there first)
    fi
fi
echo "$dir"
