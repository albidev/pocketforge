# Input: LC_ALL=C readelf -W -h -d --dyn-syms -V -x .MIPS.abiflags CORE.so
# The make recipe checks readelf's exit before invoking this POSIX awk filter.
function reject(reason) {
    print "PF-000 ABI rejected: " reason
    failed = 1
}
function append(list, item) {
    return list ? list "," item : item
}
function legacy(version,    parts, n, j, limit) {
    if (version !~ /^GLIBC_[0-9]+([.][0-9]+)+$/) return 0
    n = split(substr(version, 7), parts, /[.]/)
    for (j = 1; j <= n; j++) {
        limit = j <= 2 ? 2 : 0
        if (parts[j] + 0 != limit) return parts[j] + 0 < limit
    }
    return 1
}
BEGIN {
    names = "api_version set_environment set_video_refresh set_audio_sample set_audio_sample_batch"
    names = names " set_input_poll set_input_state init deinit get_system_info get_system_av_info"
    names = names " set_controller_port_device reset run serialize_size serialize unserialize"
    names = names " cheat_reset cheat_set load_game load_game_special unload_game get_region"
    names = names " get_memory_data get_memory_size"
    count = split(names, symbols, " ")
    for (i = 1; i <= count; i++) required["retro_" symbols[i]] = 1
}
$1 == "Class:" && $2 == "ELF32" { class32 = 1 }
$1 == "Data:" && /little endian$/ { le = 1 }
$1 == "Type:" && $2 == "DYN" && /Shared object file/ { dyn = 1 }
$1 == "Machine:" && $2 == "MIPS" && $3 == "R3000" { mips = 1 }
# EF_MIPS_ARCH_32 | EF_MIPS_ABI_O32 | EF_MIPS_PIC, optionally NOREORDER and CPIC.
$1 == "Flags:" && $2 ~ /^0x5000100[2367],$/ { flags = 1 }
/^Dynamic section at offset / {
    if (dynamic || $(NF-1) !~ /^[1-9][0-9]*$/) reject("dynamic section header")
    dynamic = $(NF-1)
    section = "dynamic"
    next
}
/^Symbol table '.dynsym'/ {
    if (sym_count || $(NF-1) !~ /^[1-9][0-9]*$/) reject("symbol table header")
    sym_count = $(NF-1)
    section = "symbols"
    next
}
/^Version needs section / {
    if (need_count || $(NF-1) !~ /^[1-9][0-9]*$/) reject("version needs header")
    need_count = $(NF-1)
    section = "needs"
    next
}
/^[[:space:]]*$/ || /^Hex dump of section / { section = "" }
section == "dynamic" && $1 ~ /^0x[[:xdigit:]]+$/ {
    dynamic_rows++
    if (terminated || NF < 3 || $2 !~ /^\(.+\)$/) reject("dynamic entry")
    if ($2 == "(NULL)") {
        terminated = 1
        if ($1 !~ /^0x0+$/ || $3 !~ /^0x0+$/) reject("dynamic terminator")
    } else if ($2 == "(NEEDED)") {
        lib = $0
        if (!sub(/^[^[]*\[/, "", lib) || !sub(/\]$/, "", lib)) reject("DT_NEEDED brackets")
        if (lib != "libc.so.6" && lib != "libm.so.6") reject("DT_NEEDED " lib)
        needed = append(needed, lib)
    } else if ($2 == "(VERNEED)") {
        needs++
    } else if ($2 == "(VERNEEDNUM)") {
        if (need_num || $3 !~ /^[1-9][0-9]*$/) reject("version needs VERNEEDNUM")
        need_num = $3
    }
}
section == "symbols" && $1 ~ /^[0-9]+:$/ {
    if ($1 + 0 != symbol_rows || NF < 7) reject("symbol table row " $1)
    if (!symbol_rows && ($2 !~ /^0+$/ || $3 != 0 || $4 != "NOTYPE" || $5 != "LOCAL" ||
                         $6 != "DEFAULT" || $7 != "UND" || NF != 7)) reject("symbol zero")
    if (symbol_rows && $7 == "UND" && NF < 8) reject("unnamed symbol import")
    symbol_rows++
    if ($7 == "UND") {
        name = $8
        if (index(name, "@")) {
            imports = append(imports, name)
            if (!legacy(substr(name, index(name, "@") + 1))) reject("import " name)
        }
    } else if ($5 != "LOCAL" && $6 != "HIDDEN" && $6 != "INTERNAL") {
        # readelf emits one separator after Ndx. Preserve every byte of the name after it.
        name = $0
        for (i = 1; i <= 7; i++) sub(/^[[:space:]]*[^[:space:]]+[[:space:]]/, "", name)
        if (!(name in required) || $4 != "FUNC" || $5 != "GLOBAL" || seen[name]++) {
            reject("export " name)
        }
    }
}
section == "needs" && $2 == "Version:" {
    if (remaining || $3 != 1 || $4 != "File:" || $6 != "Cnt:" || $7 !~ /^[1-9][0-9]*$/) {
        reject("version needs file record")
    }
    remaining = $7
    need_files++
}
section == "needs" && $2 == "Name:" {
    if (remaining < 1 || NF < 7 || $4 != "Flags:" ||
        $(NF-1) != "Version:" || $NF !~ /^[0-9]+$/) {
        reject("version needs name record")
    }
    remaining--
    versions = append(versions, $3)
    if (!legacy($3)) reject("version need " $3)
}
/^Hex dump of section '.MIPS.abiflags':/ {
    # The first four words as bytes: v0, ISA 32r1, GPR32, CPR1-32, no CPR2,
    # Val_GNU_MIPS_ABI_FP_DOUBLE, no ISA extension and no ASEs.
    if (getline > 0) {
        abi = ($2 == "00002001" && $3 == "01010001" && $4 == "00000000" && $5 == "00000000")
    }
    # The last eight bytes contain flags1 (only ODDSPREG is defined) and flags2.
    if (abi) abi = (getline > 0 && ($2 == "00000000" || $2 == "01000000") && $3 == "00000000")
}
END {
    if (!class32) reject("ELF32")
    if (!le) reject("little endian")
    if (!dyn) reject("ET_DYN")
    if (!mips) reject("EM_MIPS")
    if (!flags) reject("e_flags: require MIPS32 o32 PIC")
    if (!abi) reject(".MIPS.abiflags: require MIPS32r1 hard-float double FP32")
    if (!dynamic || dynamic_rows != dynamic || !terminated) reject("incomplete dynamic section")
    if (!sym_count || symbol_rows != sym_count) reject("incomplete symbol table")
    if (needs != (need_files > 0) || need_num != need_files || need_count != need_files ||
        remaining) reject("incomplete version needs")
    for (i = 1; i <= count; i++) {
        name = "retro_" symbols[i]
        if (!seen[name]) reject("missing export " name)
    }
    if (failed) exit 1
    print "PF-000 ABI: ELF32 LE ET_DYN EM_MIPS o32 PIC MIPS32r1 hard-float double FP32"
    print "exports=" count " DT_NEEDED=" (needed ? needed : "none")
    summary = "version needs=" (versions ? versions : "none")
    print summary " imports@version=" (imports ? imports : "none")
}
