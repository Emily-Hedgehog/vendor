#include <gtest/gtest.h>
#include "qa_support.h"
#include "monologue.h"
#include <chrono>
#include <cstdlib>
#include <future>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace spirit;
using namespace std::chrono_literals;

namespace {

class EnvironmentVariable {
public:
    explicit EnvironmentVariable(const wchar_t* name) : name_(name)
    {
        const wchar_t* value = _wgetenv(name_);
        present_ = value != nullptr;
        if (present_) {
            old_ = value;
        }
    }

    ~EnvironmentVariable()
    {
        _wputenv_s(name_, present_ ? old_.c_str() : L"");
    }

    void set(const wchar_t* value) { EXPECT_EQ(_wputenv_s(name_, value), 0); }
    void clear() { EXPECT_EQ(_wputenv_s(name_, L""), 0); }

private:
    const wchar_t* name_;
    bool present_ = false;
    std::wstring old_;
};

void opening(Monologue& story)
{
    EXPECT_FALSE(story.update(4.9).has_value());
    auto first = story.update(0.2);
    ASSERT_TRUE(first.has_value());
    EXPECT_FALSE(first->generated);
    EXPECT_FALSE(story.update(8.9).has_value());
    auto second = story.update(0.2);
    ASSERT_TRUE(second.has_value());
    EXPECT_FALSE(second->generated);
}

struct Generator : LanguageModule {
    std::promise<Cue> started;
    std::string result;
    bool fail = false;
    std::shared_future<void> gate;

    std::string generate(const Cue& cue) override
    {
        started.set_value(cue);
        if (gate.valid()) {
            gate.wait();
        }
        if (fail) {
            throw std::runtime_error("language service offline");
        }
        return result;
    }
};

struct GeneratedRun {
    std::shared_ptr<Generator> model = std::make_shared<Generator>();
    Monologue story{model};
    Cue cue;
    std::future<Cue> started;

    GeneratedRun() { opening(story); }

    void start(double elapsed = 15.0)
    {
        EXPECT_FALSE(story.update(elapsed).has_value());
        started = model->started.get_future();
        ASSERT_EQ(started.wait_for(2s), std::future_status::ready);
        cue = started.get();
        std::this_thread::sleep_for(30ms);
    }

    std::optional<Line> finish(double elapsed = 9.0)
    {
        return story.update(elapsed);
    }
};

void expectFallback(const std::string& answer)
{
    GeneratedRun run;
    run.model->result = answer;
    run.start();
    auto line = run.finish();
    ASSERT_TRUE(line.has_value());
    EXPECT_FALSE(line->generated) << answer;
    EXPECT_EQ(line->text, run.cue.seed) << answer;
}

void expectAccepted(const std::string& answer, const std::string& expected)
{
    GeneratedRun run;
    run.model->result = answer;
    run.start();
    auto line = run.finish();
    ASSERT_TRUE(line.has_value());
    EXPECT_TRUE(line->generated) << answer;
    EXPECT_EQ(line->text, expected);
}

} // namespace

TEST(LanguageFallback, OfflineFlagWinsOverConfiguredEndpoint)
{
    EnvironmentVariable endpoint(L"VENDOR_AI_ENDPOINT");
    EnvironmentVariable offline(L"VENDOR_AI_OFFLINE");
    endpoint.set(L"http://127.0.0.1:11434/api/generate");
    offline.set(L"1");
    EXPECT_EQ(configuredModel(), nullptr);
    offline.set(L"0");
    EXPECT_EQ(configuredModel(), nullptr);
}

TEST(LanguageFallback, NoEndpointDefaultsToLocalModel)
{
    EnvironmentVariable endpoint(L"VENDOR_AI_ENDPOINT");
    EnvironmentVariable offline(L"VENDOR_AI_OFFLINE");
    endpoint.clear();
    offline.clear();
    EXPECT_NE(configuredModel(), nullptr);
    EXPECT_NE(localModel(), nullptr);
}

