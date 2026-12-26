#!/bin/sh
# Copyright (C) 2026 OXT-Beyond contributors.
#
# This file is part of OXT-Beyond.
#
# OXT-Beyond is free software; you can redistribute it and/or modify it under
# the terms of the GNU General Public License v3 as published by the Free
# Software Foundation.
#
# OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
# FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
# details.
#
# You should have received a copy of the GNU General Public License
# along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

# Run by tests/lcs/core/engine/end-signals.livecodescript, on Linux. It starts
# the engine with _endsignals.livecodescript, which writes what happens to it to
# LOG, a line each, and sends it signals while it works:
#
#   end-signals.sh ask LOG TIMES ENGINE [ARGUMENT...]
#
#     A TERM this many times, which it refuses while there is a LOG.refuse, each
#     once the one before is answered. Then two together, as timeout(1) sends
#     them, which it does not refuse.
#
#   end-signals.sh ask-twice LOG TIMES ENGINE [ARGUMENT...]
#
#     Two together this many times, which it refuses. Then one that it does not.
#
#   end-signals.sh end LOG TIMES SIGNAL ENGINE [ARGUMENT...]
#
#     This many engines, with LOG.1 and so on, get the signal once each.
#
# It writes "answered N" for the first two, and for each engine how it ended:
# "status N", or "hung" when it was still there after a while.

# An engine built with ASan (.github/workflows/asan.yml) keeps much of what it has
# freed, to see whether it is used again: 1.5 GB in the statement that a dozen of
# these engines are in at once, and the system then kills some of them
if [ -n "$ASAN_OPTIONS" ]; then
    ASAN_OPTIONS=$ASAN_OPTIONS:quarantine_size_mb=8:thread_local_quarantine_size_kb=64
    export ASAN_OPTIONS
fi

what=$1 log=$2 times=$3
shift 3
if [ "$what" = end ]; then
    signal=$1
    shift
fi

# Waits until the file has this many lines; the engine that writes them must be
# there meanwhile
wait_for_lines() {
    tries=0
    while [ $tries -lt 1500 ]; do
        lines=0
        [ -f "$1" ] && while read -r line; do lines=$((lines + 1)); done <"$1"
        [ $lines -ge "$2" ] && return 0
        kill -0 "$3" 2>/dev/null || return 1
        sleep 0.01
        tries=$((tries + 1))
    done
    return 1
}

# Says how the engine ended, which it has 15 seconds for from the last signal
tell_end() {
    while kill -0 "$1" 2>/dev/null; do
        if [ $ending -ge 150 ]; then
            kill -KILL "$1"
            echo hung
            break
        fi
        sleep 0.1
        ending=$((ending + 1))
    done
    wait "$1" 2>/dev/null
    echo "status $?"
}

ending=0
if [ "$what" = ask-twice ]; then
    : >"$log.refuse"
    OXT_END_SIGNALS_LOG=$log "$@" >"$log.out" 2>&1 </dev/null &
    pid=$!
    answered=0
    if wait_for_lines "$log" 1 $pid; then
        while [ $answered -lt "$times" ]; do
            # (an answer is two lines. The second TERM gets one of its own, unless
            # it came before the engine had taken the first)
            wanted=$((lines + 2))
            kill -TERM $pid
            kill -TERM $pid
            wait_for_lines "$log" $wanted $pid || break
            answered=$((answered + 1))
        done
    fi
    echo "answered $answered"
    rm -f "$log.refuse"
    kill -TERM $pid
    tell_end $pid
elif [ "$what" = ask ]; then
    : >"$log.refuse"
    OXT_END_SIGNALS_LOG=$log "$@" >"$log.out" 2>&1 </dev/null &
    pid=$!
    answered=0
    if wait_for_lines "$log" 1 $pid; then
        while [ $answered -lt "$times" ]; do
            # (at another moment of its work each time)
            sleep 0.00$((answered % 10))
            kill -TERM $pid
            wait_for_lines "$log" $((answered * 2 + 3)) $pid || break
            answered=$((answered + 1))
        done
    fi
    echo "answered $answered"
    rm -f "$log.refuse"
    kill -TERM $pid
    kill -TERM $pid
    tell_end $pid
else
    pids=
    i=0
    while [ $i -lt "$times" ]; do
        i=$((i + 1))
        OXT_END_SIGNALS_LOG=$log.$i "$@" >"$log.$i.out" 2>&1 </dev/null &
        pids="$pids $!"
    done
    i=0
    for pid in $pids; do
        i=$((i + 1))
        wait_for_lines "$log.$i" 1 "$pid"
    done
    # (into the statement that follows)
    sleep 0.2
    for pid in $pids; do
        sleep 0.01
        kill "-$signal" "$pid"
    done
    for pid in $pids; do
        tell_end "$pid"
    done
fi
