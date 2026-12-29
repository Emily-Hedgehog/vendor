#include "monologue.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>
#include <utility>
#include <rapidjson/encodings.h>
#include <rapidjson/memorystream.h>

namespace spirit {
namespace {
// Each chapter keeps its two opening beats. Later thoughts follow the scene.
struct Memories {
    const char* topic;
    const char* lines[6];
};
constexpr Memories chapters[] = {
    {"童年的老宅", {"别来见我。", "我恨你。", "明明是我先躲起来的。", "那天的雨，一直下到屋里。",
                "我数到一百了。还是没人来。", "十年了，窗台上还有我的指印。"}},
    {"封住的地下室", {"别开那扇门。", "我恨你。那一晚，我一直醒着。", "又是那股潮味。", "锁响了三下。我记得。",
                    "连脚步声也学会撒谎了。", "我把那句话咽回去了。"}},
    {"重复的房间", {"又回到这里了。", "明明已经结束了。", "这一次，我没碰那扇门。", "钟又慢了一分钟。",
                  "我不想再从头来过。", "每一次醒来，窗外都一样。"}},
    {"楼梯上的低语", {"别来找我。", "我不想再听见脚步声了。", "还差一级。总是差一级。", "木板底下，好安静。",
                    "那句承诺，我早该忘了。", "天亮以前，我哪儿也不去。"}},
    {"走廊里的旧照", {"那张照片……我明明藏好了。", "我恨你记得那天，却忘了我。", "背面的日期，是我写的。",
                      "那天的衣领扎得我好疼。", "相纸的边，已经磨白了。", "我一直站在画面外面。"}}
};

const Memories& memories(Motif motif, Chapter chapter) {
    static constexpr Memories photos{"旧照片", {
        "照片上，我的手还牵着你。", "那张照片……我明明撕过了。", "相框背后，还有我写的日期。",
        "那天我没笑。是你让我笑的。", "照片里空出来的地方，原来是我。", "我只留了那张拍糊的。"}};
    static constexpr Memories books{"散落的旧书", {
        "我还记得那页折角。", "书翻到一半，就没人念了。", "我把名字写在了每一本书里。",
        "那一页，我等了十年也没听完。", "书脊上还有我的牙印。", "最后一页，还是空的。"}};
    static constexpr Memories papers{"散落的纸张", {
        "那封信，我没敢寄。", "纸上那一块，是被眼泪泡皱的。", "我的名字，被划掉了。",
        "摊开又折起，纸都快断了。", "我练了好多遍，才写好那两个字。", "那一行字，怎么擦都擦不掉。"}};
    static constexpr Memories door{"房门", {
        "那次关门的声音，我一直记得。", "门缝里的光，一点一点没了。", "我在门后站了一整夜。",
        "那时候，我还够不到门把手。", "我恨那声落锁的轻响。", "门外的人，连头都没回。"}};
    static constexpr Memories toolbox{"旧工具箱", {
        "箱子合上的声音，比雷还响。", "那把小锤子，最后还是丢了。", "我讨厌铁锈的味道。",
        "那天，扳手掉在了地上。", "箱盖里，还刻着两道杠。", "我没敢再碰那个箱子。"}};
    static constexpr Memories pipes{"地下室的管道", {
        "管子里又传来了敲击声。", "水滴落下来，正好三声。", "我一直以为那是雨。",
        "锈水的味道，洗不掉。", "夜里，墙里的管道会响。", "我把耳朵贴在铁管上，等了很久。"}};
    static constexpr Memories light{"手电的光", {
        "别照我。", "那束光，还是那么刺眼。", "我又看见自己的影子了。",
        "光一亮，我就藏不住了。", "那一瞬间，我以为天亮了。", "光里全是灰。"}};
    static constexpr Memories dark{"手电熄灭", {
        "黑下来，就没人看得见我了。", "灯灭了。我还在。", "原来黑夜也有声音。",
        "我还是怕黑。", "黑暗里，我又开始数数了。", "上一次，也是这样突然暗下来的。"}};
    switch (motif) {
    case Motif::Photo: return photos;
    case Motif::Books: return books;
    case Motif::Papers: return papers;
    case Motif::Door: return door;
    case Motif::Toolbox: return toolbox;
    case Motif::Pipes: return pipes;
    case Motif::Light: return light;
    case Motif::Dark: return dark;
    default: return chapters[static_cast<unsigned>(chapter)];
    }
}

bool suitable(const std::string& s, Chapter chapter) {
    if (s.empty() || s.size() > 120) return false;
    rapidjson::MemoryStream stream(s.data(), s.size());
    unsigned count = 0;
    bool chinese = false;
    while (stream.Tell() < s.size()) {
        unsigned cp = 0;
        if (!rapidjson::UTF8<>::Decode(stream, &cp) || cp < 32 ||
            cp == 0x2028 || cp == 0x2029 || ++count > 30) return false;
        if (cp >= 0x4e00 && cp <= 0x9fff) chinese = true;
    }
    if (!chinese) return false;
    for (auto token : {"?", "？", "：", ":", "<", ">", "[", "]", "（", "）", "*",
                       "玩家", "助手", "回答", "提问", "请问", "你好", "作为AI", "旁白"})
        if (s.find(token) != std::string::npos) return false;
    if (chapter == Chapter::Memories || chapter == Chapter::OldPhoto)
        for (auto term : {"凶手","杀","死亡","死者","害死","血泊","谋害","灵魂","回魂","地狱","天堂","真凶","重生","结局"})
            if (s.find(term) != std::string::npos) return false;
    return true;
}
} // namespace

Monologue::Monologue(std::shared_ptr<LanguageModule> language, std::shared_ptr<SpeechOutput> voice)
    : language_(std::move(language)), voice_(std::move(voice)),
      random_(static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count())) {}

