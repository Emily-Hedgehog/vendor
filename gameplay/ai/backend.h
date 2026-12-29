#pragma once
#include <string>

namespace spirit::http {
struct Endpoint {
    std::wstring host, path;
    unsigned short port;
    bool secure;
    int receiveTimeoutMs = 5500;
};
std::string post(const Endpoint& endpoint, std::string body);
} // namespace spirit::http
