set -eu
mkdir -p out
out=$PWD/out
for lab in Lab2 lab3 lab4 lab5 lab6_7_8; do
    make -B -C "../../$lab/src"
done

run() {
    name=$1
    calls=$2
    shift 2
    strace -f -s 96 -e trace="$calls" -o "$out/$name.strace" "$@" > "$out/$name.txt" 2>&1
    cat "$out/$name.txt"
}

cd ../../Lab2/src
printf '%s\n100 2 5\n' "$out/result2.txt" | run lab2 %process,pipe,pipe2,dup2,dup3,read,write,close ./parent
cat "$out/result2.txt"

cd ../../lab3/src
printf '8\n8 1 7 3 6 2 5 4\n' | run lab3 %process,gettid,futex ./lab3 --threads 2

cd ../../lab4/src
printf '%s\n100 2 5\n' "$out/result4.txt" | run lab4 %process,%signal,openat,unlink,unlinkat,ftruncate,mmap,munmap,write ./parent
cat "$out/result4.txt"

cd ../../lab5/src
printf '2 1\n' | run lab5a openat,mmap,munmap,write ./program1
printf '2 1\n0\n2 1\n' | run lab5b openat,mmap,munmap,write ./program2

cd ../../lab6_7_8/src
printf 'create 10 -1\ncreate 20 10\nexec 20 X 7\nexec 20 X\npingall\n' |
    run lab678 %process,socket,bind,connect,accept,accept4,sendto,recvfrom,unlink,unlinkat ./controller
