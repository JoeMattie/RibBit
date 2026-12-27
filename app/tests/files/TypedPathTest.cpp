#include "files/TypedPath.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace iconsequence;

namespace {
struct Typed {
    std::string text, path;
};

void check(const std::vector<Typed>& all, const TypedIn& place)
{
    for (const auto& [text, path] : all) {
        CAPTURE(text);
        CHECK(wholePath(text, place) == path);
    }
}
} // namespace

TEST_CASE("typed paths: on a Mac, every way to write one leads to the same folder")
{
    const TypedIn place{.folder = "/Users/ann/Music/Band", .home = "/Users/ann", .isOnWindows = false};
    check({{"/Users/ann/Songs", "/Users/ann/Songs"},
           {"/Users/ann/Songs/", "/Users/ann/Songs"},
           {"  /Users/ann/Songs\n", "/Users/ann/Songs"},
           {"\"/Users/ann/My songs\"", "/Users/ann/My songs"},
           {"//Users///ann/./Songs", "/Users/ann/Songs"},
           {"~", "/Users/ann"},
           {"~/Songs", "/Users/ann/Songs"},
           {"/", "/"},
           {"/..", "/"},
           {"/Volumes/Stick/", "/Volumes/Stick"},
           // From the folder that is shown.
           {"Old", "/Users/ann/Music/Band/Old"},
           {"Old/Bus.rib", "/Users/ann/Music/Band/Old/Bus.rib"},
           {".", "/Users/ann/Music/Band"},
           {"..", "/Users/ann/Music"},
           {"../../Songs", "/Users/ann/Songs"},
           // Only names on a Mac.
           {"E:", "/Users/ann/Music/Band/E:"},
           {"~old", "/Users/ann/Music/Band/~old"},
           {"A\\B", "/Users/ann/Music/Band/A\\B"},
           {"\\\\A", "/Users/ann/Music/Band/\\\\A"},
           {"\"", "/Users/ann/Music/Band/\""},
           {"\xc3\x9c" "ben", "/Users/ann/Music/Band/\xc3\x9c" "ben"}},
          place);
}

TEST_CASE("typed paths: on Windows, every way to write one leads to the same folder")
{
    const TypedIn place{.folder = R"(D:\Music\Band)", .home = R"(C:\Users\ann)", .isOnWindows = true};
    check({{R"(C:\Users\ann\Songs)", R"(C:\Users\ann\Songs)"},
           {R"(C:\Users\ann\Songs\)", R"(C:\Users\ann\Songs)"},
           {R"("C:\Users\ann\My songs")", R"(C:\Users\ann\My songs)"}, // As Explorer copies it.
           {"C:/Users/ann/Songs", R"(C:\Users\ann\Songs)"},
           {R"(C:\\Users\.\ann\Songs)", R"(C:\Users\ann\Songs)"},
           {R"(\\?\C:\Users\ann\Songs)", R"(C:\Users\ann\Songs)"},
           {R"(~\Songs)", R"(C:\Users\ann\Songs)"},
           {"~/Songs", R"(C:\Users\ann\Songs)"},
           // The top of a drive. Windows takes "E:" for the folder there that somebody was in last.
           {"E:", R"(E:\)"},
           {"e:\\", R"(e:\)"},
           {"E:Songs", R"(E:\Songs)"},
           {R"(E:\..)", R"(E:\)"},
           // Another computer.
           {R"(\\studio\music)", R"(\\studio\music\)"},
           {R"(\\studio\music\Songs\)", R"(\\studio\music\Songs)"},
           {"//studio/music/Songs", R"(\\studio\music\Songs)"},
           {R"(\\studio\music\..\..)", R"(\\studio\music\)"},
           {R"(\\?\UNC\studio\music\Songs)", R"(\\studio\music\Songs)"},
           // From the folder that is shown.
           {"Old", R"(D:\Music\Band\Old)"},
           {R"(Old\Bus.rib)", R"(D:\Music\Band\Old\Bus.rib)"},
           {"..", R"(D:\Music)"},
           {R"(\Songs)", R"(D:\Songs)"}},
          place);
    check({{R"(\Songs)", R"(\\studio\music\Songs)"}, {"..", R"(\\studio\music\)"}},
          {.folder = R"(\\studio\music\Band)", .home = {}, .isOnWindows = true});
}

TEST_CASE("typed paths: what can lead to no folder on a drive is empty")
{
    for (const auto isOnWindows : {false, true}) {
        CAPTURE(isOnWindows);
        // The list of drives is no folder in which a name could be.
        check({{"", ""}, {"  \t ", ""}, {"\"\"", ""}, {"Songs", ""}, {"..", ""}},
              {.folder = {}, .home = {}, .isOnWindows = isOnWindows});
    }
    check({{R"(\\studio)", ""}, {R"(\\)", ""}, {R"(\\.\COM1)", ""}, {R"(\\.\pipe\name)", ""}, {R"(\\?\)", ""}},
          {.folder = R"(D:\Music)", .home = {}, .isOnWindows = true});
}
