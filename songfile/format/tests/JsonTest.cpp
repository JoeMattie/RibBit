#include "songfile/format/CleanText.h"
#include "songfile/format/JsonTree.h"
#include "songfile/format/JsonWriter.h"

#include <doctest/doctest.h>

#include <limits>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

/// Reads a text and gives it back without spaces, or says why it cannot.
std::string readBack(std::string_view text)
{
    JsonProblem problem{};
    const auto tree = JsonTree::read(text, problem);
    if (!tree)
        return problem == JsonProblem::notJson ? "not JSON" : "too big";
    return tree->root().compactText(1'000).value_or("longer than asked for");
}

} // namespace

TEST_CASE("JSON is written with one value on each line")
{
    JsonWriter json;
    json.beginObject();
    json.name("numbers");
    json.beginList();
    json.whole(-5);
    json.number(800);
    json.number(0.1);
    json.endList();
    json.name("empty");
    json.beginList();
    json.endList();
    json.name("yes");
    json.flag(true);
    json.name("later");
    json.compact(R"({"a":[1.50,{}],"b":"x, [y]: \" {"})", 1'000);
    json.endObject();
    CHECK(json.deepestLevel() == 4);
    // Microsoft's compiler cannot take such a text inside CHECK.
    const std::string expected = R"({
  "numbers": [
    -5,
    800.0,
    0.1
  ],
  "empty": [],
  "yes": true,
  "later": {
    "a": [
      1.50,
      {}
    ],
    "b": "x, [y]: \" {"
  }
}
)";
    CHECK(std::move(json).take() == expected);
}

TEST_CASE("special characters in a text are escaped, and others are left alone")
{
    std::string json;
    appendQuoted(json, std::string("\"\\/\b\f\n\r\t\x01\x1f\x7f é🎵") + '\0');
    const std::string escaped = R"("\"\\/\b\f\n\r\t\u0001\u001f)" "\x7f é🎵" R"(\u0000")";
    CHECK(json == escaped);
    CHECK(readBack(json) == json);
}

TEST_CASE("JSON that we only pass on keeps its numbers and its order")
{
    CHECK(readBack(R"( { "b" : 1.10 , "a" : [ 1E5, -0, 123456789012345678901234567890, 1e999 ] , "b" : null } )") ==
          R"({"b":1.10,"a":[1E5,-0,123456789012345678901234567890,1e999],"b":null})");
    CHECK(withoutSpaces("[ 1, \"a b\\\" c\" ,\n{ } ]") == "[1,\"a b\\\" c\",{}]");
}

TEST_CASE("a value that is longer than asked for is given up")
{
    const std::string text = R"({"a":["é\n",true,null,1.50],"b":{}})";
    JsonProblem problem{};
    const auto tree = JsonTree::read(text, problem);
    REQUIRE(tree);
    CHECK(tree->root().compactText(text.size()) == text);
    for (std::size_t most = 0; most < text.size(); ++most)
        CHECK_FALSE(tree->root().compactText(most));

    JsonWriter json;
    std::string zeros = "[0";
    for (int count = 0; count < 10'000; ++count)
        zeros += ",0";
    json.compact(zeros + "]", 500);
    CHECK(json.size() > 500);
    CHECK(json.size() < 520);
}

TEST_CASE("only one whole value can stand in a file")
{
    for (const char* text : {"0", "-1.5e3", "\"a\"", "[]", "{\"a\":[1,{}]}", "null"})
        CHECK(isOneJsonValue(text));
    CHECK(isOneJsonValue(std::string(100, '[') + std::string(100, ']')));
    for (const char* text : {"", "[", "]", "1,2", "1 2", "[1]]", "{\"a\":}", "\"a", "nul", "\"\xff\"", "\xef\xbb\xbf" "1"}) {
        CAPTURE(std::string(text));
        CHECK_FALSE(isOneJsonValue(text));
    }
}

TEST_CASE("a number that is too large for the computer becomes the largest there is")
{
    JsonProblem problem{};
    const auto tree = JsonTree::read("[1e999,-1e999,1e-999,123456789012345678901234567890]", problem);
    REQUIRE(tree);
    std::vector<double> numbers;
    for (const JsonMember& member : tree->root().members())
        numbers.push_back(member.value.number().value());
    CHECK(numbers == std::vector{std::numeric_limits<double>::max(), -std::numeric_limits<double>::max(), 0.0,
                                 123456789012345678901234567890.0});
}

TEST_CASE("a text that is not JSON is refused")
{
    for (const char* text : {"", " ", "{", "[1,]", "{\"a\":1,}", "[1] 2", "nul", "NaN", "Infinity", "01", "+1", "1.", "'a'",
                             "// a\n1", "\"a", "\"\\x\"", "\"\\ud800\"", "\"\n\"", "\"\xff\"", "\"\xed\xa0\x80\"",
                             "\"\xc0\xaf\"", "\xff\xfe[\0", "{1:2}", "[1 2]"}) {
        CAPTURE(std::string(text));
        CHECK(readBack(text) == "not JSON");
    }
    CHECK(readBack(std::string_view("[1]\0\0", 5)) == "not JSON");
    CHECK(readBack(std::string_view("\xff\xfe[\0]\0", 6)) == "not JSON");
    CHECK(readBack("\xef\xbb\xbf[1]") == "[1]");
}

TEST_CASE("a text is cut between characters, and only bytes that are not UTF-8 are replaced")
{
    CHECK(firstCharacters("aé🎵b", 0) == "");
    CHECK(firstCharacters("aé🎵b", 2) == "aé");
    CHECK(firstCharacters("aé🎵b", 3) == "aé🎵");
    CHECK(firstCharacters("aé🎵b", 9) == "aé🎵b");
    CHECK(validText("aé€🎵\x7f\xef\xbf\xbf") == "aé€🎵\x7f\xef\xbf\xbf");
    CHECK(validText("\xc1\x81") == "\xef\xbf\xbd\xef\xbf\xbd");             // longer than it needs to be
    CHECK(validText("\xf4\x90\x80\x80").size() == 12);                      // above the last character there is
    CHECK(validText("\xe2\x82" "a") == "\xef\xbf\xbd\xef\xbf\xbd" "a"); // cut short
}
