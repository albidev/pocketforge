# Conservative import ceiling, not a substitute for the vendor libc audit.
{
    for (i = 1; i < NF; i++) {
        if ($i != "UND") continue
        symbol = $(i+1)
        if (symbol !~ /@GLIBC_/) break
        if (symbol !~ /^[^@]+@GLIBC_[0-9]+\.[0-9]+(\.[0-9]+)?$/) {
            print "Unexpected GLIBC import: " symbol
            bad = 1
            break
        }
        seen[symbol] = 1
        version = symbol
        sub(/^.*@GLIBC_/, "", version)
        split(version, v, ".")
        if (v[1]+0 > 2 || (v[1]+0 == 2 && (v[2]+0 > 19 || (v[2]+0 == 19 && v[3]+0 > 0)))) {
            print "Unsupported stock GLIBC import: " symbol
            bad = 1
        }
        break
    }
}
END {
    if (!("__fxstat64@GLIBC_2.2" in seen)) {
        print "Missing required compatibility import: __fxstat64@GLIBC_2.2"
        bad = 1
    }
    if (!("__lxstat64@GLIBC_2.2" in seen)) {
        print "Missing required compatibility import: __lxstat64@GLIBC_2.2"
        bad = 1
    }
    if (!bad) print "PASS GLIBC import ceiling and required stat compatibility imports"
    exit bad+0
}
