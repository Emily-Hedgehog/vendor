#include <gtest/gtest.h>
#include "qa_support.h"
#include "monologue.h"
#include <algorithm>
#include <array>
#include <limits>
#include <string>
#include <vector>

using namespace spirit;

namespace {

struct Voice : SpeechOutput {
    std::vector<Line> spoken;
    int stopped = 0;

    void speak(Line line) override { spoken.push_back(std::move(line)); }
    void stop() override { ++stopped; }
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

std::array<const char*, 5> firstLines = {
    "别来见我。", "别开那扇门。", "又回到这里了。", "别来找我。", "那张照片……我明明藏好了。"};

std::string firstLine(Chapter chapter)
{
    return firstLines[static_cast<std::size_t>(chapter)];
}

bool oneOf(const std::string& value, std::initializer_list<const char*> options)
{
    return std::any_of(options.begin(), options.end(), [&](const char* option) {
        return value == option;
    });
}

} // namespace

TEST(MonologueStory, NoLineBeforeFiveSeconds)
{
    Monologue story;
    EXPECT_FALSE(story.update(0).has_value());
    EXPECT_FALSE(story.update(2.5).has_value());
    EXPECT_FALSE(story.update(2.499).has_value());
    auto line = story.update(0.001);
    ASSERT_TRUE(line.has_value());
    EXPECT_EQ(line->text, "别来见我。");
    EXPECT_EQ(line->chapter, Chapter::Memories);
    EXPECT_FALSE(line->generated);
}

TEST(MonologueStory, FirstLineAtFiveSecondsUsesAuthoredText)
{
    Monologue story;
    auto line = story.update(5.0);
    ASSERT_TRUE(line.has_value());
    EXPECT_EQ(line->text, "别来见我。");
    EXPECT_EQ(line->chapter, Chapter::Memories);
    EXPECT_FALSE(line->generated);
}

TEST(MonologueStory, SecondLineNeedsNineMoreSeconds)
{
    Monologue story;
    ASSERT_TRUE(story.update(5.0).has_value());
    EXPECT_FALSE(story.update(8.999).has_value());
    auto second = story.update(0.001);
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->text, "我恨你。");
    EXPECT_FALSE(second->generated);
}

TEST(MonologueStory, EveryChapterStartsWithItsOwnAuthoredHook)
{
    const std::array<Chapter, 5> chapters = {
        Chapter::Memories, Chapter::Sealed, Chapter::Rebirth, Chapter::Stairs, Chapter::OldPhoto};
    for (Chapter chapter : chapters) {
        Monologue story;
        story.reset(chapter);
        opening(story);
        auto line = story.update(1000);
        ASSERT_TRUE(line.has_value()) << static_cast<int>(chapter);
        EXPECT_EQ(line->chapter, chapter);
        EXPECT_FALSE(line->generated);
    }
}

TEST(MonologueStory, ResetRestartsOpeningCadenceAndChapter)
{
    Monologue story;
    opening(story);
    ASSERT_TRUE(story.update(1000).has_value());
    story.reset(Chapter::Rebirth);
    EXPECT_FALSE(story.update(4.9).has_value());
    auto first = story.update(0.2);
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(first->chapter, Chapter::Rebirth);
    EXPECT_EQ(first->text, "又回到这里了。");
    EXPECT_FALSE(story.update(8.9).has_value());
    auto second = story.update(0.2);
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->text, "明明已经结束了。");
}

TEST(MonologueStory, StageMappingKeepsEntranceAndLowerLandingSemantics)
{
    EXPECT_EQ(chapterForStage(0), Chapter::Memories);
    EXPECT_EQ(chapterForStage(1), Chapter::Memories);
    EXPECT_EQ(chapterForStage(2), Chapter::OldPhoto);
    EXPECT_EQ(chapterForStage(3), Chapter::Sealed);
    EXPECT_EQ(chapterForStage(-1), Chapter::Memories);
    EXPECT_EQ(chapterForStage(4), Chapter::Memories);
}

