#pragma once

#include <juce_core/juce_core.h>

#include <cstddef>
#include <map>
#include <string>

namespace iconsequence::mcp {

inline constexpr std::size_t maxHttpRequestBytes = 4 * 1024 * 1024;

struct HttpRequest {
    juce::String method;
    juce::String target;
    juce::String version;
    std::map<juce::String, juce::String> headers; // Lowercased header names.
    juce::String body;
};

struct HttpResponse {
    int statusCode = 200;
    juce::String reasonPhrase = "OK";
    std::map<juce::String, juce::String> headers;
    juce::String body;

    juce::String serialize() const;
};

enum class HttpParseStatus { complete, incomplete, invalid, tooLarge };

struct HttpParseResult {
    HttpParseStatus status = HttpParseStatus::incomplete;
    HttpRequest request;
    juce::String error;
};

HttpParseResult parseHttpRequest(const std::string& rawBuffer);
bool isAllowedLocalhostHost(const juce::String& hostHeader);
bool isAllowedLocalhostOrigin(const juce::String& originHeader);

} // namespace iconsequence::mcp