Monologue::~Monologue() {
    if (voice_) voice_->stop();
}

void Monologue::reset(Chapter chapter) {
    interrupt();
    chapter_ = chapter;
    index_ = 0;
    remaining_ = 5.0;
    recent_.clear();
    cooldowns_.fill(0);
}

void Monologue::interrupt() {
    if (voice_) voice_->stop();
    // Drop interrupted cues but keep recent lines and cooldowns across a retry.
    remaining_ = std::max(remaining_, 5.0);
    previous_.reset();
    cue_.reset();
    pending_ = Motif::Quiet;
    focusTime_ = sinceLine_ = lightTime_ = 0;
    noticed_ = lightChanged_ = false;
    // Keep an old job until it finishes, but never consume it for a new cue.
    prepared_ = false;
}

void Monologue::observe(double seconds, Scene scene) {
    sinceLine_ += seconds;
    for (auto& delay : cooldowns_) delay = std::max(0., delay - seconds);
    if (!previous_ || previous_->focus != scene.focus) {
        focusTime_ = 0;
        noticed_ = false;
    } else {
        focusTime_ += seconds;
    }
    if (previous_ && previous_->flashlight != scene.flashlight) {
        lightChanged_ = true;
        lightTime_ = 0;
    } else {
        lightTime_ += seconds;
    }
    previous_ = scene;
    if (index_ < 2) return;

    // Notice only a sustained change. Once a memory is selected, let it play
    // even if the camera moves. Looking back cannot queue a burst of lines.
    Motif event = Motif::Quiet;
    if (!noticed_ && scene.focus != Motif::Quiet && focusTime_ >= 1.25) {
        event = scene.focus;
        noticed_ = true;
        lightChanged_ = false;
    } else if (lightChanged_ && lightTime_ >= .8) {
        event = scene.flashlight ? Motif::Light : Motif::Dark;
        lightChanged_ = false;
    }
    if (event == Motif::Quiet || pending_ != Motif::Quiet ||
        cooldowns_[static_cast<unsigned>(event)] > 0) return;
    pending_ = event;
    // Discard a generic line prefetched before this specific memory.
    cue_.reset();
    prepared_ = false;
    remaining_ = std::max(9.0 - sinceLine_, std::uniform_real_distribution<double>(4., 6.)(random_));
}

Cue Monologue::choose(Scene scene) {
    const auto& bank = memories(pending_, chapter_);
    if (index_ < 2) return {chapter_, bank.lines[index_], recent_, bank.topic, scene.flashlight};
    std::vector<const char*> options;
    for (auto line : bank.lines) {
        if (std::find(recent_.begin(), recent_.end(), line) == recent_.end())
            options.push_back(line);
    }
    // The bank contains six unique lines and the history holds at most four.
    auto selected = std::uniform_int_distribution<std::size_t>(0, options.size() - 1)(random_);
    return {chapter_, options[selected], recent_, bank.topic, scene.flashlight};
}

void Monologue::prepare(const Cue& cue) {
    if (!language_ || prepared_ || index_ < 2) return;
    using namespace std::chrono_literals;
    if (work_.valid() && work_.wait_for(0ms) != std::future_status::ready) return;
    prepared_ = true;
    try {
        std::packaged_task<std::string()> job(
            [module = language_, cue] {
                return module->generate(cue);
            });
        work_ = job.get_future();
        std::thread(std::move(job)).detach();
    } catch (...) {
        work_ = {};
    }
}

std::optional<Line> Monologue::update(double elapsedSeconds, Scene scene) {
    using namespace std::chrono_literals;
    if (!std::isfinite(elapsedSeconds) || elapsedSeconds < 0) return {};
    remaining_ -= elapsedSeconds;
    observe(elapsedSeconds, scene);
    if (remaining_ > 0) {
        if (remaining_ <= 10.0 && language_ && !prepared_ && index_ >= 2) {
            if (!cue_) cue_ = choose(scene);
            prepare(*cue_);
        }
        return {};
    }
    // No waiting, no late lines and no burst after a long frame.
    if (!cue_) cue_ = choose(scene);
    std::string text = cue_->seed;
    bool generated = false;
    if (prepared_ && work_.valid() && work_.wait_for(0ms) == std::future_status::ready) {
        try {
            auto s = work_.get();
            auto start = s.find_first_not_of(" \t\r\n");
            if (start != std::string::npos) {
                s = s.substr(start, s.find_last_not_of(" \t\r\n") - start + 1);
                if (suitable(s, chapter_) &&
                    std::find(recent_.begin(), recent_.end(), s) == recent_.end()) {
                    text = std::move(s);
                    generated = true;
                }
            }
        } catch (...) { /* Keep the authored line for this memory. */ }
    }
    prepared_ = false;
    cue_.reset();
    if (pending_ != Motif::Quiet) cooldowns_[static_cast<unsigned>(pending_)] = 45;
    pending_ = Motif::Quiet;
    if (recent_.size() == 4) recent_.erase(recent_.begin());
    recent_.push_back(text);
    sinceLine_ = 0;
    remaining_ = index_ == 0 ? 9.0 : index_ == 1 ? 24.0 :
                 std::uniform_real_distribution<double>(21., 35.)(random_);
    ++index_;
    Line line{chapter_, std::move(text), generated};
    if (voice_) voice_->speak(line);
    return line;
}
} // namespace spirit