TEST(MonologueStory, InvalidElapsedValuesDoNotAdvanceCadence)
{
    Monologue story;
    const double bad[] = {-0.1, -5.0, std::numeric_limits<double>::quiet_NaN(),
                          std::numeric_limits<double>::infinity()};
    for (double elapsed : bad) {
        EXPECT_FALSE(story.update(elapsed).has_value());
    }
    EXPECT_FALSE(story.update(4.9).has_value());
    auto line = story.update(0.2);
    ASSERT_TRUE(line.has_value());
    EXPECT_EQ(line->text, "别来见我。");
}

TEST(MonologueStory, LongFrameEmitsOneLineAndDoesNotBurst)
{
    Monologue story;
    auto first = story.update(1000);
    ASSERT_TRUE(first.has_value());
    EXPECT_FALSE(story.update(0).has_value());
    EXPECT_FALSE(story.update(0.01).has_value());
    auto next = story.update(40);
    ASSERT_TRUE(next.has_value());
    EXPECT_NE(next->text, first->text);
    EXPECT_FALSE(story.update(0).has_value());
}

TEST(MonologueStory, QuietSceneDoesNotQueueAQueuedMemory)
{
    Monologue story;
    opening(story);
    for (int i = 0; i < 10; ++i) {
        EXPECT_FALSE(story.update(1.0, Scene{Motif::Quiet, false}).has_value());
    }
    auto line = story.update(14.0, Scene{Motif::Quiet, false});
    ASSERT_TRUE(line.has_value());
    EXPECT_FALSE(line->generated);
}

TEST(MonologueStory, ShortFocusIsForgottenWhenTheCameraMovesAway)
{
    Monologue story;
    opening(story);
    EXPECT_FALSE(story.update(0.1, Scene{Motif::Photo, false}).has_value());
    EXPECT_FALSE(story.update(0.6, Scene{Motif::Photo, false}).has_value());
    EXPECT_FALSE(story.update(0.1, Scene{Motif::Quiet, false}).has_value());
    auto line = story.update(24.0, Scene{Motif::Quiet, false});
    ASSERT_TRUE(line.has_value());
    EXPECT_FALSE(oneOf(line->text, {
        "照片上，我的手还牵着你。", "那张照片……我明明撕过了。", "相框背后，还有我写的日期。",
        "那天我没笑。是你让我笑的。", "照片里空出来的地方，原来是我。", "我只留了那张拍糊的。"}));
}

TEST(MonologueStory, SustainedPhotoFocusSelectsPhotoMemory)
{
    Monologue story;
    opening(story);
    const Scene photo{Motif::Photo, false};
    EXPECT_FALSE(story.update(0.1, photo).has_value());
    EXPECT_FALSE(story.update(1.3, photo).has_value());
    auto line = story.update(8.0, photo);
    ASSERT_TRUE(line.has_value());
    EXPECT_FALSE(line->generated);
    EXPECT_TRUE(oneOf(line->text, {
        "照片上，我的手还牵着你。", "那张照片……我明明撕过了。", "相框背后，还有我写的日期。",
        "那天我没笑。是你让我笑的。", "照片里空出来的地方，原来是我。", "我只留了那张拍糊的。"}));
}

TEST(MonologueStory, SustainedFlashlightChangeSelectsLightMemory)
{
    Monologue story;
    opening(story);
    EXPECT_FALSE(story.update(0.1, Scene{Motif::Quiet, false}).has_value());
    EXPECT_FALSE(story.update(0.1, Scene{Motif::Quiet, true}).has_value());
    EXPECT_FALSE(story.update(0.9, Scene{Motif::Quiet, true}).has_value());
    auto line = story.update(8.0, Scene{Motif::Quiet, true});
    ASSERT_TRUE(line.has_value());
    EXPECT_FALSE(line->generated);
    EXPECT_TRUE(oneOf(line->text, {
        "别照我。", "那束光，还是那么刺眼。", "我又看见自己的影子了。",
        "光一亮，我就藏不住了。", "那一瞬间，我以为天亮了。", "光里全是灰。"}));
}

TEST(MonologueStory, GeneratedHistoryNeverRepeatsThePreviousFourLines)
{
    Monologue story;
    std::vector<std::string> recent;
    for (int i = 0; i < 80; ++i) {
        auto next = story.update(40);
        ASSERT_TRUE(next.has_value()) << i;
        EXPECT_FALSE(next->generated);
        EXPECT_EQ(std::find(recent.begin(), recent.end(), next->text), recent.end()) << next->text;
        if (recent.size() == 4) {
            recent.erase(recent.begin());
        }
        recent.push_back(next->text);
    }
}

