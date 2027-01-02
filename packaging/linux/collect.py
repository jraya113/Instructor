#!/usr/bin/env python3
"""Puts both programs with every library that they need into one folder, for scripts/pack_linux.sh.

    collect.py <folder of the repository> <new folder for the programs>

It follows the libraries from the programs and plugins on, as scripts/pack_windows.ps1 does. Some have to come from the
system, see FROM_SYSTEM. Everything else is copied. It ends with an error when a library is missing, or when one is under
a license that Spark Assembler may not use.
"""
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT, TO = Path(sys.argv[1]), Path(sys.argv[2])
WORK = ROOT / "build/linux-package"
LIBS, OWN, BIN = WORK / "libs", WORK / "own", WORK / "programs/bin"

# These belong to the system: the C library, the graphics driver, the screen, the sound, and what reads its settings.
# The package names the Debian packages that have them, see packaging/linux/control.in.
FROM_SYSTEM = re.compile(
    r"^(ld-linux-x86-64|libc|libm|libdl|libpthread|librt|libresolv|libanl|libutil"
    r"|libGL|libGLX|libEGL|libOpenGL|libGLdispatch|libdrm|libgbm"
    r"|libX11|libX11-xcb|libXext|libXrandr|libXrender|libXcursor|libXi|libXfixes|libSM|libICE|libxcb|libxcb-[a-z0-9]+"
    r"|libxkbcommon|libxkbcommon-x11|libfontconfig|libdbus-1|libpulse|libasound|libudev)\.so"
)
PLUGINS = {
    "iconengines": "*", "imageformats": "*", "multimedia": "*", "networkinformation": "*networkmanager*", "platforminputcontexts": "*",
    "platforms": "libq[xo][cf]*", "platformthemes": "*", "tls": "*", "xcbglintegrations": "*",
}  # Of the platforms, only the one for X11 and the one without a screen. VTK draws with X11, also under Wayland.
QML = ["QML", "Qt", "QtCore", "QtMultimedia", "QtNetwork", "QtQml", "QtQuick"]
NOT_NEEDED = ["Qt/test", "Qt/labs/lottieqt", "QtQuick/Pdf", "QtQuick/tooling", "QtQuick/VirtualKeyboard", "QtQuick/LocalStorage", "QtQuick/Controls/designer"]
# What the programs contain without a library file of its own, and what is built here
IN_THE_PROGRAMS = ["nlohmann_json"]
BUILT_HERE = {
    "ffmpeg": ["COPYING.LGPLv2.1", "LICENSE.md"], "whisper": ["LICENSE"], "httplib": ["LICENSE"], "qr": ["cpp/qrcodegen.hpp"],
}


def run(*command):
    return subprocess.run([str(c) for c in command], check=True, capture_output=True, text=True).stdout


def is_elf(path):
    with open(path, "rb") as file:
        return file.read(4) == b"\x7fELF"


def copy_programs():
    TO.mkdir(parents=True)
    for name in ["SparkAssemblerAuthor", "SparkAssemblerOperator", "instructor-connect", "SparkAssembler.mcpb", "cadmpeg"]:
        shutil.copy2((BIN / name).resolve(), TO / name)
    (TO / "speech").mkdir()
    for model in (BIN / "speech").glob("*.bin"):
        shutil.copy2(model.resolve(), TO / "speech")
    (TO / "samples").mkdir()
    for sample in (ROOT / "samples").glob("shaft_support.*"):
        shutil.copy2(sample, TO / "samples")
    for kind, names in PLUGINS.items():
        (TO / "plugins" / kind).mkdir(parents=True)
        for plugin in (LIBS / "lib/qt6/plugins" / kind).glob(names):
            shutil.copy2(plugin, TO / "plugins" / kind)
    for module in QML:
        shutil.copytree(LIBS / "lib/qt6/qml" / module, TO / "qml" / module, ignore=shutil.ignore_patterns("*.qmltypes", "objects-*"))
    for folder in NOT_NEEDED:
        shutil.rmtree(TO / "qml" / folder, ignore_errors=True)
    (TO / "qt6.conf").write_text("[Paths]\nPrefix=.\nPlugins=plugins\nQmlImports=qml\n")


def copy_libraries():
    """Gives the copied libraries: name of the file -> where it came from."""
    (TO / "lib").mkdir()
    queue = [p for p in TO.rglob("*") if p.is_file() and is_elf(p) and p.name != "cadmpeg"]
    found, missing, system = {}, [], set()
    while queue:
        file = queue.pop()
        for name in run("patchelf", "--print-needed", file).split():
            if name in found:
                continue
            if FROM_SYSTEM.match(name):
                system.add(name)
                continue
            source = next((folder / "lib" / name for folder in (OWN, LIBS) if (folder / "lib" / name).exists()), None)
            if source is None:
                missing.append(f"{name} for {file.name}")
                continue
            found[name] = source.resolve()
            shutil.copy2(source.resolve(), TO / "lib" / name)
            queue.append(TO / "lib" / name)
    if missing:
        sys.exit("Libraries are missing: " + ", ".join(missing))
    print("From the system:", " ".join(sorted(system)))
    return found


