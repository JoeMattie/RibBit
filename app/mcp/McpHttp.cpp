#include "McpHttp.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace iconsequence::mcp {

namespace http_detail {

bool isValidPortText(const juce::String& text)
{
    if (text.isEmpty() || text.length() > 5 || !text.containsOnly("0123456789"))
        return false;
    const int port = text.getIntValue();
    return port >= 1 && port <= 65535;
}

bool isLoopbackHostPort(const juce::String& raw)
{
    const auto trimmed = raw.trim().toLowerCase();
    if (trimmed.isEmpty())
        return false;
    const int colon = trimmed.indexOfChar(':');
    const auto host = colon >= 0 ? trimmed.substring(0, colon) : trimmed;
    if (host != "127.0.0.1" && host != "localhost")
        return false;
    if (colon < 0)
        return true;
    return isValidPortText(trimmed.substring(colon + 1));
}

bool parseNonNegativeSize(const juce::String& text, std::size_t& out)
{
    const auto trimmed = text.trim();
    if (trimmed.isEmpty() || !trimmed.containsOnly("0123456789"))
        return false;
    std::size_t value = 0;
    for (int i = 0; i < trimmed.length(); ++i) {
        const auto digit = static_cast<std::size_t>(trimmed[i] - '0');
        if (value > (maxHttpRequestBytes - digit) / 10)
            return false;
        value = value * 10 + digit;
    }
    out = value;
    return true;
}

HttpParseStatus decodeChunkedBody(const std::string& raw, std::size_t bodyStart, std::string& decoded,
                                  juce::String& error)
{
    std::size_t pos = bodyStart;
    decoded.clear();
    for (;;) {
        const auto lineEnd = raw.find("\r\n", pos);
        if (lineEnd == std::string::npos)
            return HttpParseStatus::incomplete;

        std::string sizeToken = raw.substr(pos, lineEnd - pos);
        if (const auto semi = sizeToken.find(';'); semi != std::string::npos)
            sizeToken.resize(semi);
        while (!sizeToken.empty() && std::isspace(static_cast<unsigned char>(sizeToken.back())))
            sizeToken.pop_back();
        if (sizeToken.empty()) {
            error = "Invalid chunk size";
            return HttpParseStatus::invalid;
        }

        std::size_t chunkSize = 0;
        for (const char ch : sizeToken) {
            int digit = -1;
            if (ch >= '0' && ch <= '9')
                digit = ch - '0';
            else if (ch >= 'a' && ch <= 'f')
                digit = 10 + (ch - 'a');
            else if (ch >= 'A' && ch <= 'F')
                digit = 10 + (ch - 'A');
            else {
                error = "Invalid hexadecimal chunk size";
                return HttpParseStatus::invalid;
            }
            if (chunkSize > (maxHttpRequestBytes - static_cast<std::size_t>(digit)) / 16)
                return HttpParseStatus::tooLarge;
            chunkSize = chunkSize * 16 + static_cast<std::size_t>(digit);
        }

        pos = lineEnd + 2;
        if (chunkSize == 0) {
            if (raw.size() < pos + 2)
                return HttpParseStatus::incomplete;
            if (raw.compare(pos, 2, "\r\n") == 0)
                return HttpParseStatus::complete;
            const auto trailerEnd = raw.find("\r\n\r\n", pos);
            if (trailerEnd == std::string::npos)
                return HttpParseStatus::incomplete;
            return HttpParseStatus::complete;
        }

        if (decoded.size() + chunkSize > maxHttpRequestBytes)
            return HttpParseStatus::tooLarge;
        if (raw.size() < pos + chunkSize + 2)
            return HttpParseStatus::incomplete;
        if (raw.compare(pos + chunkSize, 2, "\r\n") != 0) {
            error = "Malformed chunk terminator";
            return HttpParseStatus::invalid;
        }
        decoded.append(raw, pos, chunkSize);
        pos += chunkSize + 2;
    }
}

} // namespace http_detail

