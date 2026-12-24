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
unfinished_copy=

fail() {
    print -u2 "make_app: $1"
    exit 1
}

# Never updates a JUCE that is already there, because someone may be working in it.
check_juce() {
    [[ -e external/JUCE/.git ]] || git submodule update --init --depth 1 external/JUCE
    local recorded found
    recorded=$(git rev-parse :external/JUCE)
    found=$(git -C external/JUCE rev-parse HEAD)
    [[ $found == $recorded ]] || fail "external/JUCE is at $found, but this commit needs $recorded.
Save any changes of yours in it, then run: git submodule update --init --depth 1"
}

# The copy is named after one commit, so the files must be those of that commit from start to end.
start_copy() {
    commit=$(git rev-parse HEAD)
    began=$(date '+%Y-%m-%d %H:%M')
    folder="$test_builds/${began% *} $(git rev-parse --short $commit)"
    check_copy
}

check_copy() {
    local newest changes
    newest=$(git rev-parse HEAD) || fail "git could not name the commit. Nothing was kept"
    [[ $newest == $commit ]] || fail "the commit changed during the build. Nothing was kept, so run this again"
    changes=$(list_changes . && list_changes external/JUCE) || fail "git could not look for changes. Nothing was kept"
    [[ -z $changes ]] || fail "there are changes that are not in a commit, so the copy's name would be wrong. Nothing was kept"
    [[ ! -e $folder ]] || fail "$folder is already there, and is never replaced"
}

# Says in full what to look for, because Git's settings can leave things out.
list_changes() {
    git -C "$1" status --porcelain --ignore-submodules=none --untracked-files=all
}

build_app() {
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

describe_copy() {
    print "iConsequence $commit, built $began\n"
    if git rev-parse --quiet --verify origin/main > /dev/null; then
        print "Commits that are not in main:"
        git log --no-merges --format='%h %s' origin/main..$commit
    else
        print "The newest commits. There is no origin/main here to compare with:"
        git log --no-merges --format='%h %s' --max-count=20 $commit
    fi
}

# Nobody ever sees half a copy: it gets its name only when it is complete.
keep_copy() {
    check_copy
    mkdir -p "$test_builds"
    unfinished_copy=$(mktemp -d "$test_builds/.unfinished.XXXXXX")
    # Joined, because when set -e ends a function zsh 5.9 does not run the trap that cleans up.
    chmod 755 "$unfinished_copy" &&
        ditto "$app" "$unfinished_copy/iConsequence.app" &&
        describe_copy > "$unfinished_copy/What is in this build.txt" &&
        rename_to_new "$unfinished_copy" "$folder" ||
        fail "could not save the copy as $folder"
    print "Kept in $folder"
}

# Unlike mv, this fails when the new name is already taken.
rename_to_new() {
    python3 -c 'import os, sys; os.rename(sys.argv[1], sys.argv[2])' "$1" "$2"
}

remove_unfinished_copy() {
    [[ -z $unfinished_copy ]] || rm -rf "$unfinished_copy"
}

[[ $# -eq 0 || ($# -eq 1 && $1 == --keep) ]] || fail "the only option is --keep"
[[ $(uname -sm) == "Darwin arm64" ]] || fail "this needs a Mac with Apple silicon"
trap remove_unfinished_copy EXIT
trap 'remove_unfinished_copy; exit 1' INT TERM HUP
cd "$repository"
check_juce
if [[ ${1:-} == --keep ]]; then start_copy; fi
build_app
pack_app
check_app
print "Made $app"
if [[ ${1:-} == --keep ]]; then keep_copy; fi
