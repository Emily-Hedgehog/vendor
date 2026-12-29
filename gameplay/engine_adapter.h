#pragma once
#include "ai/monologue.h"
#include "ai/subtitles.h"
#include <gameEngine.h>
#include <utility>

namespace spirit {
// Read only public engine queries. Chapter and priority are owned by gameplay.
class SpiritNarrator {
public:
    explicit SpiritNarrator(std::shared_ptr<LanguageModule> model,
                            std::shared_ptr<SpeechOutput> voice = {})
        : story_(std::move(model), std::move(voice)) {}

    void update(gameEngine& engine, int stage, bool blocked) {
        const Chapter next = chapterForStage(stage);
        if (next != chapter_) {
            chapter_ = next;
            story_.reset(chapter_);
            subtitles_.clear();
            firstFrame_ = true;
        }
        if (blocked) {
            if (!blocked_) {
                subtitles_.clear();
                story_.interrupt();
            }
            blocked_ = true;
            return;
        }
        const double dt = firstFrame_ || blocked_ ? 0.0 : engine.getDeltaTime();
        firstFrame_ = blocked_ = false;
        const auto id = engine.getFocusedObject();
        const Scene scene{id ? classify(*id) : Motif::Quiet, engine.flashlightEnabled()};
        subtitles_.update(dt);
        if (auto line = story_.update(dt, scene)) subtitles_.show(line->text);
    }
private:
    Monologue story_;
    Subtitles subtitles_;
    Chapter chapter_ = Chapter::Memories;
    bool firstFrame_ = true;
    bool blocked_ = false;
};
} // namespace spirit
