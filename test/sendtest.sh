#!/bin/sh
# the Wi-Fi page, tried from the outside with curl. HUGE=1: also a zip of more than 4 GB (the files are hollow, but python reads it all)
set -u
cd "$(dirname "$0")/.."
make -s sendtest || exit 1
D=$(mktemp -d); mkdir -p "$D/STL" "$D/things/007"; head -c 90000000 /dev/urandom > "$D/STL/object-003.stl"; echo x > "$D/STL/object-001.stl"; echo secret > "$D/STL/other.txt"; echo secret > "$D/secret.txt"; echo abcde > "$D/send-code.txt"
echo broken > "$D/things/007/thing"          # kept, but its file is gone and it can't be read: it must not stop the rest
W=$PWD; cd "$D"; "$W/sendtest" > log.txt 2>&1 & pid=$!; sleep 1
U=$(grep -o 'port [0-9]*' "$D/log.txt" | cut -d' ' -f2); U="http://127.0.0.1:$U"
bad=0; check() { if [ "$2" = "$3" ]; then echo "  ok   $1"; else echo "  FAIL $1 (got '$2', wanted '$3')"; bad=1; fi; }
code() { curl --noproxy '*' -s -o /dev/null -w '%{http_code}' --path-as-is "$@"; }
get() { curl --noproxy '*' -s -L "$@"; }
names() { python3 -I -c 'import sys,zipfile; z=zipfile.ZipFile(sys.argv[1]); print(z.testzip() or " ".join(z.namelist()))' "$1"; }
check "it needs the letters"      "$(code $U/)" 403
check "wrong letters"             "$(code $U/abcdx/)" 403
check "the page opens"            "$(code -L $U/abcde)" 200
check "capitals work too"         "$(code $U/ABCDE/)" 200
check "everything is shown"       "$(get $U/abcde/ | grep -o '<article>' | wc -l | tr -d ' ')" 3
check "nothing else is"           "$(get $U/abcde/ | grep -c 'other.txt')" 0
check "two are new"               "$(get $U/abcde/state)" "3 2"
get --limit-rate 1M --max-time 2 -o /dev/null $U/abcde/new.zip; sleep .5
check "a broken-off zip doesn't count" "$(get $U/abcde/state)" "3 2"
get -o "$D/back.stl" $U/abcde/object-003.stl; cmp -s "$D/back.stl" "$D/STL/object-003.stl" && r=same || r=different
check "one alone arrives whole"   "$r" same
sleep .3
check "and counts as collected"   "$(get $U/abcde/state)" "3 1"
get -o "$D/new.zip" $U/abcde/new.zip; sleep .3
check "the zip has only the rest" "$(names "$D/new.zip")" "object-001.stl"
check "then nothing is new"       "$(get $U/abcde/state)" "3 0"
check "and there's no zip"        "$(code $U/abcde/new.zip)" 302
echo y > "$D/STL/object-012.stl"; get -o "$D/new.zip" $U/abcde/new.zip; sleep .3
check "later: only the later one" "$(names "$D/new.zip")" "object-012.stl"
mkdir -p "$D/STL/FOSSIL-020"; for e in -body.stl -code.stl -song.txt -photo.bmp; do echo "$e" > "$D/STL/FOSSIL-020/FOSSIL-020$e"; done; mkdir -p "$D/things/003"; echo song > "$D/things/003/song.txt"
get -o "$D/one.zip" $U/abcde/FOSSIL-020.zip; sleep .3
F="FOSSIL-020/FOSSIL-020"; check "one with everything of it" "$(names "$D/one.zip")" "$F-body.stl $F-code.stl $F-song.txt $F-photo.bmp"
get -o "$D/songs.zip" $U/abcde/songs.zip; check "all the songs, old and new" "$(names "$D/songs.zip")" "FOSSIL-003-song.txt FOSSIL-020-song.txt"
check "a code for a sticker"      "$(get $U/abcde/code-003.svg | grep -c '>FOSSIL-003<')" 1
get -o "$D/all.zip" $U/abcde/all.zip; sleep .3
check "all of them again"         "$(names "$D/all.zip")" "object-001.stl object-003.stl object-012.stl $F-body.stl $F-code.stl $F-song.txt $F-photo.bmp"
check "it's written down"         "$(tr '\n' ' ' < "$D/collected.txt")" "1 3 12 20 "
check "no other files"            "$(code $U/abcde/other.txt)" 404
check "no way out of the folder"  "$(code $U/abcde/../secret.txt)" 404
check "an object that isn't there" "$(code $U/abcde/object-009.stl)" 404
check "nothing can be sent to it" "$(code -T "$D/secret.txt" $U/abcde/object-001.stl)" 404
if [ -n "${HUGE:-}" ]; then
    for i in 21 22 23; do truncate -s 1900000000 "$D/STL/object-0$i.stl"; echo z > "$D/STL/object-0$i-x"; done; echo end > "$D/STL/object-024.stl"; rm -f "$D/STL/"*-x
    get -o "$D/huge.zip" $U/abcde/new.zip; sleep .3
    check "more than 4 GB"        "$(names "$D/huge.zip")" "object-021.stl object-022.stl object-023.stl object-024.stl"
fi
kill $pid; wait $pid 2>/dev/null
case "$(tail -1 "$D/log.txt")" in "seen 1, sent "*", 0 of "*" still new") r=yes;; *) r=$(tail -1 "$D/log.txt");; esac
check "it counted"                "$r" yes
rm -rf "$D"; exit $bad
