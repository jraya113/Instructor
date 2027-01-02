#!/usr/bin/env bash
# Makes the package for Linux Mint (.deb) with both programs and everything they need. It publishes nothing.
#
#   scripts/pack_linux.sh [--no-build]
#
# It needs curl, git, python3 and dpkg-deb, and installs nothing. packaging/linux/get_libraries.sh gets the libraries and the
# compiler. Afterwards test the package with scripts/test_linux_package.sh. See docs/linux_package.md.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
files="$root/packaging/linux"
work="$root/build/linux-package"
version="$(sed -nE 's/^ *VERSION ([0-9]{4}\.[0-9]+\.[0-9]+).*/\1/p' "$root/CMakeLists.txt" | head -1)"
systems='21.3, 22 and 27' # In the description of the package. Change it with the systems in test_linux_package.sh.
package="$work/SparkAssembler-$version-linux-mint-x64.deb"

[[ "${1:-}" == --no-build ]] || "$files/build.sh"
changes="$(git -C "$root" status --porcelain)"
[[ -z "$changes" ]] || echo "WARNING: There are changes that are not committed. Do not publish this package." >&2

to="$work/package"
app="$to/opt/spark-assembler"
rm -rf "$to" # Only this script makes it.
mkdir -p "$to/DEBIAN" "$to/opt" "$to/usr/bin" "$to/usr/share/"{applications,mime/packages,doc/spark-assembler}
PATH="$work/libs/bin:$PATH" python3 "$files/collect.py" "$root" "$app"
if ! grep -aqF "$version" "$app/SparkAssemblerAuthor"; then
    echo "The programs were built with another version than $version." >&2
    exit 1
fi
sed "s/@VERSION@/$version/; s/@SYSTEMS@/$systems/" "$files/READ ME FIRST.txt" > "$app/READ ME FIRST.txt"

# The old names are for versions of Spark Vault from before the new name, see docs/names.md.
for name in Author Operator; do
    ln -s "/opt/spark-assembler/SparkAssembler$name" "$to/usr/bin/SparkAssembler$name"
    ln -s "/opt/spark-assembler/SparkAssembler$name" "$to/usr/bin/Instructor$name"
done
cp "$files"/files/*.desktop "$to/usr/share/applications"
cp "$files/files/spark-assembler.xml" "$to/usr/share/mime/packages"
cp "$files/files/copyright" "$to/usr/share/doc/spark-assembler"
python3 - "$root/packaging/icons" "$to/usr/share/icons/hicolor" <<'PYTHON'
# The pictures in the icons for Windows are PNG files. Linux wants each size in a folder of its own.
import struct, sys
from pathlib import Path
source, to = map(Path, sys.argv[1:])
for name, icon in {"author": "spark-assembler-author", "operator": "spark-assembler-operator", "instructor": "spark-assembler"}.items():
    data = (source / f"{name}.ico").read_bytes()
    for i in range(struct.unpack_from("<H", data, 4)[0]):
        width, *_, size, start = struct.unpack_from("<BBBBHHII", data, 6 + 16 * i)
        folder = to / f"{width or 256}x{width or 256}" / "apps"
        folder.mkdir(parents=True, exist_ok=True)
        (folder / f"{icon}.png").write_bytes(data[start : start + size])
    (to / "scalable/apps").mkdir(parents=True, exist_ok=True)
    (to / f"scalable/apps/{icon}.svg").write_bytes((source / f"{name}.svg").read_bytes())
PYTHON

size="$(du -sk --apparent-size "$to" | cut -f1)"
sed "s/@VERSION@/$version/; s/@SYSTEMS@/$systems/; s/@SIZE@/$size/" "$files/control.in" > "$to/DEBIAN/control"
find "$to" -type d -exec chmod 755 {} +
find "$to" -type f ! -perm -u+x -exec chmod 644 {} +
(cd "$to" && find opt usr -type f -print0 | sort -z | xargs -0 md5sum) > "$to/DEBIAN/md5sums"
rm -f "$package"
dpkg-deb --root-owner-group -Zxz -z6 --threads-max="$(nproc)" --build "$to" "$package"
echo "Commit:    $(git -C "$root" rev-parse HEAD)"
echo "Package:   $package, $(($(stat -c %s "$package") / 1000000)) MB, $((size / 1000)) MB installed"
echo "SHA-256:   $(sha256sum "$package" | cut -d' ' -f1)"
echo "glibc:     $(find "$app" -type f \( -perm -u+x -o -name '*.so*' \) -exec sh -c 'objdump -T "$1" 2>/dev/null' _ {} \; | grep -oE 'GLIBC_[0-9.]+' | sort -Vu | tail -1) or newer"
