# Input: LC_ALL=C readelf -W -h -d --dyn-syms -V -x .MIPS.abiflags CORE.so
# The make recipe checks readelf's exit before invoking this POSIX awk filter.
function reject(reason) {
    print "PF-000 ABI rejected: " reason
    failed = 1
}
function append(list, item) {
    return list ? list "," item : item
}
function legacy(version) {
    return version == "GLIBC_2.0" || version == "GLIBC_2.2"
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
/^Dynamic section at offset / { dynamic = 1 }
$2 == "(NEEDED)" {
    lib = $NF
    gsub(/^\[|\]$/, "", lib)
    if (lib != "libc.so.6" && lib != "libm.so.6") reject("DT_NEEDED " lib)
    needed = append(needed, lib)
}
$2 == "(VERNEED)" { needs = 1 }
/^Symbol table '.dynsym'/ { in_symbols = 1 }
/^[[:space:]]*$/ { in_symbols = 0 }
in_symbols && $1 ~ /^[0-9]+:$/ {
    name = $8
    if ($7 == "UND") {
        if (split(name, imported, "@") > 1) {
            imports = append(imports, name)
            if (!legacy(imported[2])) reject("import " name)
        }
    } else if ($5 != "LOCAL" && $6 != "HIDDEN" && $6 != "INTERNAL") {
        if (!(name in required) || $4 != "FUNC" || $5 != "GLOBAL" || seen[name]++) {
            reject("export " name)
        }
    }
}
/^Version needs section / {
    in_symbols = 0
    in_needs = 1
}
/^Hex dump of section / { in_needs = 0 }
in_needs {
    for (i = 1; i < NF; i++) {
        if ($i == "Cnt:") expected_versions += $(i + 1)
        if ($i == "Name:") {
            version = $(i + 1)
            versions = append(versions, version)
            version_count++
            if (!legacy(version)) reject("version need " version)
        }
    }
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
    if (!dynamic) reject("missing dynamic section")
    if (needs && (!version_count || version_count != expected_versions)) reject("version needs")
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
