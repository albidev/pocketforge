#!/usr/bin/env bash
# Allocate the unmounted ext4 fixture for one CI invocation.
set -eu
umask 077
fixture=$(mktemp -d "${RUNNER_TEMP:?}/q15c.XXXXXX")
mkdir "$fixture/mount"
truncate -s 33554432 "$fixture/image"
printf '%s\n' "$fixture"
