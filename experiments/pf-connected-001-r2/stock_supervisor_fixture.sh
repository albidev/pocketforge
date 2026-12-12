#!/bin/sh
# Local synthetic ABI/runtime preflight only. No SD writes, no USB access,
# no launch on the console. Vendor libraries must be mounted read-only.
set -eu
stock=/stock
build=build/stock-supervisor-fixture
cc="${CROSS_CC:-mipsel-linux-gnu-gcc}"
readelf="${READELF:-mipsel-linux-gnu-readelf}"
mkdir -p "$build"
(
    cd "$stock"
    sha256sum -c <<'HASHES'
e0323ea4296c12076078e08c4994f149d494b7cac4197ae40298149c964d5053  libc.so.6
99c28bda378eff713527c5040e0b22f0622fc28f786fca6eadc4eed0fb860862  libpthread.so.0
6b9679ae7ae869da0ac4be2e3361b4d68238612f55d57faf3e2fb85fb1ce31bb  ld.so.1
HASHES
)
crt1=$("$cc" -print-file-name=crt1.o)
crti=$("$cc" -print-file-name=crti.o)
crtn=$("$cc" -print-file-name=crtn.o)
build_one(){
    name=$1
    shift
    "$cc" -std=c11 -Wall -Wextra -Werror -Os -march=mips32r2 -mabi=32 -EL \
        -mhard-float -mfp32 -fno-pie -fno-stack-protector -no-pie -nostdlib \
        -I../../sdk/include -I../pf-launcher-001-r1 \
        "$crt1" "$crti" "$@" \
        -Wl,--no-as-needed,--no-undefined,-rpath-link,/stock \
        -L"$stock" -l:libpthread.so.0 -l:libc.so.6 -l:ld.so.1 -lgcc "$crtn" \
        -o "$build/$name"
    "$readelf" -h -A -d -V --dyn-syms --wide "$build/$name" > "$build/$name.elf.txt"
    "$readelf" -d "$build/$name" | awk '/\(NEEDED\)/{gsub(/[][]/,"",$NF);print $NF}' | sort > "$build/$name.needed"
    printf '%s\n' ld.so.1 libc.so.6 libpthread.so.0 | sort > "$build/expected"
    cmp "$build/$name.needed" "$build/expected"
    "$readelf" --dyn-syms --wide "$build/$name" > "$build/$name.symbols"
    awk '
        NR==FNR {
            if ($7!="UND" && ($5=="GLOBAL"||$5=="WEAK") && $8~/@GLIBC_/) {
                gsub(/@@/,"@",$8);available[$8]=1
            }
            next
        }
        $7=="UND" && ($5=="GLOBAL"||$5=="WEAK") {
            name=$8
            if ($5=="WEAK" && name=="__gmon_start__") next
            if (name !~ /^[^@]+@GLIBC_[0-9]+\.[0-9]+(\.[0-9]+)?$/ || !(name in available)) {
                print "FAIL unavailable stock import:",name;bad=1
            } else {print "PASS stock import:",name;count++}
        }
        END {if(!count)bad=1;exit bad+0}
    ' "$build/stock.symbols" "$build/$name.symbols"
    sha256sum "$build/$name"
    echo "[PASS] Stock ABI: $name"
    # Exec, not a wrapper that would retain inherited channel descriptors.
    cat > "$build/run-$name" <<RUN
#!/bin/sh
exec qemu-mipsel -cpu 74Kf /stock/ld.so.1 --library-path /stock "$build/$name" "\$@"
RUN
    chmod 700 "$build/run-$name"
}
for lib in libc.so.6 libpthread.so.0 ld.so.1; do
    "$readelf" --dyn-syms --wide "$stock/$lib"
done > "$build/stock.symbols"

build_one supervisor status_supervisor.c supervisor_fixture_wire.c supervisor_fixture_main.c
build_one client status_supervisor.c supervisor_fixture_wire.c supervisor_fixture_client.c monotonic_clock.c supervisor_fixture_client_probe.c
grep -q 'clock_gettime@GLIBC_2.17' "$build/client.symbols"
grep -q '__fxstat64@GLIBC_2.2' "$build/supervisor.symbols"

echo "=== STOCK-LOADER SYNTHETIC SUPERVISOR PROCESS ==="
python3 test_supervisor_fixture.py "$build/run-supervisor"
echo "=== STOCK-LOADER C CLIENT / SUPERVISOR ==="
python3 test_supervisor_client_process.py "$build/run-supervisor" "$build/run-client"
echo "[PASS] STOCK SUPERVISOR FIXTURE PREFLIGHT COMPLETE (SYNTHETIC ONLY)"
