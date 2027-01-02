#include <gtest/gtest.h>

#include <cstddef>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "qa_support.h"

namespace
{
using exploration::ExplorationConfig;
using exploration::ExplorationService;
using exploration::InteractionCandidate;
using exploration::InteractionHintCode;
using exploration::ItemCategory;
using exploration::ItemDefinition;

ExplorationConfig makeConfig(std::vector<ItemDefinition> items, std::size_t capacity = 8)
{
    ExplorationConfig config;
    config.inventoryCapacity = capacity;
    config.items = std::move(items);
    return config;
}
} // namespace

TEST(InteractionBoundsTest, SelectsAlignedAvailableCandidate)
{
    ExplorationService service(makeConfig({qa::item("photo")}));
    const InteractionCandidate visible = qa::candidate("lamp", "photo", 0.0f, 0.0f, -1.5f);
    const InteractionCandidate behind = qa::candidate("window", "photo", 0.0f, 0.0f, 1.0f);

    const auto selected = service.selectInteractable(qa::view(0.0f, 0.0f, 0.0f), {behind, visible});

    ASSERT_TRUE(selected.has_value());
    EXPECT_EQ(selected->interactableId, "lamp");
    EXPECT_EQ(selected->itemId, "photo");
    EXPECT_EQ(selected->position.z, -1.5f);
    EXPECT_TRUE(selected->enabled);
    EXPECT_TRUE(selected->visible);
}

TEST(InteractionBoundsTest, DistanceLimitIncludesBoundaryAndRejectsBeyond)
{
    ExplorationService service(makeConfig({qa::item("photo")}));
    const auto view = qa::view(0.0f, 0.0f, 0.0f);
    const auto atLimit = qa::candidate("on-limit", "photo", 0.0f, 0.0f, -2.2f);
    const auto beyond = qa::candidate("beyond", "photo", 0.0f, 0.0f, -2.21f);

    const auto selected = service.selectInteractable(view, {atLimit});

    ASSERT_TRUE(selected.has_value());
    EXPECT_EQ(selected->interactableId, "on-limit");
    EXPECT_FALSE(service.selectInteractable(view, {beyond}).has_value());
    EXPECT_FALSE(service.selectInteractable(view, {}).has_value());

    auto atLimitWithOwnLimit = atLimit;
    atLimitWithOwnLimit.maxDistance = 2.2f;
    const auto ownLimit = service.selectInteractable(view, {atLimitWithOwnLimit});
    ASSERT_TRUE(ownLimit.has_value());
    EXPECT_EQ(ownLimit->interactableId, "on-limit");
}

TEST(InteractionBoundsTest, AngleLimitRejectsOffAxisCandidates)
{
    ExplorationService service(makeConfig({qa::item("photo")}));
    const auto view = qa::view(0.0f, 0.0f, 0.0f);
    const auto inside = qa::candidate("inside-cone", "photo", 0.25f, 0.0f, -1.0f);
    const auto outside = qa::candidate("outside-cone", "photo", 0.35f, 0.0f, -1.0f);

    const auto selected = service.selectInteractable(view, {inside});

    ASSERT_TRUE(selected.has_value());
    EXPECT_EQ(selected->interactableId, "inside-cone");
    EXPECT_FALSE(service.selectInteractable(view, {outside}).has_value());

    auto widenedByCandidate = outside;
    widenedByCandidate.maxAngleDegrees = 45.0f;
    EXPECT_FALSE(service.selectInteractable(view, {widenedByCandidate}).has_value());
}

