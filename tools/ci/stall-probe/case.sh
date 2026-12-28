#!/bin/bash
# case.sh PROTO REQUEST MODE : one fetch as the check-out step does it
d=$(mktemp -d); cd $d; python3 "$HERE/srv.py" $1 $2 $3 $d/port 2> srv.log & s=$!
for i in $(seq 100); do [ -s $d/port ] && break; sleep 0.1; done
git init -q w 2> /dev/null; cd w; git remote add origin https://localhost:$(cat $d/port)/repo.git
t=$(date +%s%N)
GIT_TRACE_CURL=$d/trace GIT_TRACE_CURL_NO_DATA=1 GIT_SSL_CAINFO=$STALL/cert.pem GIT_TERMINAL_PROMPT=0 GIT_HTTP_LOW_SPEED_LIMIT=1000 GIT_HTTP_LOW_SPEED_TIME=5 timeout 40 git -c protocol.version=2 fetch --no-tags --prune --no-recurse-submodules --depth=1 origin +$(cat $STALL/sha):refs/remotes/origin/main > ../out 2>&1; rc=$?
printf '%s request %s %-4s rc=%s %s ms  %s | %s\n' $1 $2 $3 $rc $(( ($(date +%s%N)-t)/1000000 )) "$(tail -1 ../out | cut -c1-130)" "$(tr '\n' ';' < ../srv.log | cut -c1-330)" > ../line
[ $rc = 124 ] && tail -30 ../trace >> ../line
cat ../line; kill $s
