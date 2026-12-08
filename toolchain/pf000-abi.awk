# Input: LC_ALL=C readelf -W -h -d --dyn-syms -V -x .MIPS.abiflags -x .dynstr CORE.so
# The make recipe checks readelf's exit before invoking this POSIX awk filter.
function reject(reason) {
    print "PF-000 ABI rejected: " reason
    failed = 1
}
function append(list, item) {
    return list ? list "," item : item
}
function bad_line() {
    reject(section " line " NR ": " $0)
}
function version_heading() {
    return $0 ~ /^Version (symbols|needs) section '[^']+' contains [1-9][0-9]* entr(y|ies):$/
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
    byte_locale = ENVIRON["LC_ALL"] == "C"
    if (!byte_locale) exit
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
# Stay in the table through its separator. A blank inside a name cannot end validation.
section == "dynamic" || section == "symbols" {
    complete = section == "dynamic" ? (terminated && dynamic_rows == dynamic) : \
                                      (symbol_rows == sym_count)
    if ($0 == "") {
        if (!complete || separator) bad_line()
        separator = 1
        next
    }
    if (section == "dynamic" && /^Symbol table '\.dynsym' contains [1-9][0-9]* entries:$/) {
        if (!complete) bad_line()
        section = ""
    } else if (section == "symbols" && (/^Hex dump of section '\.(MIPS\.abiflags|dynstr)':$/ ||
               /^No version information found in this file\.$/ ||
               version_heading())) {
        if (!complete) bad_line()
        section = ""
    }
    if (section && separator) bad_line()
}
!section && /^Dynamic section at offset / {
    if (dynamic || $(NF-1) !~ /^[1-9][0-9]*$/) reject("dynamic section header")
    dynamic = $(NF-1)
    section = "dynamic"
    separator = 0
    next
}
!section && /^Symbol table '\.dynsym' contains [1-9][0-9]* entries:$/ {
    if (sym_count) reject("symbol table header")
    sym_count = $(NF-1)
    section = "symbols"
    separator = 0
    next
}
section == ".dynstr" && ($0 == "" || version_heading()) { section = "" }
!section && /^Version needs section / {
    if (need_count || $(NF-1) !~ /^[1-9][0-9]*$/) reject("version needs header")
    need_count = $(NF-1)
    section = "needs"
    next
}
section == "needs" && (/^[[:space:]]*$/ || /^Hex dump of section /) { section = "" }
section == "dynamic" {
    if (!dynamic_rows && !dyn_columns && $1 == "Tag" && $2 == "Type" && $3 == "Name/Value" &&
        NF == 3) {
        dyn_columns = 1
        next
    }
    if (terminated || $1 !~ /^0x[[:xdigit:]]+$/ || $2 !~ /^\([[:alnum:]_]+\)$/ || NF < 3) {
        bad_line()
        next
    }
    dynamic_rows++
    if ($2 == "(NULL)") {
        terminated = 1
        if ($1 !~ /^0x0+$/ || $3 !~ /^0x0+$/) reject("dynamic terminator")
    } else if ($2 == "(NEEDED)") {
        lib = $0
        if (!sub(/^ *0x[[:xdigit:]]+ +\(NEEDED\) +Shared library: \[/, "", lib) ||
            !sub(/\]$/, "", lib)) bad_line()
        if (lib != "libc.so.6" && lib != "libm.so.6") reject("DT_NEEDED " lib)
        needed = append(needed, lib)
    } else if ($2 == "(VERNEED)") {
        needs++
    } else if ($2 == "(STRSZ)") {
        strsz = $3
    } else if ($2 == "(VERNEEDNUM)") {
        if (need_num || $3 !~ /^[1-9][0-9]*$/) reject("version needs VERNEEDNUM")
        need_num = $3
    }
    next
}
section == "symbols" {
    if (!symbol_rows && !sym_columns && $1 == "Num:" && $2 == "Value" && $3 == "Size" &&
        $4 == "Type" && $5 == "Bind" && $6 == "Vis" && $7 == "Ndx" && $8 == "Name" && NF == 8) {
        sym_columns = 1
        next
    }
    if ($1 !~ /^[0-9]+:$/ || $1 + 0 != symbol_rows || $2 !~ /^[[:xdigit:]]+$/ ||
        $3 !~ /^[0-9]+$/ || NF < 7) {
        bad_line()
        next
    }
    if (!symbol_rows && ($2 !~ /^0+$/ || $3 != 0 || $4 != "NOTYPE" || $5 != "LOCAL" ||
                         $6 != "DEFAULT" || $7 != "UND" || NF != 7)) reject("symbol zero")
    if (symbol_rows && $7 == "UND" && NF < 8) reject("unnamed symbol import")
    symbol_rows++
    # readelf emits one separator after Ndx. Preserve every byte of the name after it.
    name = $0
    for (i = 1; i <= 7; i++) sub(/^[[:space:]]*[^[:space:]]+[[:space:]]/, "", name)
    if ($7 == "UND") {
        # GNU annotates versioned imports with a space and a parenthesized version index.
        sub(/ \([0-9]+\)$/, "", name)
        if (index(name, "@")) {
            imports = append(imports, name)
            if (!legacy(substr(name, index(name, "@") + 1))) reject("import " name)
        }
    } else if ($5 != "LOCAL" && $6 != "HIDDEN" && $6 != "INTERNAL") {
        if (!(name in required) || $4 != "FUNC" || $5 != "GLOBAL" || seen[name]++) {
            reject("export " name)
        }
    }
    next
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
    # readelf separates these columns with two spaces. Compact reports use one.
    gap = ($0 ~ /  Version: [0-9]+$/) ? "  " : " "
    version = $0
    sub(/^[[:space:]]*[^[:space:]]+[[:space:]]+Name: /, "", version)
    sub(gap "Flags: [^:]+ Version: [0-9]+$", "", version)
    versions = append(versions, version)
    if (!legacy(version)) reject("version need " version)
}
/^Hex dump of section '\.dynstr':$/ {
    section = ".dynstr"
    next
}
section == ".dynstr" {
    # GNU and LLVM reserve 35 columns for four hex words, then show an ASCII rendering.
    row = $0
    if (!sub(/^ *0x[[:xdigit:]]+ /, "", row)) bad_line()
    bytes = substr(row, 1, 35)
    gsub(/ /, "", bytes)
    for (i = 1; i <= length(bytes); i += 2) {
        byte = tolower(substr(bytes, i, 2))
        if (byte == "5d" || byte !~ /^(00|[2-6][0-9a-f]|7[0-9a-e])$/) bad_line()
        strbytes++
    }
    next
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
    if (!byte_locale) {
        reject("set LC_ALL=C")
        exit 1
    }
    if (!class32) reject("ELF32")
    if (!le) reject("little endian")
    if (!dyn) reject("ET_DYN")
    if (!mips) reject("EM_MIPS")
    if (!flags) reject("e_flags: require MIPS32 o32 PIC")
    if (!abi) reject(".MIPS.abiflags: require MIPS32r1 hard-float double FP32")
    if (require_dynstr != "0" && (!strbytes || strbytes != strsz)) reject("incomplete .dynstr")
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
