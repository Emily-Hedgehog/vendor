#pragma once
#include "scene.h"
#include <array>
#include <cstdint>
#include <random>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace spirit {
enum class Chapter { Memories, Sealed, Rebirth, Stairs, OldPhoto };

// Stage 0 is the entrance. The old photo starts stage 2, the lower landing stage 3.
constexpr Chapter chapterForStage(int stage) {
    return stage == 3 ? Chapter::Sealed : stage == 2 ? Chapter::OldPhoto : Chapter::Memories;
}

struct Cue {
    Chapter chapter;
    std::string seed;                 // Scripted thought, never player input.
    std::vector<std::string> recent;  // Only the spirit's own lines.
    std::string motif = "静默";
    bool flashlight = false;
};

// Text generation plug-in. Runs off the game thread with no engine access.
struct LanguageModule {
    virtual ~LanguageModule() = default;
    virtual std::string generate(const Cue& cue) = 0;
};
std::shared_ptr<LanguageModule> localModel(std::string model = "qwen3:8b");

// Offline flag takes priority. Without an explicit URL, only localhost is used.
std::shared_ptr<LanguageModule> configuredModel();

struct Line {
    Chapter chapter;
    std::string text; // UTF-8
    bool generated;
};

// Optional voice/TTS plug-in. Queue a copy for playback and return immediately.
// stop() must cancel both playback and queued audio from the previous scene.
struct SpeechOutput {
    virtual ~SpeechOutput() = default;
    virtual void speak(Line line) = 0;
    virtual void stop() = 0;
};

class Monologue {
public:
    explicit Monologue(std::shared_ptr<LanguageModule> language = {},
                       std::shared_ptr<SpeechOutput> voice = {});
    ~Monologue();
    void reset(Chapter chapter);
    void interrupt();
    std::optional<Line> update(double elapsedSeconds, Scene scene = {});
private:
    void observe(double seconds, Scene scene);
    Cue choose(Scene scene);
    void prepare(const Cue& cue);
    std::shared_ptr<LanguageModule> language_;
    std::shared_ptr<SpeechOutput> voice_;
    Chapter chapter_ = Chapter::Memories;
    std::vector<std::string> recent_;
    std::uint64_t index_ = 0;
    std::minstd_rand random_;
    std::optional<Scene> previous_;
    double focusTime_ = 0;
    double sinceLine_ = 0;
    double lightTime_ = 0;
    bool lightChanged_ = false;
    bool noticed_ = false;
    std::array<double, static_cast<unsigned>(Motif::Dark) + 1> cooldowns_{};
    Motif pending_ = Motif::Quiet;
    std::optional<Cue> cue_;
    double remaining_ = 5.0;
    std::future<std::string> work_;
    bool prepared_ = false;
};
} // namespace spirit