TEST(InteractionBoundsTest, CandidateLimitsTightenButNeverLoosenPolicy)
{
    ExplorationService service(makeConfig({qa::item("photo"), qa::item("book", ItemCategory::Book)}));
    const auto view = qa::view(0.0f, 0.0f, 0.0f);

    auto shortReach = qa::candidate("short-reach", "photo", 0.0f, 0.0f, -1.2f);
    shortReach.maxDistance = 1.0f;
    EXPECT_FALSE(service.selectInteractable(view, {shortReach}).has_value());
    shortReach.position.z = -0.9f;
    const auto reached = service.selectInteractable(view, {shortReach});
    ASSERT_TRUE(reached.has_value());
    EXPECT_EQ(reached->interactableId, "short-reach");

    auto longReach = qa::candidate("long-reach", "book", 0.0f, 0.0f, -2.3f);
    longReach.maxDistance = 10.0f;
    EXPECT_FALSE(service.selectInteractable(view, {longReach}).has_value());

    auto narrowAngle = qa::candidate("narrow-angle", "book", 0.12f, 0.0f, -1.0f);
    narrowAngle.maxAngleDegrees = 5.0f;
    EXPECT_FALSE(service.selectInteractable(view, {narrowAngle}).has_value());
    narrowAngle.maxAngleDegrees = 45.0f;
    narrowAngle.position.x = 0.35f;
    EXPECT_FALSE(service.selectInteractable(view, {narrowAngle}).has_value());
    narrowAngle.position.x = 0.25f;
    const auto reopened = service.selectInteractable(view, {narrowAngle});
    ASSERT_TRUE(reopened.has_value());
    EXPECT_EQ(reopened->interactableId, "narrow-angle");

    auto policyDefaults = qa::candidate("policy-defaults", "book", 0.25f, 0.0f, -1.0f);
    policyDefaults.maxDistance = -1.0f;
    policyDefaults.maxAngleDegrees = -5.0f;
    const auto defaulted = service.selectInteractable(view, {policyDefaults});
    ASSERT_TRUE(defaulted.has_value());
    EXPECT_EQ(defaulted->interactableId, "policy-defaults");
}

TEST(InteractionBoundsTest, PolicyChangesApplyAndInvalidPolicyRejectsAll)
{
    ExplorationService service(makeConfig({qa::item("photo")}));
    const auto view = qa::view(0.0f, 0.0f, 0.0f);
    const auto nearCandidate = qa::candidate("near", "photo", 0.0f, 0.0f, -1.2f);

    service.policy.maxDistance = 1.0f;
    EXPECT_FALSE(service.selectInteractable(view, {nearCandidate}).has_value());
    service.policy.maxDistance = 3.0f;
    service.policy.maxAngleDegrees = 30.0f;
    const auto around = qa::candidate("around", "photo", 0.45f, 0.0f, -0.9f);
    EXPECT_TRUE(service.selectInteractable(view, {around}).has_value());

    service.policy.maxAngleDegrees = 180.0f;
    const auto behind = qa::candidate("behind", "photo", 0.0f, 0.0f, 1.0f);
    const auto wideOpen = service.selectInteractable(view, {behind});
    ASSERT_TRUE(wideOpen.has_value());
    EXPECT_EQ(wideOpen->interactableId, "behind");

    service.policy.maxAngleDegrees = 181.0f;
    EXPECT_FALSE(service.selectInteractable(view, {behind}).has_value());
    service.policy.maxAngleDegrees = 60.0f;
    service.policy.maxDistance = 0.0f;
    EXPECT_FALSE(service.selectInteractable(view, {nearCandidate}).has_value());
    service.policy.maxDistance = 3.0f;
    service.policy.maxAngleDegrees = 0.0f;
    EXPECT_FALSE(service.selectInteractable(view, {nearCandidate}).has_value());
    service.policy.maxAngleDegrees = -1.0f;
    EXPECT_FALSE(service.selectInteractable(view, {nearCandidate}).has_value());
}

TEST(InteractionBoundsTest, ZeroForwardVectorSelectsNothing)
{
    ExplorationService service(makeConfig({qa::item("photo")}));
    const auto atCamera = qa::candidate("at-camera", "photo", 0.0f, 0.0f, 0.0f);
    const auto inFront = qa::candidate("in-front", "photo", 0.0f, 0.0f, -1.0f);

    EXPECT_FALSE(service.selectInteractable(
        qa::view(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f), {atCamera}).has_value());
    EXPECT_FALSE(service.selectInteractable(
        qa::view(0.0f, 0.0f, 0.0f, 1.0e-8f, 0.0f, 0.0f), {inFront}).has_value());
    EXPECT_FALSE(service.selectInteractable(
        qa::view(0.0f, 0.0f, 0.0f, 0.0f, 1.0e-7f, 0.0f), {atCamera}).has_value());

    const auto selected = service.selectInteractable(
        qa::view(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f), {inFront});
    ASSERT_TRUE(selected.has_value());
    EXPECT_EQ(selected->interactableId, "in-front");
}

