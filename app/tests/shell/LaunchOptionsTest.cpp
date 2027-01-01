#include "app.h"

#include <doctest/doctest.h>

using namespace iconsequence;

TEST_CASE("no options opens the app normally")
{
    const auto options = LaunchOptions::parse({});
    CHECK_FALSE(options.isCheck());
    CHECK(options.error.isEmpty());
}

TEST_CASE("a picture has the size of the page unless told otherwise")
{
    const auto options = LaunchOptions::parse({"--picture=page.png"});
    REQUIRE(options.pictureFile.has_value());
    CHECK(options.pictureFile->getFileName() == "page.png");
    CHECK(options.pictureSize == juce::Point<int>{layout::pageWidth, layout::pageHeight});
    CHECK(options.isCheck());

    CHECK(LaunchOptions::parse({"--picture=a.png", "--size=1920x1200"}).pictureSize == juce::Point<int>{1920, 1200});
}

TEST_CASE("a song file can be given, among options that others add")
{
    CHECK_FALSE(LaunchOptions::parse({}).songFile.has_value());

    const auto options = LaunchOptions::parse({"-NSDocumentRevisionsDebugMode", "\"/Songs/Night bus=1.rib\"", "/b"});
    CHECK(options.error.isEmpty());
    CHECK_FALSE(options.isCheck());
    REQUIRE(options.songFile.has_value());
    CHECK(options.songFile->getFileName() == "Night bus=1.rib");
}

TEST_CASE("a script can ask which build this is, without a window")
{
    const auto options = LaunchOptions::parse({"--build-info=build.txt"});
    REQUIRE(options.buildInfoFile.has_value());
    CHECK(options.buildInfoFile->getFileName() == "build.txt");
    CHECK(options.isCheck());
}

TEST_CASE("options that make no sense are refused")
{
    CHECK(LaunchOptions::parse({"--build-info="}).error.isNotEmpty());
    CHECK(LaunchOptions::parse({"--picture="}).error.isNotEmpty());
    CHECK(LaunchOptions::parse({"--size=big"}).error.isNotEmpty());
    CHECK(LaunchOptions::parse({"--size=0x0"}).error.isNotEmpty());
    CHECK(LaunchOptions::parse({"--mcp-port="}).error.isNotEmpty());
    CHECK(LaunchOptions::parse({"--mcp-port=0"}).error.isNotEmpty());
    CHECK(LaunchOptions::parse({"--mcp-port=70000"}).error.isNotEmpty());
    CHECK(LaunchOptions::parse({"--pictrue=a.png"}).error.isNotEmpty());
}

TEST_CASE("mcp stdio bridge option parses cleanly as a headless mode")
{
    const auto options = LaunchOptions::parse({"--mcp-stdio", "--mcp-port=47192"});
    CHECK(options.error.isEmpty());
    CHECK(options.mcpStdio);
    CHECK(options.isCheck());
    REQUIRE(options.mcpPort.has_value());
    CHECK(*options.mcpPort == 47192);
}
