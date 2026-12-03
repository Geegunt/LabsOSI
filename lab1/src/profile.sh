set -eu
export LC_ALL=C
mkdir -p out
cd out
printf 'INFO start\nERROR disk\nINFO stop\nERROR io\n' > input.txt

search() {
    name=$1
    pattern=$2
    file=$3
    expected=$4
    code=0
    strace -s 96 -o "$name.strace" grep -nF "$pattern" "$file" > "$name.txt" 2>&1 || code=$?
    printf 'grep -nF %s %s  (код %s)\n' "$pattern" "$file" "$code"
    cat "$name.txt"
    if [ "$code" -ne "$expected" ] || ! grep -q "exited with $expected " "$name.strace"; then
        echo 'Неожиданное завершение grep или ошибка трассировки' >&2
        exit 1
    fi
}

search match ERROR input.txt 0
search absent WARN input.txt 1
search missing ERROR no-such-file.log 2
grep -q '"no-such-file.log".*ENOENT' missing.strace
awk -F '(' '/^[a-z_0-9]+\(/ {print $1}' match.strace > calls.tmp
sort calls.tmp > sorted.tmp
uniq -c sorted.tmp > counts.txt
rm calls.tmp sorted.tmp
cat counts.txt
