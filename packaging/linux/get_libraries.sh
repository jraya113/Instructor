#!/usr/bin/env bash
# Gets the libraries and the compiler for the Linux package into build/linux-package/libs. Nothing is installed on the system.
#
# - Most of them are ready-made packages of conda-forge, because building Qt and VTK takes hours. libraries.lock names
#   each one with its checksum. They are made for glibc 2.28, so that the programs also start on older systems.
# - FFmpeg is built here, because the one of conda-forge brings OpenH264. Ours has no encoder for H.264 at all, see
#   docs/THIRD_PARTY.md. It has VP8 and Opus instead, which the camera in Author uses on Linux.
# - whisper.cpp is built here, because the one of conda-forge needs the software of a graphics card.
# - VTK for Qt Quick, the QR codes and cpp-httplib are missing there, or have other settings.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
work="$root/build/linux-package"
libs="$work/libs"   # From conda-forge
own="$work/own"     # Built here. It comes first wherever both have a library.
sources="$work/sources"
jobs="${CMAKE_BUILD_PARALLEL_LEVEL:-$(nproc)}"
mkdir -p "$sources" "$own/bin" "$own/include" "$own/lib"

fetch() { # folder, address, SHA-256
    [[ -d "$sources/$1" ]] && return
    curl -sSfL --retry 3 -o "$sources/$1.tar.gz" "$2"
    echo "$3  $sources/$1.tar.gz" | sha256sum --check --quiet
    mkdir "$sources/$1.part"
    tar xzf "$sources/$1.tar.gz" -C "$sources/$1.part" --strip-components=1
    mv "$sources/$1.part" "$sources/$1"
}
github=https://codeload.github.com

if [[ ! -x "$libs/bin/x86_64-conda-linux-gnu-g++" ]]; then
    micromamba="${MICROMAMBA:-$work/micromamba}"
    if [[ ! -x "$micromamba" ]]; then
        curl -sSfL -o "$micromamba" https://github.com/mamba-org/micromamba-releases/releases/download/2.10.0-1/micromamba-linux-64
        echo "73ffc9f5294c552c6abf3c647a014e3076a19e6dccd01286302e923a1cba9d1d  $micromamba" | sha256sum --check --quiet
        chmod +x "$micromamba"
    fi
    MAMBA_ROOT_PREFIX="$work/mamba" "$micromamba" create -y -q -p "$libs" --file "$root/packaging/linux/libraries.lock"
fi
# VTK's CMake files name these, which conda-forge has in a package of its own. Nothing here uses them.
for missing in lib/libvtkIOFFMPEG-9.7.so.9.7 lib/python3.14/site-packages/vtkmodules/vtkIOFFMPEG.cpython-314-x86_64-linux-gnu.so; do
    [[ -e "$libs/$missing" ]] || touch "$libs/$missing"
done
fetch ffmpeg "$github/FFmpeg/FFmpeg/tar.gz/refs/tags/n9.1" 0ac7c9b9806b58eda00a528dcba316a2f33d291d949438900efa811d04b051bd
if ! grep -q 'deadline.*{.i64 = VPX_DL_REALTIME}' "$sources/ffmpeg/libavcodec/libvpxenc.c"; then
    patch -d "$sources/ffmpeg" -p1 < "$root/packaging/linux/ffmpeg_realtime.patch"
fi
fetch whisper "$github/ggml-org/whisper.cpp/tar.gz/refs/tags/v1.8.6" f8e632016ceae556f3132a16c7f704be1e7715595041f474fa81a2b64c1abf7c
fetch httplib "$github/yhirose/cpp-httplib/tar.gz/refs/tags/v0.69.0" b3c60c5bc4c86dfa5b84281229d31c5ac975bc1b99707104fa912f9982e342f1
fetch qr "$github/nayuki/QR-Code-generator/tar.gz/refs/tags/v1.8.0" 2ec0a4d33d6f521c942eeaf473d42d5fe139abcfa57d2beffe10c5cf7d34ae60
fetch vtk "$github/Kitware/VTK/tar.gz/refs/tags/v9.7.3" 22df0b01e54797216b83c8130e01caddb5755d836d2cb6a630bdf4b72d75123b

export PATH="$libs/bin:$PATH"
export CC="$libs/bin/x86_64-conda-linux-gnu-gcc" CXX="$libs/bin/x86_64-conda-linux-gnu-g++"
export PKG_CONFIG_PATH="$libs/lib/pkgconfig:$libs/share/pkgconfig"

if [[ ! -e "$own/lib/libavcodec.so" ]]; then
    mkdir -p "$work/ffmpeg" && cd "$work/ffmpeg"
    # --disable-autodetect leaves out everything that is not named here, also encoders in graphics cards.
    "$sources/ffmpeg/configure" --prefix="$own" --cc="$CC" --enable-shared --disable-static --disable-programs --disable-doc \
        --disable-autodetect --enable-zlib --enable-libvpx --enable-libopus --enable-libmp3lame \
        --extra-cflags="-I$libs/include" --extra-ldflags="-L$libs/lib -Wl,-rpath-link,$libs/lib" > configure.log
    make -j"$jobs" > make.log 2>&1
    make install > install.log
fi

build() { # folder, source, options
    local name="$1" source="$2"
    shift 2
    cmake -S "$source" -B "$work/$name" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_INSTALL_PREFIX=$own" "-DCMAKE_PREFIX_PATH=$own;$libs" \
        -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_POSITION_INDEPENDENT_CODE=ON "$@" > "$work/$name.log"
    cmake --build "$work/$name" --parallel "$jobs" >> "$work/$name.log"
    cmake --install "$work/$name" >> "$work/$name.log"
}
# The same instructions of the processor as in cmake/ports/ggml
[[ -e "$own/lib/libwhisper.a" ]] || build whisper "$sources/whisper" -DBUILD_SHARED_LIBS=OFF -DWHISPER_BUILD_TESTS=OFF -DWHISPER_BUILD_EXAMPLES=OFF -DGGML_NATIVE=OFF -DGGML_OPENMP=OFF \
    -DGGML_SSE42=ON -DGGML_AVX=ON -DGGML_AVX2=ON -DGGML_BMI2=ON -DGGML_FMA=ON -DGGML_F16C=ON
build httplib "$sources/httplib" -DHTTPLIB_COMPILE=OFF -DHTTPLIB_REQUIRE_OPENSSL=OFF -DHTTPLIB_USE_OPENSSL_IF_AVAILABLE=OFF \
    -DHTTPLIB_USE_ZLIB_IF_AVAILABLE=OFF -DHTTPLIB_USE_BROTLI_IF_AVAILABLE=OFF -DHTTPLIB_USE_ZSTD_IF_AVAILABLE=OFF
[[ -e "$own/lib/libvtkGUISupportQtQuick.a" ]] || build small "$root/packaging/linux/small_libraries" "-DSOURCES=$sources"
echo "The libraries are in $libs and $own"
