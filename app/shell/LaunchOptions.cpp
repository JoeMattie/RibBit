namespace iconsequence {

namespace {
constexpr int smallestPicture = 100;
constexpr int largestPicture = 8192;

std::optional<juce::Point<int>> parseSize(const juce::String& text)
{
    const auto width = text.upToFirstOccurrenceOf("x", false, true).getIntValue();
    const auto height = text.fromFirstOccurrenceOf("x", false, true).getIntValue();
    const juce::Range<int> allowed{smallestPicture, largestPicture + 1};

    if (!allowed.contains(width) || !allowed.contains(height))
        return std::nullopt;

    return juce::Point<int>{width, height};
}
} // namespace

LaunchOptions LaunchOptions::parse(const juce::StringArray& arguments)
{
    LaunchOptions options;

    for (const auto& argument : arguments) {
        const auto name = argument.upToFirstOccurrenceOf("=", false, false);
        const auto value = argument.fromFirstOccurrenceOf("=", false, false).unquoted();
        const auto file = juce::File::getCurrentWorkingDirectory().getChildFile(value);

        if (name == "--open-and-close") {
            options.openAndClose = true;
        } else if (name == "--picture") {
            if (value.isEmpty())
                options.error = "--picture needs a file, for example --picture=page.png";
            else
                options.pictureFile = file;
        } else if (name == "--build-info") {
            if (value.isEmpty())
                options.error = "--build-info needs a file, for example --build-info=build.txt";
            else
                options.buildInfoFile = file;
        } else if (name == "--size") {
            if (const auto size = parseSize(value))
                options.pictureSize = *size;
            else
                options.error = "--size needs a width and height, for example --size=1280x800";
        } else if (name == "--mcp-stdio") {
            options.mcpStdio = true;
        } else if (name == "--mcp-port") {
            const int port = value.getIntValue();
            if (value.isEmpty() || !value.containsOnly("0123456789") || port < 1 || port > 65535)
                options.error = "--mcp-port needs a port number between 1 and 65535";
            else
                options.mcpPort = port;
        } else if (name.startsWith("--")) {
            options.error = "Unknown option " + name;
        } else if (!name.startsWith("-") && !options.songFile) { // macOS adds options of its own with one dash.
            options.songFile = juce::File::getCurrentWorkingDirectory().getChildFile(argument.unquoted());
        }
    }

    return options;
}

} // namespace iconsequence
