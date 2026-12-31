#pragma once
#include <memory>
#include <string>

namespace story {
struct ReturnToMenu {};
class Host {
    struct Window;
    std::unique_ptr<Window> win;
public:
    explicit Host(bool test);
    ~Host();
    bool waitForPlay();
    const std::string& checkpoint() const;
    bool paused() const;
    bool leaving() const;
    void publish(const std::string& event, const std::string& progress);
    bool passed() const;
    bool awaitingPlaybackTest() const;
};
}