TEST(LanguageFallback, MalformedAndUnsafeEndpointsAreRejected)
{
    EnvironmentVariable endpoint(L"VENDOR_AI_ENDPOINT");
    EnvironmentVariable offline(L"VENDOR_AI_OFFLINE");
    offline.clear();
    const wchar_t* invalid[] = {
        L"not-a-url",
        L"https://example.com/a b",
        L"https://user:pass@example.com/a",
        L"https://example.com/a?token=1",
        L"https://example.com/a#fragment",
        L"ftp://example.com/a",
        L"http://localhost:11434/api",
        L"http://example.com:11434/api",
    };
    for (const wchar_t* value : invalid) {
        endpoint.set(value);
        EXPECT_EQ(configuredModel(), nullptr) << value;
    }
}

TEST(LanguageFallback, HttpsAndLoopbackHttpAreAccepted)
{
    EnvironmentVariable endpoint(L"VENDOR_AI_ENDPOINT");
    EnvironmentVariable offline(L"VENDOR_AI_OFFLINE");
    offline.clear();
    endpoint.set(L"https://ai.example.test/v1/line");
    EXPECT_NE(configuredModel(), nullptr);
    endpoint.set(L"http://127.0.0.1:11434/api/generate");
    EXPECT_NE(configuredModel(), nullptr);
}

TEST(LanguageFallback, LocalModelAcceptsNamedModelWithoutNetwork)
{
    auto custom = localModel("qwen3:1.7b");
    auto standard = localModel();
    ASSERT_NE(custom, nullptr);
    ASSERT_NE(standard, nullptr);
    EXPECT_NE(custom.get(), standard.get());
}

TEST(LanguageFallback, ValidChineseReplyIsTrimmedAndMarkedGenerated)
{
    expectAccepted("  窗外还在下雨。  ", "窗外还在下雨。");
}

TEST(LanguageFallback, EmptyWhitespaceAndInvalidUtf8FallBack)
{
    expectFallback("");
    expectFallback(" \t\r\n ");
    expectFallback(std::string("\xff\xfe", 2));
}

TEST(LanguageFallback, AsciiOnlyAndOverlongRepliesFallBack)
{
    expectFallback("The rain is still falling.");
    expectFallback(std::string(121, 'a'));
}

TEST(LanguageFallback, ControlCharactersAndThirtyOneCodePointsFallBack)
{
    expectFallback("屋里\n有人");
    std::string thirty;
    std::string thirtyOne;
    for (int i = 0; i < 30; ++i) {
        thirty += "雨";
    }
    thirtyOne = thirty + "雨";
    expectAccepted(thirty, thirty);
    expectFallback(thirtyOne);
}

TEST(LanguageFallback, QuestionAndRoleMarkersAreRejected)
{
    expectFallback("窗外还在下雨？");
    expectFallback("窗外还在下雨：真的。");
    expectFallback("窗外还在下雨[雨]");
    expectFallback("窗外还在下雨*");
}

TEST(LanguageFallback, PlayerAndAssistantRoleTokensAreRejected)
{
    expectFallback("玩家：窗外还在下雨。");
    expectFallback("助手：窗外还在下雨。");
    expectFallback("你好，窗外还在下雨。");
    expectFallback("作为AI，窗外还在下雨。");
}

TEST(LanguageFallback, EarlyChaptersBlockEndingAndDeathTerms)
{
    for (Chapter chapter : {Chapter::Memories, Chapter::OldPhoto}) {
        GeneratedRun run;
        run.story.reset(chapter);
        opening(run.story);
        run.model->result = "门外就是结局。";
        run.start();
        auto line = run.finish();
        ASSERT_TRUE(line.has_value());
        EXPECT_FALSE(line->generated) << static_cast<int>(chapter);
        EXPECT_EQ(line->chapter, chapter);
    }
}

TEST(LanguageFallback, LaterChaptersAllowNonForbiddenDramaticText)
{
    for (Chapter chapter : {Chapter::Sealed, Chapter::Rebirth, Chapter::Stairs}) {
        GeneratedRun run;
        run.story.reset(chapter);
        opening(run.story);
        run.model->result = "门后有结局。";
        run.start();
        auto line = run.finish();
        ASSERT_TRUE(line.has_value());
        EXPECT_TRUE(line->generated) << static_cast<int>(chapter);
        EXPECT_EQ(line->text, "门后有结局。");
    }
}

