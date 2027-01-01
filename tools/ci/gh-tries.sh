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

# What the network loses of a release is asked for again. A step that takes one
# reads this file first:
#
#   . tools/ci/gh-tries.sh
#
# From there on "gh release list", "gh release view" and "gh release download"
# are tried GH_TRIES times in all (5), with GH_WAIT seconds before the second
# time (5) and twice as many before each one after it: 75 in all. An answer
# such as "release not found" stays one. On 1 January 2027 a Mac runner's
# connection broke off eleven seconds into a download, and the job failed for it.
#
# (The same as tools/ci/fetch_newest_release.py does where there is no GitHub CLI.)

gh()
{
  local word folder status try=1 wait=${GH_WAIT:-5} tries=${GH_TRIES:-5}
  case "${1-} ${2-}" in
    'release list' | 'release view' | 'release download') ;;
    *) command gh "$@"; return ;;
  esac
  # (What is on its way to another program can't be taken back)
  for word in "$@"; do
    case "$word" in
      -O* | --output | --output=*) command gh "$@"; return ;;
    esac
  done

  folder=$(mktemp -d) || return 1
  while :; do
    status=0
    command gh "$@" > "$folder/out" 2> "$folder/err" || status=$?
    cat "$folder/err" >&2
    if [ "$status" = 0 ] || [ "$try" -ge "$tries" ] ||
       grep -qE 'no assets match|not found|HTTP 4(0[0-7]|09|1[0-9]|22)' "$folder/err"; then
      break
    fi
    echo "gh $1 $2 (try $try of $tries) ended with status $status. Once more in $wait seconds" >&2
    sleep "$wait"
    # (What came of a file until then is written over)
    if [ "$2" = download ] && [ "$try" = 1 ]; then
      set -- "$@" --clobber
    fi
    try=$((try + 1))
    wait=$((wait * 2))
  done
  # (Once, and only what the last one said)
  cat "$folder/out"
  rm -rf "$folder"
  return "$status"
}
