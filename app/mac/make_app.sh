#!/bin/bash
# Makes iConsequence.app for Macs with Apple silicon, signs it for use on this Mac, and checks it.
#
#   app/mac/make_app.sh                   makes build/mac/iConsequence.app from the files as they are now
#   app/mac/make_app.sh --keep [commit]   makes a copy from this commit alone, or from the newest one, in a
#                                         new folder in ~/Applications/iConsequence Test Builds
#
# The signature is local ("ad hoc"). It needs no Apple account, and other Macs will not trust it.
set -eu -o pipefail

repository=$(cd "$(dirname "$0")/../.." && pwd)
test_builds="$HOME/Applications/iConsequence Test Builds"

# The folders that this run made and has to delete when it ends. They start empty, because the shell that
# started the script may have variables with the same names.
checkout=
unfinished=
delete_own_folders() {
    [[ -z $checkout ]] || rm -rf "$checkout"
    [[ -z $unfinished ]] || rm -rf "$unfinished"
}
trap delete_own_folders EXIT

fail() {
    echo "make_app: $1" >&2
    exit 1
}

# Never updates a JUCE that is already there, because someone may be working in it.
check_juce() {
    local needed=$1 found
    [[ -e external/JUCE/.git ]] || git submodule update --init --depth 1 external/JUCE
    found=$(git -C external/JUCE rev-parse HEAD)
    [[ $found == "$needed" ]] || fail "external/JUCE is at $found. Save any changes of yours in it, then run:
git -C external/JUCE fetch --depth 1 origin $needed
git -C external/JUCE checkout $needed"
}

# Works on the current folder.
make_app() {
    local made=$PWD/build/mac
    local app=$made/iConsequence.app
    cmake --preset app-release -DCMAKE_OSX_ARCHITECTURES=arm64
    cmake --build --preset app-release --target iConsequence
    rm -rf "$made"
    cmake --install build/app-release --config Release --component app --prefix "$made"
    codesign --force --sign - "$app"
    check_app "$made" "$app/Contents"
    echo "Made $app"
}

check_app() {
    local made=$1 contents=$2
    python3 app/standalone/check_package.py "$made"
    codesign --verify --strict "$made/iConsequence.app"
    [[ $(lipo -archs "$contents/MacOS/iConsequence") == arm64 ]] || fail "the app is not for Apple silicon alone"
    for file in AppIcon.icns LICENSE.txt NOTICE.txt THIRD-PARTY-NOTICES.txt; do
        [[ -s $contents/Resources/$file ]] || fail "$file is missing inside the app"
    done
    # Draws the page without opening a window, so nothing appears on the screen.
    "$contents/MacOS/iConsequence" "--picture=$made/picture.png" || fail "the app does not start"
}

# Builds in a checkout of its own, so that only what is in the commit can get into the copy.
keep_copy() {
    local commit juce began folder
    commit=$(git rev-parse --verify "$1^{commit}") || fail "there is no commit $1 here. Try: git fetch origin"
    juce=$(git rev-parse "$commit:external/JUCE")
    check_juce "$juce"
    began=$(date '+%Y-%m-%d %H:%M')
    folder="$test_builds/${began% *} ${commit:0:7}"
    [[ ! -e $folder ]] || fail "$folder is already there, and is never replaced"

    mkdir -p build "$test_builds"
    checkout=$(mktemp -d "$repository/build/keep.XXXXXX")
    check_out "$repository" "$commit" "$checkout"
    check_out "$repository/external/JUCE" "$juce" "$checkout/external/JUCE"
    (cd "$checkout"; make_app)

    unfinished=$(mktemp -d "$test_builds/.unfinished.XXXXXX")
    chmod 755 "$unfinished"
    ditto "$checkout/build/mac/iConsequence.app" "$unfinished/iConsequence.app"
    cp "$checkout/build/mac/picture.png" "$unfinished/iConsequence-on-Mac.png"
    describe_copy "$commit" "$began" > "$unfinished/What is in this build.txt"
    # Unlike mv, this fails when the folder has appeared in the meantime.
    python3 -c 'import os, sys; os.rename(sys.argv[1], sys.argv[2])' "$unfinished" "$folder" ||
        fail "could not save the copy as $folder"
    echo "Kept in $folder"
}

# Takes everything from the repository on this Mac.
check_out() {
    local from=$1 commit=$2 to=$3
    git clone --quiet --shared --no-checkout "$from" "$to"
    git -C "$to" checkout --quiet --detach "$commit"
}

describe_copy() {
    echo "iConsequence $1, built $2"
    echo
    if git rev-parse --quiet --verify origin/main > /dev/null; then
        echo "Commits that are not in main:"
        git log --no-merges --format='%h %s' "origin/main..$1"
    else
        echo "The newest commits. There is no origin/main here to compare with:"
        git log --no-merges --format='%h %s' --max-count=20 "$1"
    fi
}

[[ $(uname -sm) == "Darwin arm64" ]] || fail "this needs a Mac with Apple silicon"
cd "$repository"
if [[ $# -eq 0 ]]; then
    recorded_juce=$(git rev-parse :external/JUCE)
    check_juce "$recorded_juce"
    make_app
elif [[ $1 == --keep && $# -le 2 ]]; then
    keep_copy "${2:-HEAD}"
else
    fail "the only option is --keep, with or without a commit"
fi
