#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>
#include <cstdlib>
#include <stdexcept>
#include <utility>
#include "backend.h"
#include "monologue.h"

namespace spirit {
namespace http {
namespace {
using Handle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;
Handle checked(HINTERNET handle) {
    if (!handle) throw std::runtime_error("Language service unavailable");
    return Handle(handle, &WinHttpCloseHandle);
}
} // namespace

std::string post(const Endpoint& endpoint, std::string body) {
    auto session = checked(WinHttpOpen(L"VendorSpirit/2", WINHTTP_ACCESS_TYPE_NO_PROXY,
                                       nullptr, nullptr, 0));
    if (!WinHttpSetTimeouts(session.get(), 1200, 1600, 2000, endpoint.receiveTimeoutMs))
        throw std::runtime_error("Cannot set request timeout");
    auto connection = checked(WinHttpConnect(session.get(), endpoint.host.c_str(), endpoint.port, 0));
    auto req = checked(WinHttpOpenRequest(connection.get(), L"POST", endpoint.path.c_str(),
                                         nullptr, nullptr, nullptr, endpoint.secure ? WINHTTP_FLAG_SECURE : 0));
    DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    DWORD login = WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH;
    auto length = static_cast<DWORD>(body.size());
    if (!WinHttpSetOption(req.get(), WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof(redirects)) ||
        !WinHttpSetOption(req.get(), WINHTTP_OPTION_AUTOLOGON_POLICY, &login, sizeof(login)) ||
        !WinHttpSendRequest(req.get(), L"Content-Type: application/json; charset=utf-8\r\n",
                            -1L, body.data(), length, length, 0) ||
        !WinHttpReceiveResponse(req.get(), nullptr))
        throw std::runtime_error("Cannot request a line");

    DWORD status = 0, size = sizeof(status);
    if (!WinHttpQueryHeaders(req.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             nullptr, &status, &size, nullptr) || status != 200)
        throw std::runtime_error("Language service returned an error");
    std::string result;
    char buffer[4096];
    for (;;) {
        DWORD n = 0;
        if (!WinHttpReadData(req.get(), buffer, sizeof(buffer), &n) || result.size() + n > 65536)
            throw std::runtime_error("Invalid language service response");
        if (!n) return result;
        result.append(buffer, n);
    }
}
} // namespace http

namespace {
// The team backend owns provider credentials. Never bundle model keys in the game.
class Cloud final : public LanguageModule {
    http::Endpoint endpoint_;
public:
    explicit Cloud(http::Endpoint endpoint) : endpoint_(std::move(endpoint)) {}
    std::string generate(const Cue& cue) override {
        static constexpr const char* chapters[] = {"memories", "sealed", "rebirth", "stairs", "old_photo"};
        rapidjson::StringBuffer buffer;
        rapidjson::Writer<rapidjson::StringBuffer> out(buffer);
        out.StartObject();
        out.Key("chapter"); out.String(chapters[static_cast<unsigned>(cue.chapter)]);
        out.Key("motif"); out.String(cue.motif.c_str());
        out.Key("flashlight"); out.Bool(cue.flashlight);
        out.Key("seed"); out.String(cue.seed.c_str());
        out.Key("recent"); out.StartArray();
        for (const auto& line : cue.recent) out.String(line.c_str());
        out.EndArray();
        out.EndObject();

        auto response = http::post(endpoint_, {buffer.GetString(), buffer.GetSize()});
        rapidjson::Document doc;
        doc.Parse<rapidjson::kParseValidateEncodingFlag>(response.data(), response.size());
        if (doc.HasParseError() || !doc.IsObject() || !doc.HasMember("text") || !doc["text"].IsString())
            throw std::runtime_error("Expected a single text field");
        return {doc["text"].GetString(), doc["text"].GetStringLength()};
    }
};
} // namespace

std::shared_ptr<LanguageModule> configuredModel() {
    if (std::getenv("VENDOR_AI_OFFLINE")) return {};
    const auto url = _wgetenv(L"VENDOR_AI_ENDPOINT");
    if (!url || !*url) return localModel();
    // HTTPS only, except the loopback test server. Reject URL credentials and query strings.
    if (std::wcspbrk(url, L"@?#\\ \t\r\n")) return {};
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = parts.dwUrlPathLength = DWORD(-1);
    if (!WinHttpCrackUrl(url, 0, 0, &parts) || !parts.dwHostNameLength || !parts.dwUrlPathLength)
        return {};
    std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    const bool secure = parts.nScheme == INTERNET_SCHEME_HTTPS;
    if (!secure && !(host == L"127.0.0.1" && parts.nScheme == INTERNET_SCHEME_HTTP)) return {};
    return std::make_shared<Cloud>(http::Endpoint{host, {parts.lpszUrlPath, parts.dwUrlPathLength},
                                                   parts.nPort, secure});
}
} // namespace spirit