def set_paths():
    """Every file looks for its libraries in `lib`, wherever the folder is."""
    strip = LIBS / "bin/x86_64-conda-linux-gnu-strip"
    for file in [p for p in TO.rglob("*") if p.is_file() and is_elf(p) and p.name != "cadmpeg"]:
        file.chmod(0o755)
        up = "/".join([".."] * (len(file.relative_to(TO).parts) - 1))
        if file.name != "instructor-connect":
            run("patchelf", "--force-rpath", "--set-rpath", "$ORIGIN/" + (f"{up}/lib" if up else "lib"), file)
        run(strip, "--strip-unneeded", file)


def is_gpl_only(terms):
    """The runtime libraries of GCC may be used by programs under any license. "OR" leaves the choice to us."""
    return all(re.search(r"(?<!L)GPL", option) and not re.search(r"exception", option, re.I) for option in re.split(r"\bOR\b", terms))


def check_qt():
    """Qt has parts that are under the GPL only. Its makers name the license of each file, and conda-forge only one for all."""
    terms = {}
    for document in (LIBS / "lib/qt6/sbom").glob("*.spdx"):
        pairs = re.findall(r"^FileName: \./(\S+)$.*?^LicenseConcluded: ([^\n]+)$", document.read_text(), re.M | re.S)
        terms.update({re.sub(r"(\.so\.\d+)[\d.]*$", r"\1", Path(name).name): text for name, text in pairs})
    problems = []
    for file in [p for p in TO.rglob("*.so*") if p.name.startswith("libQt6") or p.parent.parent.name == "plugins" or "qml" in p.parts]:
        if file.name not in terms:
            problems.append(f"Qt does not say which license {file.name} has")
        elif is_gpl_only(terms[file.name]):
            problems.append(f"{file.name} is under {terms[file.name]}")
    return problems


def copy_licenses(libraries):
    """One text for each package that a copied file comes from."""
    to = TO / "licenses"
    to.mkdir()
    packages, owner = {}, {}
    for meta in (LIBS / "conda-meta").glob("*.json"):
        package = json.loads(meta.read_text())
        packages[package["name"]] = package
        for name in package["files"]:
            owner[name] = package["name"]
    used = set(IN_THE_PROGRAMS) | {"qt6-main", "qt6-multimedia", "qt6-webengine"}
    for path in libraries.values():
        if path.is_relative_to(LIBS.resolve()):
            used.add(owner[str(path.relative_to(LIBS.resolve()))])
    problems = check_qt()
    for name in sorted(used):
        package = packages[name]
        terms = package.get("license") or ""
        if name.startswith("qt6-"):
            terms = "LGPL-3.0-only, and the licenses of the parts below"  # See check_qt.
        elif is_gpl_only(terms):
            problems.append(f"{name} is under {terms}")
        texts = sorted(p for p in (Path(package["extracted_package_dir"]) / "info/licenses").rglob("*") if p.is_file())
        texts = texts or [LIBS / name for name in package["files"] if "share/licenses/" in name]  # GCC has them there.
        if not texts:
            problems.append(f"{name} ({terms}) has no license text")
        content = f"{name} {package['version']}\nLicense: {terms}\nFrom: {package['url']}\n"
        for text in texts:
            content += f"\n{'-' * 20} {text.name} {'-' * 20}\n\n" + text.read_text(errors="replace")
        (to / f"{name}.txt").write_text(content)
        print(f"  {name} {package['version']}: {terms}")
    for name, files in BUILT_HERE.items():
        parts = [(WORK / "sources" / name / file).read_text(errors="replace") for file in files]
        if name == "qr":  # The license is the comment at the start of its file.
            parts = [parts[0].split("*/")[0] + "*/\n"]
        (to / f"{name}.txt").write_text("\n\n".join(parts))
    for text in (ROOT / "packaging/licenses").iterdir():
        shutil.copy2(text, to)
    shutil.copy2(next((ROOT / "build/tools").glob("cadmpeg-*/**/LICENSE*")), to / "cadmpeg.txt")
    shutil.copy2(ROOT / "docs/THIRD_PARTY.md", to)
    unwanted = [p.name for p in TO.rglob("*") if re.match(r"lib(x264|x265|openh264|fftw|jack|postproc|readline|gdbm|gtest|gmock|Qt6Test|Qt6WebEngineC)", p.name)]
    problems += [f"{name} must not be there" for name in unwanted]
    if problems:
        sys.exit("PROBLEM: " + "\nPROBLEM: ".join(problems))


copy_programs()
copied = copy_libraries()
set_paths()
copy_licenses(copied)
print(f"{len(copied)} libraries")
