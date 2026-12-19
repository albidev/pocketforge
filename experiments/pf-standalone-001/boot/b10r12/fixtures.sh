#!/bin/sh
# Relative synthetic trees inside a fresh temporary working directory.
set -eu
task() {
    mkdir -p "proc/$1"
    printf '%s (%s) S %s 1 1 0 -1 0 0 0 0 0 1 1 0 0 20 0 1 0 %s 4096 1\n' \
        "$1" "$2" "$3" "$4" > "proc/$1/stat"
}
identity() {
    mkdir -p "$1"
    printf '303a\n' > "$1/idVendor"
    printf '1001\n' > "$1/idProduct"
    printf '9\n' > "$1/devnum"
    printf ' 2\n' > "$1/bNumInterfaces"
}
port() {
    mkdir -p "$1"
    printf '%s\n' "$2" > "$1/bInterfaceNumber"
    printf '%s\n' "$3" > "$1/bInterfaceClass"
}
task 578 rkgame 120 12345
task 120 sh 99 4567
task 99 hcprojector 1 345
task 1 init 0 1
mkdir usb
identity tree
ln -s ../tree usb/1-2.3
port tree/1-2.3:1.1 01 0a
port tree/1-2.3:1.0 00 02
ln -s ../../../drivers/cdc_acm tree/1-2.3:1.0/driver
mkdir usb/usb1
ln -s ../tree/1-2.3:1.0 usb/1-2.3:1.0
mkdir empty empty/usb absent multiple multiple/usb bad bad/usb
ln -s ../../tree multiple/usb/1-2.3
ln -s ../../tree multiple/usb/1-5
identity bad/usb/1-7
port bad/usb/1-7/1-7:1.1 01 02
mkdir overflow overflow/usb wide wide/usb alias alias/usb
i=0
while [ "$i" -lt 70 ]; do
    mkdir "overflow/usb/ignored$i"
    i=$((i+1))
done
identity wide/usb/3-2
printf '5\n' > wide/usb/3-2/bNumInterfaces
identity alias/usb/1-1
rm alias/usb/1-1/idVendor
ln -s idProduct alias/usb/1-1/idVendor
mkdir cycle partial deep
(cd cycle && task 578 a 12 100 && task 12 b 578 10)
(cd partial && task 578 'private ) word' 20 110)
(cd deep && task 578 a 90 23 && task 90 b 50 22 && task 50 c 40 21 && task 40 d 10 20)