TEST(InteractionBoundsTest, ForwardMagnitudeDoesNotChangeTheCone)
{
    ExplorationService service(makeConfig({qa::item("photo")}));
    const auto target = qa::candidate("target", "photo", 0.3f, 0.0f, -1.0f);

    for (const float length : {0.001f, 1.0f, 10.0f, 1000.0f})
    {
        const auto selected = service.selectInteractable(
            qa::view(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -length), {target});
        ASSERT_TRUE(selected.has_value()) << "forward length " << length;
        EXPECT_EQ(selected->interactableId, "target");
    }
}

TEST(InteractionBoundsTest, AngularConeUsesAllThreeDimensions)
{
    ExplorationService service(makeConfig({qa::item("photo")}));
    const auto horizontal = qa::view(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    const auto raised = qa::candidate("raised", "photo", 0.0f, 0.4f, -1.9f);
    const auto tooHigh = qa::candidate("too-high", "photo", 0.0f, 0.9f, -1.9f);

    const auto selected = service.selectInteractable(horizontal, {raised});

    ASSERT_TRUE(selected.has_value());
    EXPECT_EQ(selected->interactableId, "raised");
    EXPECT_FALSE(service.selectInteractable(horizontal, {tooHigh}).has_value());

    const auto lookingUp = qa::view(0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
    const auto overhead = qa::candidate("overhead", "photo", 0.0f, 1.5f, 0.0f);
    const auto offVertical = qa::candidate("off-vertical", "photo", 0.6f, 1.5f, 0.0f);
    const auto lookedUp = service.selectInteractable(lookingUp, {overhead});
    ASSERT_TRUE(lookedUp.has_value());
    EXPECT_EQ(lookedUp->interactableId, "overhead");
    EXPECT_FALSE(service.selectInteractable(lookingUp, {offVertical}).has_value());
}

TEST(InteractionBoundsTest, CandidateAtTheCameraIsTreatedAsAligned)
{
    ExplorationService service(makeConfig({qa::item("photo"), qa::item("book", ItemCategory::Book)}));
    const auto awayView = qa::view(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    auto low = qa::candidate("low", "photo", 0.0f, 0.0f, 0.0f);
    low.priority = 1;
    auto high = qa::candidate("high", "book", 0.0f, 0.0f, 0.0f);
    high.priority = 5;

    const auto selected = service.selectInteractable(awayView, {low, high});

    ASSERT_TRUE(selected.has_value());
    EXPECT_EQ(selected->interactableId, "high");
    const auto single = service.selectInteractable(awayView, {low});
    ASSERT_TRUE(single.has_value());
    EXPECT_EQ(single->interactableId, "low");
}

TEST(InteractionBoundsTest, DisabledAndInvisibleCandidatesAreSkipped)
{
    ExplorationService service(makeConfig({qa::item("photo"), qa::item("book", ItemCategory::Book)}));
    const auto view = qa::view(0.0f, 0.0f, 0.0f);
    auto disabled = qa::candidate("disabled", "photo", 0.0f, 0.0f, -0.5f);
    disabled.priority = 100;
    disabled.enabled = false;
    auto invisible = qa::candidate("invisible", "photo", 0.0f, 0.0f, -0.6f);
    invisible.priority = 90;
    invisible.visible = false;
    const auto available = qa::candidate("available", "book", 0.0f, 0.0f, -1.0f);

    const auto selected = service.selectInteractable(view, {disabled, invisible, available});

    ASSERT_TRUE(selected.has_value());
    EXPECT_EQ(selected->interactableId, "available");
    EXPECT_FALSE(service.selectInteractable(view, {disabled, invisible}).has_value());
}

TEST(InteractionBoundsTest, UnknownAndCollectedCandidatesAreSkipped)
{
    ExplorationService service(makeConfig({qa::item("photo"), qa::item("book", ItemCategory::Book)}));
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo", 0.0f, 0.0f, -1.0f)).succeeded());
    const auto view = qa::view(0.0f, 0.0f, 0.0f);
    auto unknown = qa::candidate("unknown", "not-in-catalog", 0.0f, 0.0f, -0.5f);
    unknown.priority = 100;
    auto collected = qa::candidate("collected", "photo", 0.0f, 0.0f, -0.6f);
    collected.priority = 50;
    const auto book = qa::candidate("book", "book", 0.0f, 0.0f, -1.0f);

    const auto selected = service.selectInteractable(view, {unknown, collected, book});

    ASSERT_TRUE(selected.has_value());
    EXPECT_EQ(selected->interactableId, "book");
    EXPECT_FALSE(service.selectInteractable(view, {unknown, collected}).has_value());
}

TEST(InteractionBoundsTest, PriorityBeatsAngleAndDistance)
{
    ExplorationService service(makeConfig({qa::item("photo"), qa::item("book", ItemCategory::Book)}));
    const auto view = qa::view(0.0f, 0.0f, 0.0f);
    auto favored = qa::candidate("favored", "photo", 0.3f, 0.0f, -1.2f);
    favored.priority = 10;
    const auto central = qa::candidate("central", "book", 0.0f, 0.0f, -0.5f);

    const auto selected = service.selectInteractable(view, {central, favored});

    ASSERT_TRUE(selected.has_value());
    EXPECT_EQ(selected->interactableId, "favored");
    const auto reversed = service.selectInteractable(view, {favored, central});
    ASSERT_TRUE(reversed.has_value());
    EXPECT_EQ(reversed->interactableId, "favored");
}

TEST(InteractionBoundsTest, SmallerAngleWinsBeforeShorterDistance)
{
    ExplorationService service(makeConfig({qa::item("photo"), qa::item("book", ItemCategory::Book)}));
    const auto view = qa::view(0.0f, 0.0f, 0.0f);
    const auto centeredButFar = qa::candidate("centered", "photo", 0.07f, 0.0f, -2.0f);
    const auto closerButOffAxis = qa::candidate("closer", "book", 0.1f, 0.0f, -0.48f);

    const auto selected = service.selectInteractable(view, {closerButOffAxis, centeredButFar});

    ASSERT_TRUE(selected.has_value());
    EXPECT_EQ(selected->interactableId, "centered");
    const auto far = qa::candidate("far", "photo", 0.0f, 0.0f, -1.4f);
    const auto near = qa::candidate("near", "book", 0.0f, 0.0f, -0.9f);
    const auto nearest = service.selectInteractable(view, {far, near});
    ASSERT_TRUE(nearest.has_value());
    EXPECT_EQ(nearest->interactableId, "near");
}

TEST(InteractionBoundsTest, InteractableIdBreaksExactTies)
{
    ExplorationService service(makeConfig({qa::item("photo"), qa::item("book", ItemCategory::Book)}));
    const auto view = qa::view(0.0f, 0.0f, 0.0f);
    const auto window = qa::candidate("window", "photo", 0.0f, 0.0f, -1.0f);
    const auto desk = qa::candidate("desk", "book", 0.0f, 0.0f, -1.0f);

    const auto selected = service.selectInteractable(view, {window, desk});

    ASSERT_TRUE(selected.has_value());
    EXPECT_EQ(selected->interactableId, "desk");
    const auto reversed = service.selectInteractable(view, {desk, window});
    ASSERT_TRUE(reversed.has_value());
    EXPECT_EQ(reversed->interactableId, "desk");
}

TEST(InteractionBoundsTest, QueryHintReportsAvailabilityStates)
{
    ExplorationConfig config = makeConfig({qa::item("photo")});
    ItemDefinition fallback = qa::item("letter");
    fallback.pickupPrompt.clear();
    config.items.push_back(fallback);
    ExplorationService service(std::move(config));

    const auto available = service.queryHint(qa::candidate("desk", "photo"));
    EXPECT_EQ(available.code, InteractionHintCode::PickupAvailable);
    EXPECT_TRUE(available.interactable);
    EXPECT_EQ(available.itemId, "photo");
    EXPECT_EQ(available.text, std::string("pick:photo"));

    const auto defaultPrompt = service.queryHint(qa::candidate("desk", "letter"));
    EXPECT_EQ(defaultPrompt.code, InteractionHintCode::PickupAvailable);
    EXPECT_TRUE(defaultPrompt.interactable);
    EXPECT_EQ(defaultPrompt.text, std::string("拾取「QA letter」"));

    auto disabled = qa::candidate("desk", "photo");
    disabled.enabled = false;
    const auto unavailable = service.queryHint(disabled);
    EXPECT_EQ(unavailable.code, InteractionHintCode::Unavailable);
    EXPECT_FALSE(unavailable.interactable);
    EXPECT_TRUE(unavailable.text.empty());
    EXPECT_EQ(unavailable.itemId, "photo");

    const auto unknown = service.queryHint(qa::candidate("desk", "ghost"));
    EXPECT_EQ(unknown.code, InteractionHintCode::UnknownItem);
    EXPECT_FALSE(unknown.interactable);
    EXPECT_TRUE(unknown.text.empty());
    EXPECT_EQ(unknown.itemId, "ghost");

    auto hidden = qa::candidate("hidden", "photo");
    hidden.visible = false;
    const auto hiddenHint = service.queryHint(hidden);
    EXPECT_EQ(hiddenHint.code, InteractionHintCode::PickupAvailable);
    EXPECT_TRUE(hiddenHint.interactable);
}

TEST(InteractionBoundsTest, QueryHintReportsCollectedAndFullWithPrecedence)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book), qa::item("paper", ItemCategory::Paper)}, 2));
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    ASSERT_TRUE(service.pickUp(qa::candidate("shelf", "book")).succeeded());
    service.drainEvents();
    ASSERT_TRUE(service.inventory().full());

    const auto collected = service.queryHint(qa::candidate("desk", "photo"));
    EXPECT_EQ(collected.code, InteractionHintCode::AlreadyCollected);
    EXPECT_FALSE(collected.interactable);
    EXPECT_EQ(collected.text, std::string("已收集「QA photo」"));

    const auto full = service.queryHint(qa::candidate("box", "paper"));
    EXPECT_EQ(full.code, InteractionHintCode::InventoryFull);
    EXPECT_FALSE(full.interactable);
    EXPECT_EQ(full.text, std::string("背包已满"));
    EXPECT_EQ(full.itemId, "paper");

    const auto unknown = service.queryHint(qa::candidate("box", "ghost"));
    EXPECT_EQ(unknown.code, InteractionHintCode::UnknownItem);
    auto disabled = qa::candidate("box", "paper");
    disabled.enabled = false;
    EXPECT_EQ(service.queryHint(disabled).code, InteractionHintCode::Unavailable);
    auto hidden = qa::candidate("hidden", "paper");
    hidden.visible = false;
    EXPECT_EQ(service.queryHint(hidden).code, InteractionHintCode::InventoryFull);

    EXPECT_EQ(service.inventory().size(), 2u);
    EXPECT_EQ(service.progress().collectedItems, 2u);
    EXPECT_TRUE(service.drainEvents().empty());
}

TEST(InteractionBoundsTest, BLOCKED_WallCollisionIsNotExposedByInteractionTargeting)
{
    GTEST_SKIP() << "BLOCKED: no pure collider API is exposed; selectInteractable/queryHint cover interaction targeting only, "
                    "so actual wall collision is not exercised here.";
}

TEST(InteractionBoundsTest, BLOCKED_FurnitureCollisionIsNotExposedByInteractionTargeting)
{
    GTEST_SKIP() << "BLOCKED: no pure collider API is exposed; actual furniture collision is not exercised by these "
                    "interaction-targeting tests.";
}

TEST(InteractionBoundsTest, BLOCKED_StairTraversalIsNotExposedByInteractionTargeting)
{
    GTEST_SKIP() << "BLOCKED: stair traversal/step-height handling belongs to the engine physics path, which has no pure "
                    "collider API here; this suite does not claim stair collision passed.";
}

TEST(InteractionBoundsTest, BLOCKED_FastMovementTunnelingIsNotExposedByInteractionTargeting)
{
    GTEST_SKIP() << "BLOCKED: fast-movement tunneling depends on the engine physics sweep/collider path; interaction "
                    "targeting uses point candidates and cannot exercise it.";
}
