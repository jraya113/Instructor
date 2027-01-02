# Build tools

Checked on 30 December 2026 on the project's Windows computer. Nothing was installed.

## Windows 11

| Tool | Found | State |
| --- | --- | --- |
| Visual Studio Community 2026 with the C++ tools | 18.13, compiler 14.52 | Ready. Replaces Visual Studio 2022 |
| Windows SDK | 10.0.26100.0 | Ready |
| CMake | 4.3.1, part of Visual Studio | Ready, not on PATH |
| Ninja | 1.13.2, part of Visual Studio | Ready, not on PATH |
| clang-format | 22.1.3, part of Visual Studio | Ready, not on PATH |
| git | 2.56.1 | Ready |
| vcpkg | `C:\vcpkg`, at the baseline that this project pins | Ready |
| Qt 6.12 | Built by vcpkg with the project | Nothing to install |
| Free disk space | 133 GB | Enough |

The build script finds CMake and Ninja inside Visual Studio, so PATH stays as it is. vcpkg keeps finished packages in a cache on this computer. Libraries that match what Spark3D was built with come from there.

vcpkg builds new libraries in the folder `b` of the project. Its name is that short because the PDF library of Qt has files with very long paths, and Windows limits them. So keep the project in a folder with a short path, such as `C:\Instructor`. The folder `b` can be deleted when the libraries are built.

**Nothing is missing for Phase 1 on Windows.**

## Linux, in WSL on the same computer

| System | State |
| --- | --- |
| Ubuntu 24.04 | GCC 13.3, Clang 18, CMake 3.28 and Ninja are there. Missing: `nasm`, vcpkg |
| Ubuntu 22.04 | Only git, curl, tar and Python are there. No compiler |

Ubuntu 24.04, for the Linux build in Phase 1:

```bash
sudo apt-get update
sudo apt-get install -y nasm libxrandr-dev
git clone https://github.com/microsoft/vcpkg ~/vcpkg
git -C ~/vcpkg checkout 2b79905aad2ce7189465c685f90636347f3ba767
~/vcpkg/bootstrap-vcpkg.sh -disableMetrics
```

Building Qt with vcpkg on Linux also needs development packages of the X Window System. The first Linux build shows which ones are missing here, and they are added to this list.

The build script takes the search path of Windows out of WSL's. Otherwise CMake can find Windows libraries, as it did with Anaconda's WebP.

Ubuntu 22.04 can wait until the first release.

## Later phases

| What | For | Phase |
| --- | --- | --- |
| Spark3D v0.8.0-review.13 | Tests of files in both directions. Review.12 is installed and cannot open files of review.13 | 1, step 8 |
| Whisper model `small.en`, 190 MB | Voice commands | 3 |
| NSIS 3.13, `winget install NSIS.NSIS` | Windows installer | 8 |
| Docker, in Linux | Testing the package for Linux Mint, see [its page](linux_package.md). Making it needs nothing | 8 |

Spark3D review.13 can be used from its ZIP file, without replacing the installed version.
