#!/bin/sh
# Run only in a fresh test directory.
set -eu
mkdir fixture
mkdir fixture/etc fixture/etc/init.d
printf abc > fixture/etc/inittab
printf 'synthetic startup\n' > fixture/etc/init.d/rcS
mkdir special
mkdir special/fixture special/fixture/etc special/fixture/etc/init.d
ln -s ../../../fixture/etc/inittab special/fixture/etc/inittab
mkfifo special/fixture/etc/init.d/rcS
truncate -s 131073 special/fixture/etc/init.d/rcK
mkdir links
mkdir links/fixture
ln -s ../../fixture/etc links/fixture/etc
mkdir absent