TEST(MonologueStory, InterruptRequiresAFreshFiveSecondWindow)
{
    Monologue story;
    opening(story);
    EXPECT_FALSE(story.update(21.0).has_value());
    story.interrupt();
    EXPECT_FALSE(story.update(4.9).has_value());
    auto after = story.update(0.2);
    ASSERT_TRUE(after.has_value());
    EXPECT_FALSE(after->generated);
}

TEST(MonologueStory, VoiceReceivesEverySpokenLine)
{
    auto voice = std::make_shared<Voice>();
    {
        Monologue story(nullptr, voice);
        opening(story);
        ASSERT_EQ(voice->spoken.size(), 2u);
        EXPECT_EQ(voice->spoken[0].text, "别来见我。");
        EXPECT_EQ(voice->spoken[1].text, "我恨你。");
        auto line = story.update(1000);
        ASSERT_TRUE(line.has_value());
        ASSERT_EQ(voice->spoken.size(), 3u);
        EXPECT_EQ(voice->spoken.back().text, line->text);
    }
    EXPECT_EQ(voice->stopped, 1);
}

TEST(MonologueStory, VoiceStopsOnResetInterruptAndDestruction)
{
    auto voice = std::make_shared<Voice>();
    {
        Monologue story(nullptr, voice);
        story.reset(Chapter::Sealed);
        story.interrupt();
        story.reset(Chapter::Stairs);
    }
    EXPECT_EQ(voice->stopped, 4);
    EXPECT_TRUE(voice->spoken.empty());
}

TEST(MonologueStory, EachResetUsesItsNewChapterForBothOpeningBeats)
{
    Monologue story;
    for (Chapter chapter : {Chapter::Sealed, Chapter::OldPhoto, Chapter::Memories}) {
        story.reset(chapter);
        auto first = story.update(5.0);
        ASSERT_TRUE(first.has_value());
        auto second = story.update(9.0);
        ASSERT_TRUE(second.has_value());
        EXPECT_EQ(first->chapter, chapter);
        EXPECT_EQ(second->chapter, chapter);
        EXPECT_EQ(first->text, firstLine(chapter));
        EXPECT_FALSE(first->generated);
        EXPECT_FALSE(second->generated);
    }
}

TEST(MonologueStory, PhotoMemoryCanFollowAChapterReset)
{
    Monologue story;
    opening(story);
    story.reset(Chapter::OldPhoto);
    opening(story);
    const Scene photo{Motif::Photo, false};
    story.update(0.1, photo);
    story.update(1.3, photo);
    auto line = story.update(8.0, photo);
    ASSERT_TRUE(line.has_value());
    EXPECT_FALSE(line->generated);
    EXPECT_TRUE(oneOf(line->text, {
        "照片上，我的手还牵着你。", "那张照片……我明明撕过了。", "相框背后，还有我写的日期。",
        "那天我没笑。是你让我笑的。", "照片里空出来的地方，原来是我。", "我只留了那张拍糊的。"}));
}

TEST(MonologueStory, ConsecutiveSceneRequestsStillEmitOneReviewedLine)
{
    Monologue story;
    opening(story);
    const Scene photo{Motif::Photo, false};
    story.update(0.1, photo);
    story.update(1.3, photo);
    const auto first = story.update(8.0, photo);
    ASSERT_TRUE(first.has_value());
    const auto second = story.update(40.0, Scene{Motif::Books, false});
    ASSERT_TRUE(second.has_value());
    EXPECT_FALSE(second->generated);
    auto third = story.update(40.0, Scene{Motif::Photo, true});
    ASSERT_TRUE(third.has_value());
    EXPECT_FALSE(third->generated);
}

TEST(MonologueStory, InterruptKeepsRecentHistoryForDeduplication)
{
    Monologue story;
    opening(story);
    auto third = story.update(1000);
    ASSERT_TRUE(third.has_value());
    const std::vector<std::string> prior = {"别来见我。", "我恨你。", third->text};
    story.interrupt();
    auto next = story.update(40);
    ASSERT_TRUE(next.has_value());
    EXPECT_EQ(std::find(prior.begin(), prior.end(), next->text), prior.end());
    EXPECT_FALSE(next->generated);
}
