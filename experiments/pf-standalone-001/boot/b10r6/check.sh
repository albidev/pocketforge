#!/bin/sh
# Linux container only. No USB device, network service or console required.
set -eu
export LC_ALL=C
phase=initialization
trap 'rc=$?; if [ "$rc" -ne 0 ]; then echo "STOP R6 $phase ($rc)" >&2; fi' EXIT
case "$1" in
    toolchain) lib=/usr/mipsel-linux-gnu/lib; out=build/r6-ci ;;
    candidate) lib=/usr/mipsel-linux-gnu/lib; out=/out ;;
    stock)
        lib=/stock; out=/out
        (cd "$lib"; sha256sum -c <<'HASHES'
e0323ea4296c12076078e08c4994f149d494b7cac4197ae40298149c964d5053  libc.so.6
6b9679ae7ae869da0ac4be2e3361b4d68238612f55d57faf3e2fb85fb1ce31bb  ld.so.1
HASHES
        )
        ;;
    *) exit 2 ;;
esac
mkdir -p "$out"
out=$(cd "$out" && pwd)
cc=mipsel-linux-gnu-gcc
elf=mipsel-linux-gnu-readelf
sdk=../../../../sdk
r1=../../../pf-launcher-001-r1
usb=../../../pf-connected-001-r2
crt1=$("$cc" -print-file-name=crt1.o)
crti=$("$cc" -print-file-name=crti.o)
crtn=$("$cc" -print-file-name=crtn.o)
compile() {
    "$cc" -std=c11 -Wall -Wextra -Werror -Os -march=mips32r2 -mabi=32 -EL \
        -mhard-float -mfp32 -fno-stack-protector -nostdlib -I. \
        -I"$sdk/include" -I"$r1" -I"$usb" -Wl,--no-undefined,-z,noexecstack,-z,now \
        -Wl,-rpath-link,"$lib" "$@"
}
program() {
    name=$1
    shift
    compile -fno-pie -no-pie "$crt1" "$crti" "$@" \
        -Wl,--no-as-needed "$lib/libc.so.6" "$lib/ld.so.1" -lgcc "$crtn" -o "$out/$name"
}
# Link the loader and libc explicitly. No implicit modern startup libraries.
compile -shared -fPIC -fvisibility=hidden -Wl,--version-script="$r1/exports.map" \
    core.c observe.c "$sdk/src/graphics.c" "$sdk/src/text.c" "$lib/libc.so.6" -lgcc -o "$out/r6.so"
program test test.c "$sdk/src/graphics.c" "$sdk/src/text.c"
program loader load.c -L"$out" -l:r6.so

"$elf" -W --dyn-syms "$lib/libc.so.6" "$lib/ld.so.1" > "$out/providers"
awk '/retro_/ {gsub(/;/,"");print $1}' "$r1/exports.map" | sort > "$out/exports"
test "$(wc -l < "$out/exports")" -eq 25
for name in r6.so test loader; do
    phase="ABI $name"
    f="$out/$name"
    "$elf" -W -h -A -l -d "$f" > "$f.abi"
    "$elf" -W --dyn-syms "$f" > "$f.symbols"
    grep -q 'Class:.*ELF32' "$f.abi"
    grep -q 'Data:.*little endian' "$f.abi"
    grep -q 'Flags:.*o32.*mips32r2' "$f.abi"
    grep -q 'FP ABI:.*Hard float (double precision)' "$f.abi"
    grep -q 'CPR1 size: 32' "$f.abi"
    grep -q 'GNU_STACK.* RW ' "$f.abi"
    if grep -Eq 'RPATH|RUNPATH|TEXTREL' "$f.abi"; then exit 1; fi
    if test "$name" = r6.so; then
        grep -q 'Type:.*DYN' "$f.abi"
        if grep -q 'INTERP' "$f.abi"; then exit 1; fi
        printf '%s\n' libc.so.6 > "$out/expected"
        awk '$7!="UND" && ($5=="GLOBAL"||$5=="WEAK") {print $8}' "$f.symbols" | sort > "$out/actual"
        cmp "$out/exports" "$out/actual"
        if grep -E '(ioctl|waitpid|fork|execve|pthread_|connect|poll)@' "$f.symbols"; then exit 1; fi
    else
        grep -q 'Type:.*EXEC' "$f.abi"
        grep -Fq '[Requesting program interpreter: /lib/ld.so.1]' "$f.abi"
        printf '%s\n' ld.so.1 libc.so.6 > "$out/expected"
        if test "$name" = loader; then echo r6.so >> "$out/expected"; fi
    fi
    awk '/\(NEEDED\)/ {gsub(/[][]/,"",$NF);print $NF}' "$f.abi" | sort > "$out/actual"
    cmp "$out/expected" "$out/actual"
    awk -v file="$name" '
        FILENAME==ARGV[1] {
            if ($7!="UND" && ($5=="GLOBAL"||$5=="WEAK") && $8~/@GLIBC_/) {
                gsub(/@@/,"@",$8); provided[$8]=1
            }
            next
        }
        FILENAME==ARGV[2] { exports[$1]=1; next }
        $7=="UND" && ($5=="GLOBAL"||$5=="WEAK") {
            if ($5=="WEAK" && $8=="__gmon_start__") next
            if (file=="loader" && ($8 in exports)) next
            if ($8 !~ /^[^@]+@GLIBC_[0-9]+\.[0-9]+(\.[0-9]+)?$/ || !($8 in provided)) {
                print "STOP unavailable import",file,$8; bad=1
            }
            count++
        }
        END {if(bad || !count) exit 1; print "[PASS]",file,count,"versioned imports"}
    ' "$out/providers" "$out/exports" "$f.symbols"
done
phase="read-only imports"
grep -Fq '__fxstat64@GLIBC_2.2' "$out/r6.so.symbols"
awk '$7=="UND" && $5=="GLOBAL" {
    sub(/@.*/,"",$8)
    if ($8 !~ /^(__errno_location|__fxstat64|open|openat|fstatfs64|read|close|memcmp|memchr|memcpy|memset|memmove|snprintf|strchr|strlen|strcmp|strncmp|strcpy)$/) {
        print "STOP unexpected core import",$8; bad=1
    }
} END {exit bad}' "$out/r6.so.symbols"
echo "[PASS] $1 R6 ABI / 25 exports / restricted imports"
(cd "$out"; sha256sum r6.so)

phase="synthetic runtime"
here=$PWD
tmp=$(mktemp -d "$out/fixtures.XXXXXXXX")
cd "$tmp"
sh "$here/fixtures.sh"
for name in loader test; do
    timeout -k 2s 20s qemu-mipsel -cpu 74Kf -E LD_BIND_NOW=1 \
        "$lib/ld.so.1" --library-path "$lib:$out" "$out/$name"
done
echo "[PASS] R6 $1 QEMU / synthetic startup files only"