juce::String HttpResponse::serialize() const
{
    const auto utf8Body = body.toStdString();
    juce::String out;
    out << "HTTP/1.1 " << statusCode << " " << reasonPhrase << "\r\n";
    for (const auto& [name, value] : headers)
        out << name << ": " << value << "\r\n";
    out << "Content-Length: " << static_cast<juce::int64>(utf8Body.size()) << "\r\n";
    out << "Connection: close\r\n";
    out << "\r\n";
    out << body;
    return out;
}

HttpParseResult parseHttpRequest(const std::string& rawBuffer)
{
    if (rawBuffer.size() > maxHttpRequestBytes)
        return {.status = HttpParseStatus::tooLarge, .error = "HTTP request exceeds size limit"};

    const auto headerEnd = rawBuffer.find("\r\n\r\n");
    if (headerEnd == std::string::npos)
        return {.status = HttpParseStatus::incomplete};

    HttpRequest request;
    const auto headerText = juce::String::fromUTF8(rawBuffer.data(), static_cast<int>(headerEnd));
    const auto lines = juce::StringArray::fromLines(headerText);
    if (lines.isEmpty())
        return {.status = HttpParseStatus::invalid, .error = "Empty HTTP request"};

    const auto requestLine = juce::StringArray::fromTokens(lines[0].trim(), " ", "");
    if (requestLine.size() != 3 || !requestLine[2].startsWith("HTTP/1."))
        return {.status = HttpParseStatus::invalid, .error = "Malformed HTTP request line"};

    request.method = requestLine[0].toUpperCase();
    request.target = requestLine[1];
    request.version = requestLine[2];

    for (int i = 1; i < lines.size(); ++i) {
        const auto& line = lines[i];
        if (line.isEmpty())
            continue;
        const int colon = line.indexOfChar(':');
        if (colon <= 0)
            return {.status = HttpParseStatus::invalid, .error = "Malformed HTTP header"};
        const auto name = line.substring(0, colon).trim().toLowerCase();
        const auto value = line.substring(colon + 1).trim();
        request.headers[name] = value;
    }

    const std::size_t bodyStart = headerEnd + 4;
    if (const auto te = request.headers.find("transfer-encoding");
        te != request.headers.end() && te->second.toLowerCase().contains("chunked")) {
        std::string decoded;
        juce::String err;
        const auto status = http_detail::decodeChunkedBody(rawBuffer, bodyStart, decoded, err);
        if (status != HttpParseStatus::complete)
            return {.status = status, .error = err};
        request.body = juce::String::fromUTF8(decoded.data(), static_cast<int>(decoded.size()));
        return {.status = HttpParseStatus::complete, .request = std::move(request)};
    }

    std::size_t contentLength = 0;
    if (const auto cl = request.headers.find("content-length"); cl != request.headers.end()) {
        if (!http_detail::parseNonNegativeSize(cl->second, contentLength))
            return {.status = HttpParseStatus::invalid, .error = "Invalid Content-Length header"};
    }
    if (contentLength > maxHttpRequestBytes)
        return {.status = HttpParseStatus::tooLarge, .error = "HTTP body exceeds size limit"};
    if (rawBuffer.size() < bodyStart + contentLength)
        return {.status = HttpParseStatus::incomplete};

    request.body = juce::String::fromUTF8(rawBuffer.data() + bodyStart, static_cast<int>(contentLength));
    return {.status = HttpParseStatus::complete, .request = std::move(request)};
}

bool isAllowedLocalhostHost(const juce::String& hostHeader)
{
    return http_detail::isLoopbackHostPort(hostHeader);
}

bool isAllowedLocalhostOrigin(const juce::String& originHeader)
{
    const auto trimmed = originHeader.trim();
    if (trimmed.isEmpty())
        return true;
    const auto lower = trimmed.toLowerCase();
    if (!lower.startsWith("http://"))
        return false;
    return http_detail::isLoopbackHostPort(lower.substring(7));
}

} // namespace iconsequence::mcp
