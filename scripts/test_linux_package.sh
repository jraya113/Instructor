#!/usr/bin/env bash
# Installs the package for Linux Mint on fresh systems, starts both programs there, and removes it again.
#
#   scripts/test_linux_package.sh <package.deb> [image ...]
#
# It needs Docker. Each system runs in a container that the makers of Linux Mint publish. It has the packages of that version
# of Linux Mint, but no desktop and no graphics card: a virtual screen takes their place. So this does not replace a look at a
# real computer. Set WITHOUT_MINT_SERVER=1 where packages.linuxmint.com cannot be reached. The pictures of the windows are in build/linux-package/pictures.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
package="$(realpath "$1")"
shift
images=("$@")
# Two of our test programs run with the libraries of the package. They need two libraries that the package does not have.
tests="$root/build/linux-package/tests"
mkdir -p "$tests"
cp "$root"/build/linux-package/programs/bin/instructor_{sound,desktop}_tests "$tests"
cp -L "$root"/build/linux-package/libs/lib/{libQt6Test.so.6,libgtest.so.1*} "$tests"
((${#images[@]})) || images=(linuxmintd/mint21.3-amd64 linuxmintd/mint22.3-amd64 linuxmintd/mint27-amd64)
pictures="$root/build/linux-package/pictures"
try() { # image. All of them run at the same time.
    local name log
    name="$(basename "$1")"
    log="$pictures/$name.log"
    mkdir -p "$pictures/$name"
    chmod 777 "$pictures/$name"
    docker run --rm --network host -e WITHOUT_MINT_SERVER -v "$package:/spark-assembler.deb:ro" -v "$root/packaging/linux/test_inside.sh:/test.sh:ro" \
        -v "$tests:/tests:ro" -v "$pictures/$name:/pictures" "$1" bash /test.sh > "$log" 2>&1 || echo "PROBLEM  this system did not pass" >> "$log"
}
for image in "${images[@]}"; do
    try "$image" &
done
wait
failed=0
for image in "${images[@]}"; do
    name="$(basename "$image")"
    echo "== $name"
    grep -E '^(ok|PROBLEM)' "$pictures/$name.log"
    if grep -q '^PROBLEM' "$pictures/$name.log"; then failed=1; fi
done
if ((failed)); then
    echo "FAILED. The logs are in $pictures" >&2
    exit 1
fi
echo "No problem found"
