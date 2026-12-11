#!/bin/sh
# Run only in the pinned local toolchain container, with /stock mounted read-only.
# Vendor files are never copied into the repo or uploaded.
set -eu
stock=/stock
build=build/stock-shared-worker-probe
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
# Local-only shared diagnostic. Explicit stock link inputs; no default modern libc.
flags="-std=c11 -Wall -Wextra -Werror -Os -march=mips32r2 -mabi=32 -EL -mhard-float -mfp32 -fno-stack-protector"
"$cc" $flags -I../../sdk/include -I../pf-launcher-001-r1 -fPIC -shared \
    -nostdlib -fvisibility=hidden status_lifecycle_probe.c status_worker.c status_poll_policy.c \
    -Wl,--no-as-needed,--no-undefined,-rpath-link,/stock,-soname,libpf_status_probe.so \
    -L"$stock" -l:libpthread.so.0 -l:libc.so.6 -l:ld.so.1 -lgcc \
    -o "$build/libpf_status_probe.so"
"$readelf" -h -A -d -V --dyn-syms --wide "$build/libpf_status_probe.so" > "$build/shared.elf.txt"
"$readelf" -d "$build/libpf_status_probe.so" | awk '/\(NEEDED\)/{gsub(/[][]/,"",$NF);print $NF}' | sort > "$build/needed"
printf '%s\n' ld.so.1 libc.so.6 libpthread.so.0 | sort > "$build/expected"
cmp "$build/needed" "$build/expected"
for lib in libc.so.6 libpthread.so.0 ld.so.1; do
    "$readelf" --dyn-syms --wide "$stock/$lib"
done > "$build/stock.symbols"
"$readelf" --dyn-syms --wide "$build/libpf_status_probe.so" > "$build/probe.symbols"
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
        } else {print "PASS stock import:",name;seen[name]=1;count++}
    }
    END {
        n=split("pthread_create@GLIBC_2.2 pthread_join@GLIBC_2.0 pthread_mutex_init@GLIBC_2.0 pthread_mutex_destroy@GLIBC_2.0 pthread_mutex_lock@GLIBC_2.0 pthread_mutex_unlock@GLIBC_2.0 pthread_cond_init@GLIBC_2.3.2 pthread_cond_destroy@GLIBC_2.3.2 pthread_cond_wait@GLIBC_2.3.2 pthread_cond_signal@GLIBC_2.3.2",required," ")
        for(i=1;i<=n;i++)if(!(required[i] in seen)){print "FAIL missing expected import:",required[i];bad=1}
        if(!count)bad=1
        exit bad+0
    }
' "$build/stock.symbols" "$build/probe.symbols"

crt1=$("$cc" -print-file-name=crt1.o)
crti=$("$cc" -print-file-name=crti.o)
crtn=$("$cc" -print-file-name=crtn.o)
"$cc" $flags -I../pf-launcher-001-r1 -DPF_STOCK_LINKED_PROBE -fno-pie -no-pie -nostdlib \
    "$crt1" "$crti" test_status_lifecycle_probe.c \
    -Wl,--no-as-needed,--no-undefined,-rpath-link,/stock \
    -L"$build" -l:libpf_status_probe.so -L"$stock" \
    -l:libpthread.so.0 -l:libc.so.6 -l:ld.so.1 -lgcc "$crtn" \
    -o "$build/probe"
"$readelf" -h -A -d -V --dyn-syms --wide "$build/probe" > "$build/probe.elf.txt"
"$readelf" -d "$build/probe" | awk '/\(NEEDED\)/{gsub(/[][]/,"",$NF);print $NF}' | sort > "$build/needed"
printf '%s\n' ld.so.1 libc.so.6 libpthread.so.0 libpf_status_probe.so | sort > "$build/expected"
cmp "$build/needed" "$build/expected"
# Check executable imports against exact stock exports and the diagnostic DSO.
"$readelf" --dyn-syms --wide "$build/libpf_status_probe.so" >> "$build/stock.symbols"
"$readelf" --dyn-syms --wide "$build/probe" > "$build/probe.symbols"
awk '
    NR==FNR {
        if ($7!="UND" && ($5=="GLOBAL"||$5=="WEAK")) {
            gsub(/@@/,"@",$8);available[$8]=1
        }
        next
    }
    $7=="UND" && ($5=="GLOBAL"||$5=="WEAK") {
        name=$8
        if ($5=="WEAK" && name=="__gmon_start__") next
        if (!(name in available) ||
            (name !~ /^[^@]+@GLIBC_[0-9]+\.[0-9]+(\.[0-9]+)?$/ &&
             name !~ /^retro_(init|deinit|set_video_refresh|load_game|unload_game|reset|run)$/)) {
            print "FAIL unavailable probe import:",name;bad=1
        } else {print "PASS probe import:",name;count++}
    }
    END {if(!count)bad=1;exit bad+0}
' "$build/stock.symbols" "$build/probe.symbols"
echo "[PASS] Stock shared diagnostic and executable import audit"
sha256sum "$build/libpf_status_probe.so" "$build/probe"
timeout 30s qemu-mipsel -cpu 74Kf "$stock/ld.so.1" \
    --library-path "$stock:$build" "$build/probe"
echo "[PASS] STOCK SHARED WORKER PROBE COMPLETE"
