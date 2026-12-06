#!/bin/sh
# Inside the oracle's container (run322.sh): gwrun.sh NAME SECONDS runs GWBASIC NAME.BAS under DOSBox with its output
# redirected to NAME.SCR and its standard input left as the keyboard. (With its input redirected too, 3.22 cuts an
# error's message short and returns to DOS, so the input isn't redirected.) GW-BASIC then ends the program, or its
# error, at the Ok prompt and waits for a key, so DOSBox is stopped from outside. DOSBox holds the file's text in a
# buffer until it is closed, so the output can't be watched: DOSBox is given 4 seconds, then stopped (which writes
# the file), and the run is done if the text holds the prompt (Ok, $FF, CR, LF: after a Syntax error 3.22 then
# lists the line for editing, so the prompt needn't be last); if not, it runs again with
# twice the time, up to SECONDS. Prints "prompt N", "exited N" (DOSBox ended by itself) or "timeout N", N the
# seconds of the last run.
n=$1
max=$2
cd /work || exit 1
t=4
while :; do
    rm -f "c/$n.SCR"
    dosbox -conf /work/dosbox.conf -c 'mount c /work/c' -c 'c:' -c "GWBASIC $n.BAS >$n.SCR" -c 'exit' \
        >/work/dosbox.log 2>&1 &
    pid=$!
    i=0
    while [ "$i" -lt "$t" ] && kill -0 "$pid" 2>/dev/null; do
        sleep 1
        i=$((i + 1))
    done
    if ! kill -0 "$pid" 2>/dev/null; then
        wait "$pid"
        echo "exited $t"
        exit 0
    fi
    kill "$pid"
    wait "$pid" 2>/dev/null
    if [ -f "c/$n.SCR" ] && LC_ALL=C grep -q -a "$(printf 'Ok\377\r')" "c/$n.SCR"; then
        echo "prompt $t"
        exit 0
    fi
    if [ "$t" -ge "$max" ]; then
        echo "timeout $t"
        exit 0
    fi
    t=$((t * 2))
done
