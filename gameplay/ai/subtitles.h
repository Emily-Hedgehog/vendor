#pragma once
#include <memory>
#include <string>

namespace spirit {
class Subtitles {
public:
    Subtitles();
    ~Subtitles();
    void show(const std::string& utf8);
    void clear();
    void update(double seconds);
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace spirit
