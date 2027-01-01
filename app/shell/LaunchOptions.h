#pragma once

namespace iconsequence {

// What the command line asked for. With no options the app simply opens.
struct LaunchOptions {
    // --picture=<file.png>: draw the page into an image and exit. No window opens.
    std::optional<juce::File> pictureFile;
    // --size=<width>x<height>: size of that picture. The page is scaled to fit.
    juce::Point<int> pictureSize{layout::pageWidth, layout::pageHeight};
    // --open-and-close: open the real window, wait until it has drawn, then quit.
    bool openAndClose = false;

    // --build-info=<file>: write the version and commit into a file and exit. No window opens.
    std::optional<juce::File> buildInfoFile;

    // --mcp-stdio: run a lightweight stdio JSON-RPC bridge to the local RibBit MCP HTTP server (127.0.0.1).
    bool mcpStdio = false;
    // --mcp-port=<port>: optional localhost port override for --mcp-stdio.
    std::optional<int> mcpPort;

    // A song to open, which is how Windows starts the app when a person opens a song file.
    std::optional<juce::File> songFile;

    // Set when an option makes no sense. The app reports it and exits with an error.
    juce::String error;

    bool isCheck() const { return pictureFile || openAndClose || buildInfoFile || mcpStdio; }

    static LaunchOptions parse(const juce::StringArray& arguments);
};

} // namespace iconsequence
