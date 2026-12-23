#!/bin/sh
# the Wi-Fi page, tried from the outside with curl
set -u
cd "$(dirname "$0")/.."
make -s sendtest || exit 1
D=$(mktemp -d); mkdir -p "$D/STL"; head -c 9000000 /dev/urandom > "$D/STL/object-003.stl"; echo x > "$D/STL/object-001.stl"; echo secret > "$D/STL/other.txt"; echo secret > "$D/secret.txt"; echo abcde > "$D/send-code.txt"
W=$PWD; cd "$D"; "$W/sendtest" 3 > log.txt 2>&1 & pid=$!; sleep 1
U=$(grep -o 'port [0-9]*' "$D/log.txt" | cut -d' ' -f2); U="http://127.0.0.1:$U"
bad=0; check() { if [ "$2" = "$3" ]; then echo "  ok   $1"; else echo "  FAIL $1 (got '$2', wanted '$3')"; bad=1; fi; }
code() { curl --noproxy '*' -s -o /dev/null -w '%{http_code}' --path-as-is "$@"; }
get() { curl --noproxy '*' -s -L "$@"; }
check "it needs the letters"      "$(code $U/)" 403
check "wrong letters"             "$(code $U/abcdx/)" 403
check "the page opens"            "$(code -L $U/abcde)" 200
check "capitals work too"         "$(code $U/ABCDE/)" 200
check "this object comes first"     "$(get $U/abcde/ | grep -c 'class=go.*object-003.stl')" 1
check "the others are listed"     "$(get $U/abcde/ | grep -c 'object-001.stl')" 1
check "nothing else is"           "$(get $U/abcde/ | grep -c 'other.txt')" 0
get -o "$D/back.stl" $U/abcde/object-003.stl; cmp -s "$D/back.stl" "$D/STL/object-003.stl" && r=same || r=different
check "it arrives whole"          "$r" same
check "no other files"            "$(code $U/abcde/other.txt)" 404
check "no way out of the folder"  "$(code $U/abcde/../secret.txt)" 404
check "an object that isn't there"   "$(code $U/abcde/object-009.stl)" 404
check "nothing can be sent to it" "$(code -T "$D/secret.txt" $U/abcde/object-001.stl)" 404
kill $pid; wait $pid 2>/dev/null
check "it counted"                "$(tail -1 "$D/log.txt")" "seen 1, sent 1: object-003.stl"
rm -rf "$D"; exit $bad
