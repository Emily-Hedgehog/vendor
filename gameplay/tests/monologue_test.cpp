#include "monologue.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>
using namespace spirit;
using namespace std::chrono_literals;

static void check(bool ok) {
    if (!ok) throw std::runtime_error("Monologue test failed");
}

struct Voice : SpeechOutput {
    std::vector<Line> spoken;
    int stopped = 0;
    void speak(Line line) override { spoken.push_back(std::move(line)); }
    void stop() override { ++stopped; }
};
struct Generator : LanguageModule {
    std::promise<Cue> started;
    std::string result;
    std::shared_future<void> gate;
    std::string generate(const Cue& cue) override {
        started.set_value(cue);
        if (gate.valid()) gate.wait();
        if (result.empty()) throw std::runtime_error("offline");
        return result;
    }
};

static void opening(Monologue& story) {
    check(!story.update(4.9));
    auto first = story.update(.2);
    check(first && first->text == "别来见我。" && !first->generated);
    check(!story.update(8.9));
    auto second = story.update(.2);
    check(second && second->text == "我恨你。");
}
static void sceneTests() {
    check(classify("PROP_Corridor_Photo_3_147") == Motif::Photo);
    check(classify("PROP_Living_Books_Floor_157") == Motif::Books);
    check(classify("PROP_Corridor_Papers_148") == Motif::Papers);
    check(classify("ARCH_Door_Bath_36") == Motif::Door);
    check(classify("BSMT_Prop_Workshop_Toolbox_279") == Motif::Toolbox);
    check(classify("BSMT_Pipes_Main_246") == Motif::Pipes);
    check(classify("ARCH_Frame_Entrance_40") == Motif::Quiet);
    const Scene photo{Motif::Photo, false}, lit{Motif::Quiet, true};
    Monologue story;
    opening(story);
    check(!story.update(.1, photo));
    check(!story.update(.6, photo));
    check(!story.update(.1));  // A glance is not enough.
    check(!story.update(9.2));
    check(!story.update(.1, photo));
    check(!story.update(1.3, photo));
    auto memory = story.update(6.1, photo);
    check(memory && !memory->generated && memory->text != "我恨你。");
    check(!story.update(10, photo));  // Still looking: no second event.
    check(!story.update(.1));
    check(!story.update(.1, photo));
    check(!story.update(1.5, photo));
    check(!story.update(6.5, photo));  // Refocusing during the cooldown.
    story.reset(Chapter::Memories);
    opening(story);
    check(!story.update(.1, lit));
    check(!story.update(.9, lit));
    check(!story.update(7.9, lit));
    check(story.update(.2, lit).has_value());
    check(!story.update(.1));
    check(!story.update(1.0));
    check(story.update(8.1).has_value());

    auto model = std::make_shared<Generator>();
    Monologue focus(model);
    opening(focus);
    check(!focus.update(1, photo));
    check(!focus.update(1.3, photo));
    auto started = model->started.get_future();
    check(started.wait_for(2s) == std::future_status::ready);
    auto cue = started.get();
    check(cue.motif == "旧照片" && !cue.flashlight && cue.recent.size() == 2);
    auto fallback = focus.update(8);
    check(fallback && !fallback->generated && fallback->text == cue.seed);

    Monologue idle;
    std::vector<std::string> recent;
    for (int i = 0; i < 60; ++i) {
        auto next = idle.update(40);
        check(next && std::find(recent.begin(), recent.end(), next->text) == recent.end());
        if (recent.size() == 4) recent.erase(recent.begin());
        recent.push_back(next->text);
    }
}

int main(int argc, char** argv) {
    if (argc > 1) {
        const std::string flag(argv[1]);
        if (flag != "--local" && flag != "--endpoint") return 1;
        auto model = flag == "--local" ? localModel() : configuredModel();
        if (!model) return 2;
        try {
            std::cout << model->generate({Chapter::Memories, "我又梦见那张旧照片。",
                                          {"别来见我。", "我恨你。"}, "旧照片", false}) << std::endl;
            return 0;
        } catch (const std::exception& e) {
            std::cerr << e.what() << std::endl;
            return 3;
        }
    }
    sceneTests();
    check(chapterForStage(0) == Chapter::Memories);
    check(chapterForStage(1) == Chapter::Memories);
    check(chapterForStage(2) == Chapter::OldPhoto);
    check(chapterForStage(3) == Chapter::Sealed);
    {
        Monologue story;
        opening(story);
        story.reset(chapterForStage(2));
        auto photo = story.update(5);
        check(photo && photo->text == "那张照片……我明明藏好了。");
        story.interrupt();
        check(!story.update(4.9));
        auto next = story.update(4.1);
        check(next && next->text != photo->text);
        story.reset(chapterForStage(3));
        auto cellar = story.update(5);
        check(cellar && cellar->chapter == Chapter::Sealed);
    }
    auto voice = std::make_shared<Voice>();
    {
        Monologue story(nullptr, voice);
        opening(story);
        check(voice->spoken.size() == 2 && voice->spoken.back().text == "我恨你。");
        check(story.update(1000).has_value() && !story.update(0));
        check(voice->spoken.size() == 3);
        for (auto chapter : {Chapter::Sealed, Chapter::Rebirth, Chapter::Stairs}) {
            story.reset(chapter);
            check(!story.update(1));
            auto line = story.update(4);
            check(line && line->chapter == chapter && !line->generated);
        }
    }
    check(voice->stopped == 4);
    for (auto output : {"窗外还在下雨。", "玩家：你好", "你是谁？", "<think>", "死亡",
                        "我恨你。", "别来见我。", "test", "屋里\n有人", "", "\xff"}) {
        auto model = std::make_shared<Generator>();
        model->result = output;
        Monologue story(model);
        opening(story);
        check(!story.update(15));
        auto cue = model->started.get_future().get();
        check(cue.recent.size() == 2 && cue.recent[1] == "我恨你。");
        std::this_thread::sleep_for(30ms);
        auto line = story.update(9);
        bool valid = model->result == "窗外还在下雨。";
        check(line && line->generated == valid && line->text == (valid ? model->result : cue.seed));
    }
    std::promise<void> release;
    auto slow = std::make_shared<Generator>();
    slow->gate = release.get_future().share();
    slow->result = "迟到的台词。";
    Monologue story(slow);
    opening(story);
    check(!story.update(15));
    slow->started.get_future().wait();
    auto fallback = story.update(9);
    check(fallback && !fallback->generated);
    story.reset(Chapter::Sealed);
    release.set_value();
    check(story.update(5)->text == "别开那扇门。");
    std::cout << "Scene cues, cooldown, timing, chapter reset, voice output, model and fallback OK\n";
}
