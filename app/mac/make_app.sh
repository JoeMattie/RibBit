#!/bin/bash
# Makes RibBit.app for Macs with Apple silicon, signs it for use on this Mac, and checks it.
#
#   app/mac/make_app.sh                   makes build/mac/RibBit.app from the files as they are now
#   app/mac/make_app.sh --keep [commit]   makes a copy from this commit alone, or from the newest one, in a
#                                         new folder in ~/Applications/RibBit Test Builds
#   app/mac/make_app.sh --release <version> [--replace]
#                                         makes such a copy for a release that is on GitHub, from the commit of
#                                         that release, and adds it there as a zip. A Mac zip that is already
#                                         there stays, unless you say --replace.
#
# The signature is local ("ad hoc"). It needs no Apple account, and other Macs will not trust it. Only the app of a
# release gets one that they trust, if this Mac has what sign_app.py needs.
set -eu -o pipefail

repository=$(cd "$(dirname "$0")/../.." && pwd)
test_builds="$HOME/Applications/RibBit Test Builds"

# The folders that this run made and has to delete when it ends. They start empty, because the shell that
# started the script may have variables with the same names.
checkout=
unfinished=
delete_own_folders() {
    # One that cannot be deleted must not keep the other from being deleted.
    [[ -z $checkout ]] || rm -rf "$checkout" || true
    [[ -z $unfinished ]] || rm -rf "$unfinished" || true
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

# Works on the current folder. Without a version, the app shows the one of the project.
make_app() {
    local made=$PWD/build/mac
    local app=$made/RibBit.app
    cmake --preset app-release -DCMAKE_OSX_ARCHITECTURES=arm64 "-DICONSEQUENCE_BUILD_VERSION=${1:-}"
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
    codesign --verify --strict "$made/RibBit.app"
    [[ $(lipo -archs "$contents/MacOS/RibBit") == arm64 ]] || fail "the app is not for Apple silicon alone"
    for file in AppIcon.icns LICENSE.txt NOTICE.txt THIRD-PARTY-NOTICES.txt; do
        [[ -s $contents/Resources/$file ]] || fail "$file is missing inside the app"
    done
    # Draws the page without opening a window, so nothing appears on the screen.
    "$contents/MacOS/RibBit" "--picture=$made/picture.png" || fail "the app does not start"
}

keep_copy() {
    local commit began folder
    commit=$(git rev-parse --verify "$1^{commit}") || fail "there is no commit $1 here. Try: git fetch origin"
    began=$(date '+%Y-%m-%d %H:%M')
    folder="$test_builds/${began% *} ${commit:0:7}"
    [[ ! -e $folder ]] || fail "$folder is already there, and is never replaced"
    build_commit "$commit"
    save_copy "$folder" "$commit" "RibBit $commit, built $began"
}

# Changes nothing in the release except its Mac zip.
release_app() {
    local version=$1 replace=${2:-} name=RibBit-$1-Mac.zip release commit there began zip
    release=$(read_release "$version")
    commit=${release#* }
    there=$(checksum_on_github "$version" "$name")
    [[ -z $there || -n $replace ]] || fail "release $version already has $name. To replace it, add --replace"
    git fetch --quiet origin "$commit"
    began=$(date '+%Y-%m-%d %H:%M')
    build_commit "$commit" "$version"
    # When this fails, it says why, and the release goes on with the local signature.
    python3 "$repository/app/mac/sign_app.py" "$checkout/build/mac/RibBit.app" "$version" "$commit" || true

    zip=$checkout/build/$name
    ditto -c -k --norsrc --noextattr --noacl --keepParent "$checkout/build/mac/RibBit.app" "$zip"
    check_zip "$zip" "$version" "$commit"
    [[ $(read_release "$version") == "$release" ]] ||
        fail "release $version changed during the build, so nothing was added to it"
    gh release upload "$version" "$zip" ${replace:+--clobber}
    there=$(checksum_on_github "$version" "$name")
    [[ $there == "sha256:$(shasum -a 256 "$zip" | cut -d ' ' -f 1)" ]] ||
        fail "the $name on GitHub is not the file that was checked. Run this again with --replace"
    echo "Added $name to release $version"
    save_copy "$test_builds/${began/:/.} $version" "$commit" "RibBit $version, commit $commit, built $began"
}

# Prints the id and the commit of a published test release. A tag can be moved, so it must agree with the
# end of the text, where release.yml names the commit that the Windows app is made from.
read_release() {
    local version=$1 about commit footer
    about=$(gh release view "$version" --json databaseId,isDraft,isPrerelease,body \
        --jq '"\(.databaseId) \(.isDraft) \(.isPrerelease)", .body' | tr -d '\r') ||
        fail "could not find release $version on GitHub"
    [[ ${about%%$'\n'*} == *" false true" ]] || fail "release $version is a draft, or is not a pre-release"
    commit=$(gh api "repos/{owner}/{repo}/commits/tags/$version" --jq .sha) || fail "could not read the tag $version"
    footer=$'\n---\n\n'"Version $version, commit $commit"$'\n<!-- run '
    [[ $about =~ "$footer"[0-9]+" -->"$ ]] ||
        fail "release $version has its tag at commit $commit, but its text ends with:
$(tail -n 2 <<< "$about")"
    echo "${about%% *} $commit"
}

# Prints nothing when the release does not have the file.
checksum_on_github() {
    gh release view "$1" --json assets --jq ".assets[] | select(.name == \"$2\") | .digest | tostring"
}

# Testers get the zip, so this looks at an app that came out of it.
check_zip() {
    local zip=$1 version=$2 commit=$3 unpacked=$checkout/build/unpacked
    ditto -x -k "$zip" "$unpacked"
    codesign --verify --strict "$unpacked/RibBit.app"
    "$unpacked/RibBit.app/Contents/MacOS/RibBit" "--build-info=$unpacked/build.txt" ||
        fail "the app cannot say which build it is"
    [[ $(< "$unpacked/build.txt") == "version=$version"$'\n'"commit=$commit"$'\n'"changed=no" ]] ||
        fail "the app is not version $version from commit $commit. It says: $(< "$unpacked/build.txt")"
}

# Builds in a checkout of its own, so that only what is in the commit can get into the app.
build_commit() {
    local commit=$1 version=${2:-} juce
    git cat-file -e "$commit:cmake/ProductName.cmake" 2> /dev/null ||
        fail "commit $commit is too old: the app does not have the name RibBit there"
    juce=$(git rev-parse "$commit:external/JUCE")
    check_juce "$juce"
    mkdir -p build
    checkout=$(mktemp -d "$repository/build/keep.XXXXXX")
    check_out "$repository" "$commit" "$checkout"
    check_out "$repository/external/JUCE" "$juce" "$checkout/external/JUCE"
    (cd "$checkout"; make_app "$version")
}

# Takes everything from the repository on this Mac.
check_out() {
    local from=$1 commit=$2 to=$3
    git clone --quiet --shared --no-checkout "$from" "$to"
    git -C "$to" checkout --quiet --detach "$commit"
}

save_copy() {
    local folder=$1 commit=$2 title=$3
    mkdir -p "$test_builds"
    unfinished=$(mktemp -d "$test_builds/.unfinished.XXXXXX")
    chmod 755 "$unfinished"
    ditto "$checkout/build/mac/RibBit.app" "$unfinished/RibBit.app"
    cp "$checkout/build/mac/picture.png" "$unfinished/RibBit-on-Mac.png"
    { echo "$title"; echo; list_commits "$commit"; } > "$unfinished/What is in this build.txt"
    # Unlike mv, this fails when the folder has appeared in the meantime.
    python3 -c 'import os, sys; os.rename(sys.argv[1], sys.argv[2])' "$unfinished" "$folder" ||
        fail "could not save the copy as $folder"
    echo "Kept in $folder"
}

list_commits() {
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
elif [[ $1 == --release && ( $# -eq 2 || ( $# -eq 3 && $3 == --replace ) ) ]]; then
    number='(0|[1-9][0-9]*)'
    [[ $2 =~ ^$number\.$number\.$number(-test\.[1-9][0-9]*)?$ ]] || fail "invalid release version: $2"
    release_app "$2" "${3:-}"
else
    fail "use it without options, with --keep [commit], or with --release <version> [--replace]"
fi
