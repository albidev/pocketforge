# readelf -W -l. Sum PT_LOAD sizes and compute the union of mapped pages.
# Do not rely on awk-specific hexadecimal conversion.
function number(s,    i,x,v) {
    if (s !~ /^0x[0-9A-Fa-f]+$/) { bad=1; return 0 }
    for (i=3; i<=length(s); i++) {
        x=index("0123456789abcdef",tolower(substr(s,i,1)))-1
        v=v*16+x
    }
    return v+0
}
$1 == "LOAD" {
    vaddr=number($3)
    filesz=number($5)
    memsz=number($6)
    if (filesz>memsz || memsz>67108864 || vaddr+memsz>4294967296) {bad=1; next}
    count++
    mem+=memsz
    zero+=memsz-filesz
    if (memsz)
        for (page=int(vaddr/4096); page*4096<vaddr+memsz; page++)
            if (!pages[page]++) mapped++
}
END {
    if (bad || !count || !mapped) exit 1
    printf "R10 ELF %s file_bytes=%d load_bytes=%d zero_bytes=%d pages4k=%d\n",name,bytes,mem,zero,mapped
}
