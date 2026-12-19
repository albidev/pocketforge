# Sourced by R5, R10 and R12 from their respective boot directories.
# The caller selects toolchain or stock and supplies the program list.
case "$1" in
    toolchain) lib=/usr/mipsel-linux-gnu/lib; out=build/split-ci ;;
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
        -mhard-float -mfp32 -fno-stack-protector -nostdlib -I. -I../b10 \
        -I"$sdk/include" -I"$r1" -I"$usb" -Wl,--no-undefined,-z,noexecstack,-z,now \
        -Wl,-rpath-link,"$lib" "$@"
}
program() {
    name=$1
    shift
    compile -fno-pie -no-pie "$crt1" "$crti" "$@" \
        -Wl,--no-as-needed "$lib/libc.so.6" "$lib/ld.so.1" -lgcc "$crtn" -o "$out/$name"
}

verify_abi() {
case "$1" in
    r5.so|r12.so) core_name=$1 ;;
    *) echo "STOP unexpected core" >&2; exit 1 ;;
esac
"$elf" -W --dyn-syms "$lib/libc.so.6" "$lib/ld.so.1" > "$out/providers"
awk '/retro_/ {gsub(/;/,"");print $1}' "$r1/exports.map" | sort > "$out/exports"
test "$(wc -l < "$out/exports")" -eq 25
for name in "$@"; do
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
    if test "$name" = "$core_name"; then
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
        if test "$name" = frontend; then echo "$core_name" >> "$out/expected"; fi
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
            if (file=="frontend" && ($8 in exports)) next
            if ($8 !~ /^[^@]+@GLIBC_[0-9]+\.[0-9]+(\.[0-9]+)?$/ || !($8 in provided)) {
                print "STOP unavailable import",file,$8; bad=1
            }
            count++
        }
        END {if(bad || !count) exit 1; print "[PASS]",file,count,"versioned imports"}
    ' "$out/providers" "$out/exports" "$f.symbols"
done
}
