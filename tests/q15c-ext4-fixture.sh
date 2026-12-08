#!/usr/bin/env bash
set -eu
scratch=$(mktemp -d)
trap 'find "$scratch" -depth -delete' EXIT
export RUNNER_TEMP="$scratch/runner temp"
mkdir "$RUNNER_TEMP" "$scratch/outside"
printf 'preserve\n' > "$scratch/expected"
cp "$scratch/expected" "$scratch/outside/image"
ln -s "$scratch/outside/image" "$RUNNER_TEMP/q15c-ext4.img"
ln -s "$scratch/outside" "$RUNNER_TEMP/q15c-ext4"

previous=''
for invocation in 1 2; do
    fixture=$(bash tools/q15c-ext4-fixture.sh)
    [[ "${fixture%/*}" == "$RUNNER_TEMP" && "$fixture" != "$previous" ]]
    [[ -d "$fixture" && ! -L "$fixture" ]]
    [[ $(find "$fixture" -prune -perm 0700) == "$fixture" ]]
    [[ -d "$fixture/mount" && ! -L "$fixture/mount" ]]
    [[ -f "$fixture/image" && ! -L "$fixture/image" ]]
    [[ $(wc -c < "$fixture/image") -eq 33554432 ]]
    cmp "$scratch/expected" "$scratch/outside/image"
    [[ $(ls -A "$scratch/outside") == image ]]
    previous=$fixture
done
echo 'Two private ext4 fixtures allocated. Both planted links left the sentinel intact.'
