# Only the fixed read path, PID, text and renderer. Require the actual I/O.
$7 == "UND" && NF >= 8 {
    if ($8 !~ /^(open|read|memcmp|close|__errno_location|getpid|snprintf|memcpy|memset|strlen|strchr|strcpy)@GLIBC_2\.0$/) {
        print "Unexpected R3 import", $8
        bad = 1
    }
    split($8, parts, "@")
    seen[parts[1]] = 1
}
END { exit (bad || !seen["open"] || !seen["read"] || !seen["close"] || !seen["memcmp"] || !seen["getpid"]) }
