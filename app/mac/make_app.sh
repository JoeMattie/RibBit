#!/bin/zsh
# Makes iConsequence.app for Macs with Apple silicon, signs it for use on this Mac, and checks it.
#
#   app/mac/make_app.sh          makes build/mac/iConsequence.app
#   app/mac/make_app.sh --keep   also puts a copy in ~/Applications/iConsequence Test Builds,
#                                in a new folder named with the date and commit
#
# The signature is local ("ad hoc"). It needs no Apple account, and other Macs will not trust it.
set -eu -o pipefail

repository=${0:A:h:h:h}
build=$repository/build/app-release
made=$repository/build/mac
app=$made/iConsequence.app
test_builds="$HOME/Applications/iConsequence Test Builds"

fail() {
    print -u2 "make_app: $1"
    exit 1
}

build_app() {
    [[ -e external/JUCE/CMakeLists.txt ]] || git submodule update --init --depth 1
    cmake --preset app-release -DCMAKE_OSX_ARCHITECTURES=arm64
    cmake --build --preset app-release --target iConsequence
}

pack_app() {
    rm -rf "$made"
    cmake --install "$build" --config Release --component app --prefix "$made"
    codesign --force --sign - "$app"
}

check_app() {
    local contents=$app/Contents
    python3 app/standalone/check_package.py "$made"
    codesign --verify --strict "$app"
    [[ $(lipo -archs "$contents/MacOS/iConsequence") == arm64 ]] || fail "the app is not for Apple silicon alone"
    for file in AppIcon.icns LICENSE.txt NOTICE.txt THIRD-PARTY-NOTICES.txt; do
        [[ -s $contents/Resources/$file ]] || fail "$file is missing inside the app"
    done
    # Draws the page without opening a window, so nothing appears on the screen.
    "$contents/MacOS/iConsequence" "--picture=$made/picture.png" || fail "the app does not start"
}

keep_copy() {
    [[ -z $(git status --porcelain) ]] || fail "commit your changes first, so that the copy's name says what is in it"
    local folder="$test_builds/$(date +%Y-%m-%d) $(git rev-parse --short HEAD)"
    [[ ! -e $folder ]] || fail "$folder is already there, and is never replaced"
    mkdir -p "$folder"
    ditto "$app" "$folder/iConsequence.app"
    {
        print "iConsequence $(git rev-parse HEAD), built $(date '+%Y-%m-%d %H:%M')"
        print "\nCommits that are not in main:"
        git log --no-merges --format='%h %s' origin/main..HEAD
    } > "$folder/What is in this build.txt"
    print "Kept in $folder"
}

[[ $# -eq 0 || ($# -eq 1 && $1 == --keep) ]] || fail "the only option is --keep"
[[ $(uname -sm) == "Darwin arm64" ]] || fail "this needs a Mac with Apple silicon"
cd "$repository"
build_app
pack_app
check_app
print "Made $app"
if [[ ${1:-} == --keep ]]; then keep_copy; fi
