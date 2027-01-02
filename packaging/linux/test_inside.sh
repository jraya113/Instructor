#!/usr/bin/env bash
# What scripts/test_linux_package.sh does inside each system
export DEBIAN_FRONTEND=noninteractive LC_ALL=C.UTF-8
app=/opt/spark-assembler
problems=0
check() { # text, command...
    local text="$1"
    shift
    if "$@"; then echo "ok       $text"; else echo "PROBLEM  $text"; problems=$((problems + 1)); fi
}
quiet() { "$@" > /dev/null 2>&1; }

if [[ -n "${WITHOUT_MINT_SERVER:-}" ]]; then # Where packages.linuxmint.com cannot be reached, those of Ubuntu take their place.
    sed -i '/packages.linuxmint.com/d' /etc/apt/sources.list /etc/apt/sources.list.d/*.list
    rm -rf /etc/apt/preferences.d/*
fi
apt-get update
check "installs with the packages of this system" apt-get install -y /spark-assembler.deb
check "asks for no package that is missing" quiet dpkg --configure -a
apt-get install -y --no-install-recommends xvfb x11-utils x11-apps imagemagick xdg-utils libglib2.0-bin desktop-file-utils
# A test must not hide a library that the package forgot to ask for.
version="$(dpkg-query -W -f '${Version}' spark-assembler)"

resolved() { # Every library and every function that a program or plugin needs is there.
    local file out bad=0
    [[ -d $app ]] || return 1
    while read -r file; do
        out="$(ldd -r "$file" 2>&1 | grep -E 'not found|undefined symbol')" && { echo "$file: $out"; bad=1; }
    done < <(find $app -type f \( -name '*.so*' -o -perm -u+x \) ! -name '*.qml' ! -name cadmpeg)
    return $bad
}
check "every library finds what it needs" resolved

useradd -m -s /bin/bash worker
Xvfb :7 -screen 0 1600x1000x24 > /dev/null 2>&1 &
sleep 2
as_worker() { su worker -c "export DISPLAY=:7 LC_ALL=C.UTF-8 XDG_RUNTIME_DIR=/tmp/worker; mkdir -p -m 700 /tmp/worker; cd; $*"; }
sample=$app/samples/shaft_support.winst
check "Author opens the sample" as_worker "timeout 90 SparkAssemblerAuthor --self-test --picture=/pictures/author.png $sample"
check "Operator opens the sample" as_worker "timeout 90 SparkAssemblerOperator --self-test --picture=/pictures/operator.png --step=3 $sample"
check "Author writes the page for browsers" as_worker "timeout 90 SparkAssemblerAuthor --self-test --publish=/tmp/page.html $sample && test -s /tmp/page.html"
check "Author writes the PDF" as_worker "timeout 90 SparkAssemblerAuthor --self-test --pdf=/tmp/page.pdf $sample && test -s /tmp/page.pdf"
check "Author opens a STEP file" as_worker "timeout 90 SparkAssemblerAuthor --self-test --picture=/pictures/step.png $app/samples/shaft_support.step"
check "the old names start the programs too" as_worker "QT_QPA_PLATFORM=offscreen timeout 60 InstructorAuthor --self-test"
check "the program for AI programs answers" as_worker "echo '{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"ping\"}' | $app/instructor-connect | grep -q result"
check "cadmpeg starts" quiet $app/cadmpeg --version

with_package() { as_worker "LD_LIBRARY_PATH=$app/lib:/tests QT_PLUGIN_PATH=$app/plugins timeout 120 $*"; }
check "sounds and videos play" with_package env QT_QPA_PLATFORM=offscreen /tests/instructor_sound_tests
check "the camera window takes pictures and records a video" with_package "/tests/instructor_desktop_tests --gtest_filter=CameraDialog.*"

normal_start() { # As from the menu, with the startup screen, and without the help of --self-test
    local program="$1" class="$2" picture="$3"
    as_worker "$program $sample" &
    sleep 12
    DISPLAY=:7 xwd -root -silent | convert xwd:- "/pictures/$picture"
    local ids
    ids="$(DISPLAY=:7 xwininfo -root -tree | grep -F "\"$class\"" | head -3)"
    echo "$ids"
    pkill -TERM -f "$program" || return 1 # It is still running
    sleep 2
    [[ -n "$ids" ]]
}
check "Author stays open after a normal start, with the name that the menu expects" normal_start SparkAssemblerAuthor "Instructor Author" author_screen.png
check "Operator stays open after a normal start, with the name that the menu expects" normal_start SparkAssemblerOperator "Instructor Operator" operator_screen.png

check "the entries of the menu are correct" desktop-file-validate /usr/share/applications/spark-assembler-*.desktop
# The panel shows the icon of the entry that has the name of the window. With two such entries it can show the wrong icon.
check "each name of a window belongs to one entry" test -z "$(cat /usr/share/applications/spark-assembler-*.desktop | grep '^StartupWMClass=' | sort | uniq -d)"
kind=application/x-spark-assembler-instruction
check "the system knows .winst files" test "$(as_worker "xdg-mime query filetype $sample")" = "$kind"
check "a double-click opens them in Author" test "$(as_worker "xdg-mime query default $kind")" = spark-assembler-author.desktop
check "the icons are there" test -s /usr/share/icons/hicolor/48x48/apps/spark-assembler-author.png

as_worker "mkdir -p .local/share/Instructor && echo kept > .local/share/Instructor/mine.txt"
check "installing it again works" quiet apt-get install -y --reinstall /spark-assembler.deb
check "it can be removed" quiet apt-get remove -y spark-assembler
check "nothing is left behind" test -n "$version" -a ! -e $app -a ! -e /usr/bin/SparkAssemblerAuthor -a ! -e /usr/share/applications/spark-assembler-author.desktop
check "the settings of the user stay" test -s /home/worker/.local/share/Instructor/mine.txt
exit $((problems > 0))
