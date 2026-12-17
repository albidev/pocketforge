#!/bin/sh
# Run only in the pinned local toolchain container, with /stock mounted read-only.
# Vendor files are never copied into the repo or uploaded.
set -eu
stock=/stock
case "${1:-bounded}" in
    bounded) build=build/launcher-walk-test; artifact=libpf_launcher_walk_test.so; extra= ;;
    continuous) build=build/launcher-continuous-poll; artifact=libpf_launcher_continuous_poll.so; extra=-DPF_R2_CONTINUOUS_POLL ;;
    *) echo "Unsupported lab build variant" >&2; exit 2 ;;
esac
test "$#" -le 1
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
# Separate supervised walk-test candidate; not the production automatic provider.
"$cc" -std=c11 -Wall -Wextra -Werror -Os -march=mips32r2 -mabi=32 -EL \
    -mhard-float -mfp32 -fPIC -shared -nostdlib -fno-stack-protector \
    -fvisibility=hidden -ffunction-sections -fdata-sections \
    -DPF_R2_MANUAL_ASYNC -DPF_R2_AUTO_STATUS -DPF_R2_AUTO_SESSION -DPF_R2_SLEEP_GUARD -DPF_R2_WALK_TEST $extra -I../../sdk/include -I../pf-launcher-001-r1 \
    core.c status_worker.c status_source.c status_poll_policy.c status_controller.c status_lifecycle.c status_session.c sleep_guard.c sleep_observer.c monotonic_clock.c usb_discovery.c ../pf-launcher-001-r1/input_ipc.c \
    ../../sdk/src/graphics.c ../../sdk/src/text.c ../../sdk/src/widgets.c \
    ../../sdk/src/launcher.c ../../sdk/src/launcher_saved.c ../../sdk/src/launcher_view.c \
    ../../sdk/src/gaming_registry.c \
    ../../sdk/src/play.c ../../sdk/src/launcher_apps.c ../../sdk/src/catalog.c \
    ../../sdk/src/storage_id.c ../../sdk/src/gaming_state_core.c ../../sdk/src/emulator.c \
    ../../sdk/src/registry.c ../../sdk/src/connected.c ../../sdk/src/keyboard.c \
    ../../sdk/src/qr.c ../../sdk/vendor/qrcodegen/qrcodegen.c \
    -Wl,--gc-sections,--exclude-libs,ALL,--no-as-needed,--no-undefined,-rpath-link,/stock,--version-script=../pf-launcher-001-r1/exports.map \
    -L"$stock" -l:libpthread.so.0 -l:libc.so.6 -l:ld.so.1 -lgcc \
    -o "$build/$artifact"
"$readelf" -h -A -d -V --dyn-syms --wide "$build/$artifact" > "$build/probe.elf.txt"
"$readelf" -d "$build/$artifact" | awk '/\(NEEDED\)/{gsub(/[][]/,"",$NF);print $NF}' | sort > "$build/needed"
printf '%s\n' ld.so.1 libc.so.6 libpthread.so.0 | sort > "$build/expected"
cmp "$build/needed" "$build/expected"
for lib in libc.so.6 libpthread.so.0 ld.so.1; do
    "$readelf" --dyn-syms --wide "$stock/$lib"
done > "$build/stock.symbols"
"$readelf" --dyn-syms --wide "$build/$artifact" > "$build/probe.symbols"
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
        n=split("clock_gettime@GLIBC_2.17 pthread_create@GLIBC_2.2 pthread_join@GLIBC_2.0 pthread_mutex_init@GLIBC_2.0 pthread_mutex_destroy@GLIBC_2.0 pthread_mutex_lock@GLIBC_2.0 pthread_mutex_unlock@GLIBC_2.0 pthread_cond_init@GLIBC_2.3.2 pthread_cond_destroy@GLIBC_2.3.2 pthread_cond_wait@GLIBC_2.3.2 pthread_cond_signal@GLIBC_2.3.2",required," ")
        for(i=1;i<=n;i++)if(!(required[i] in seen)){print "FAIL missing expected import:",required[i];bad=1}
        if(!count)bad=1
        exit bad+0
    }
' "$build/stock.symbols" "$build/probe.symbols"

awk '$7!="UND" && ($5=="GLOBAL"||$5=="WEAK") && $8!="" {print $8}' "$build/probe.symbols" | sort > "$build/exports"
sed -n 's/^    \(retro_[a-z_]*\);$/\1/p' ../pf-launcher-001-r1/exports.map | sort > "$build/expected-exports"
cmp "$build/exports" "$build/expected-exports"
test "$(wc -l < "$build/exports")" -eq 25
sha256sum "$build/$artifact"
echo "[PASS] LAUNCHER WALK TEST BUILD AND STOCK IMPORT AUDIT (LAB ONLY)"
