# Allow only the stock PID and basic formatting, graphics and text functions.
$7 == "UND" && NF >= 8 {
    if ($8 !~ /^(getpid|snprintf|memcpy|memset|strlen|strchr|strcpy)@GLIBC_2\.0$/) {
        print "Unexpected R2 import", $8
        bad = 1
    }
    if ($8 == "getpid@GLIBC_2.0") pid = 1
}
END { exit (bad || !pid) }