TEST(LanguageFallback, RecentAuthoredLinesCannotBeRepeated)
{
    GeneratedRun run;
    run.model->result = "别来见我。";
    run.start();
    auto line = run.finish();
    ASSERT_TRUE(line.has_value());
    EXPECT_FALSE(line->generated);
    EXPECT_EQ(line->text, run.cue.seed);
}

TEST(LanguageFallback, LanguageExceptionUsesAuthoredFallback)
{
    GeneratedRun run;
    run.model->fail = true;
    run.start();
    auto line = run.finish();
    ASSERT_TRUE(line.has_value());
    EXPECT_FALSE(line->generated);
    EXPECT_EQ(line->text, run.cue.seed);
}

TEST(LanguageFallback, CueCarriesOnlyReviewedContextAndOwnHistory)
{
    GeneratedRun run;
    run.model->result = "窗外还在下雨。";
    run.start();
    EXPECT_EQ(run.cue.chapter, Chapter::Memories);
    EXPECT_EQ(run.cue.motif, "童年的老宅");
    EXPECT_FALSE(run.cue.flashlight);
    ASSERT_EQ(run.cue.recent.size(), 2u);
    EXPECT_EQ(run.cue.recent[0], "别来见我。");
    EXPECT_EQ(run.cue.recent[1], "我恨你。");
    EXPECT_FALSE(run.cue.seed.empty());
    EXPECT_EQ(run.cue.seed.find("玩家"), std::string::npos);
}

TEST(LanguageFallback, FocusAndFlashlightAreForwardedToTheModelCue)
{
    GeneratedRun run;
    const Scene photoOn{Motif::Photo, true};
    EXPECT_FALSE(run.story.update(0.1, photoOn).has_value());
    EXPECT_FALSE(run.story.update(1.3, photoOn).has_value());
    run.started = run.model->started.get_future();
    ASSERT_EQ(run.started.wait_for(2s), std::future_status::ready);
    run.cue = run.started.get();
    EXPECT_EQ(run.cue.motif, "旧照片");
    EXPECT_TRUE(run.cue.flashlight);
    EXPECT_EQ(run.cue.chapter, Chapter::Memories);
    EXPECT_EQ(run.cue.recent.size(), 2u);
}

TEST(LanguageFallback, BlockedModelDoesNotDelayTheDueLine)
{
    GeneratedRun run;
    std::promise<void> release;
    run.model->gate = release.get_future().share();
    run.model->result = "迟到的台词。";
    run.start();
    const auto begin = std::chrono::steady_clock::now();
    auto fallback = run.finish();
    const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - begin).count();
    ASSERT_TRUE(fallback.has_value());
    EXPECT_FALSE(fallback->generated);
    EXPECT_EQ(fallback->text, run.cue.seed);
    EXPECT_LT(milliseconds, 500);
    release.set_value();
}

TEST(LanguageFallback, TimeoutFallsBackWithoutWaitingForLateText)
{
    GeneratedRun run;
    std::promise<void> release;
    run.model->gate = release.get_future().share();
    run.model->result = "迟到的台词。";
    run.start();
    auto fallback = run.finish();
    ASSERT_TRUE(fallback.has_value());
    EXPECT_FALSE(fallback->generated);
    EXPECT_EQ(fallback->text, run.cue.seed);
    release.set_value();
    std::this_thread::sleep_for(30ms);
    EXPECT_FALSE(run.story.update(0).has_value());
}

TEST(LanguageFallback, ResetDiscardsLateReplyAndShowsNewOpening)
{
    GeneratedRun run;
    std::promise<void> release;
    run.model->gate = release.get_future().share();
    run.model->result = "迟到的台词。";
    run.start();
    auto fallback = run.finish();
    ASSERT_TRUE(fallback.has_value());
    EXPECT_FALSE(fallback->generated);
    run.story.reset(Chapter::Sealed);
    release.set_value();
    std::this_thread::sleep_for(30ms);
    EXPECT_FALSE(run.story.update(4.9).has_value());
    auto line = run.story.update(0.2);
    ASSERT_TRUE(line.has_value());
    EXPECT_EQ(line->chapter, Chapter::Sealed);
    EXPECT_EQ(line->text, "别开那扇门。");
    EXPECT_FALSE(line->generated);
}
