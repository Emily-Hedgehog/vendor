#include <gtest/gtest.h>

#include <cmath>
#include <utility>

#include "playercamera.h"
#include "qa_support.h"

namespace
{
void expectVec3Near(const glm::vec3& actual, const glm::vec3& expected,
                    float tolerance = 1.0e-4f)
{
    EXPECT_NEAR(actual.x, expected.x, tolerance);
    EXPECT_NEAR(actual.y, expected.y, tolerance);
    EXPECT_NEAR(actual.z, expected.z, tolerance);
}

ROOMTAG classifyAt(playerCamera& camera, float x, float y, float z)
{
    camera.Position = glm::vec3(x, y, z);
    camera.updateCameraPosition();
    return camera.room;
}
} // namespace

TEST(PlayerControlsTest, DefaultConstructorMatchesCameraConstants)
{
    playerCamera camera;

    expectVec3Near(camera.Position, glm::vec3(0.0f, 0.0f, 0.0f));
    expectVec3Near(camera.Front, glm::vec3(0.0f, 0.0f, -1.0f));
    expectVec3Near(camera.Right, glm::vec3(1.0f, 0.0f, 0.0f));
    expectVec3Near(camera.Up, glm::vec3(0.0f, 1.0f, 0.0f));
    expectVec3Near(camera.WorldUp, glm::vec3(0.0f, 1.0f, 0.0f));
    EXPECT_FLOAT_EQ(camera.Yaw, -90.0f);
    EXPECT_FLOAT_EQ(camera.Pitch, 0.0f);
    EXPECT_FLOAT_EQ(camera.MovementSpeed, 2.5f);
    EXPECT_FLOAT_EQ(camera.MouseSensitivity, 0.07f);
    EXPECT_FLOAT_EQ(camera.Zoom, 45.0f);
    expectVec3Near(camera.getDir(), glm::vec3(0.0f, 0.0f, 0.0f));
    EXPECT_EQ(camera.room, ROOMTAG::OUTDOOR);
}

TEST(PlayerControlsTest, ConstructorsInitializePositionBasisAndAngles)
{
    playerCamera scalar(1.0f, 2.0f, 3.0f, 0.0f, 1.0f, 0.0f, -90.0f, 0.0f);

    expectVec3Near(scalar.Position, glm::vec3(1.0f, 2.0f, 3.0f));
    expectVec3Near(scalar.WorldUp, glm::vec3(0.0f, 1.0f, 0.0f));
    EXPECT_FLOAT_EQ(scalar.Yaw, -90.0f);
    EXPECT_FLOAT_EQ(scalar.Pitch, 0.0f);
    expectVec3Near(scalar.Front, glm::vec3(0.0f, 0.0f, -1.0f));
    expectVec3Near(scalar.Right, glm::vec3(1.0f, 0.0f, 0.0f));
    expectVec3Near(scalar.Up, glm::vec3(0.0f, 1.0f, 0.0f));

    playerCamera fromVectors(glm::vec3(2.0f, 3.0f, 4.0f), glm::vec3(0.0f, 1.0f, 0.0f), 0.0f, 0.0f);

    expectVec3Near(fromVectors.Position, glm::vec3(2.0f, 3.0f, 4.0f));
    expectVec3Near(fromVectors.Front, glm::vec3(1.0f, 0.0f, 0.0f));
    expectVec3Near(fromVectors.Right, glm::vec3(0.0f, 0.0f, 1.0f));
    expectVec3Near(fromVectors.Up, glm::vec3(0.0f, 1.0f, 0.0f));
}

TEST(PlayerControlsTest, PositivePitchRaisesFrontAndTiltsUpVector)
{
    playerCamera camera(glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, 45.0f);

    const float diagonal = 0.70710678f;
    expectVec3Near(camera.Front, glm::vec3(0.0f, diagonal, -diagonal));
    expectVec3Near(camera.Right, glm::vec3(1.0f, 0.0f, 0.0f));
    expectVec3Near(camera.Up, glm::vec3(0.0f, diagonal, diagonal));
    EXPECT_NEAR(glm::length(camera.Front), 1.0f, 1.0e-5f);
    EXPECT_NEAR(glm::length(camera.Right), 1.0f, 1.0e-5f);
    EXPECT_NEAR(glm::length(camera.Up), 1.0f, 1.0e-5f);
    EXPECT_GT(camera.Front.y, 0.0f);
}

TEST(PlayerControlsTest, KeyboardForwardProjectsFrontOntoHorizontalPlane)
{
    playerCamera camera(glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, 45.0f);

    camera.ProcessKeyboard(FORWARD);
    const glm::vec3 forward = camera.getDir();
    expectVec3Near(forward, glm::vec3(0.0f, 0.0f, -0.70710678f));
    EXPECT_FLOAT_EQ(forward.y, 0.0f);
    EXPECT_NEAR(glm::length(forward), 0.70710678f, 1.0e-4f);

    camera.ProcessKeyboard(BACKWARD);
    expectVec3Near(camera.getDir(), glm::vec3(0.0f, 0.0f, 0.70710678f));
    EXPECT_FLOAT_EQ(camera.getDir().y, 0.0f);
}

TEST(PlayerControlsTest, KeyboardStrafeAddsOrSubtractsRightVector)
{
    playerCamera camera;

    camera.ProcessKeyboard(RIGHT);
    expectVec3Near(camera.getDir(), glm::vec3(1.0f, 0.0f, 0.0f));
    EXPECT_FLOAT_EQ(camera.getDir().y, 0.0f);
    EXPECT_NEAR(glm::length(camera.getDir()), 1.0f, 1.0e-5f);

    camera.ProcessKeyboard(LEFT);
    expectVec3Near(camera.getDir(), glm::vec3(-1.0f, 0.0f, 0.0f));
    EXPECT_FLOAT_EQ(camera.getDir().y, 0.0f);
}

TEST(PlayerControlsTest, KeyboardMovementOnlyUpdatesMoveDirection)
{
    playerCamera camera(glm::vec3(1.0f, 2.0f, 3.0f), glm::vec3(0.0f, 1.0f, 0.0f), -30.0f, 10.0f);

    camera.ProcessKeyboard(FORWARD);

    expectVec3Near(camera.Position, glm::vec3(1.0f, 2.0f, 3.0f));
    EXPECT_FLOAT_EQ(camera.Yaw, -30.0f);
    EXPECT_FLOAT_EQ(camera.Pitch, 10.0f);
    EXPECT_GT(glm::length(camera.getDir()), 0.0f);

    camera.ProcessKeyboard(static_cast<Camera_Movement>(99));
    expectVec3Near(camera.getDir(), glm::vec3(0.0f, 0.0f, 0.0f));
}

TEST(PlayerControlsTest, MouseMovementScalesOffsetsBySensitivity)
{
    playerCamera camera;

    camera.ProcessMouseMovement(10.0f, -5.0f);

    EXPECT_NEAR(camera.Yaw, -89.3f, 1.0e-4f);
    EXPECT_NEAR(camera.Pitch, -0.35f, 1.0e-4f);
    const float yaw = glm::radians(camera.Yaw);
    const float pitch = glm::radians(camera.Pitch);
    const glm::vec3 expectedFront(
        glm::cos(yaw) * glm::cos(pitch),
        glm::sin(pitch),
        glm::sin(yaw) * glm::cos(pitch));
    expectVec3Near(camera.Front, expectedFront);
    EXPECT_NEAR(glm::length(camera.Front), 1.0f, 1.0e-5f);
}

TEST(PlayerControlsTest, MouseHorizontalMovementRotatesBasisAroundYAxis)
{
    playerCamera camera;
    camera.MouseSensitivity = 1.0f;

    camera.ProcessMouseMovement(90.0f, 0.0f);

    EXPECT_FLOAT_EQ(camera.Yaw, 0.0f);
    EXPECT_FLOAT_EQ(camera.Pitch, 0.0f);
    expectVec3Near(camera.Front, glm::vec3(1.0f, 0.0f, 0.0f));
    expectVec3Near(camera.Right, glm::vec3(0.0f, 0.0f, 1.0f));
    expectVec3Near(camera.Up, glm::vec3(0.0f, 1.0f, 0.0f));

    camera.ProcessMouseMovement(-180.0f, 0.0f);

    EXPECT_FLOAT_EQ(camera.Yaw, -180.0f);
    expectVec3Near(camera.Front, glm::vec3(-1.0f, 0.0f, 0.0f));
    expectVec3Near(camera.Right, glm::vec3(0.0f, 0.0f, -1.0f));
    expectVec3Near(camera.Up, glm::vec3(0.0f, 1.0f, 0.0f));
}

TEST(PlayerControlsTest, MouseVerticalMovementTiltsFrontAndUp)
{
    playerCamera camera;
    camera.MouseSensitivity = 1.0f;

    camera.ProcessMouseMovement(0.0f, 30.0f);

    EXPECT_FLOAT_EQ(camera.Yaw, -90.0f);
    EXPECT_FLOAT_EQ(camera.Pitch, 30.0f);
    expectVec3Near(camera.Front, glm::vec3(0.0f, 0.5f, -0.8660254f));
    expectVec3Near(camera.Right, glm::vec3(1.0f, 0.0f, 0.0f));
    expectVec3Near(camera.Up, glm::vec3(0.0f, 0.8660254f, 0.5f));

    camera.ProcessMouseMovement(0.0f, -60.0f);

    EXPECT_FLOAT_EQ(camera.Pitch, -30.0f);
    expectVec3Near(camera.Front, glm::vec3(0.0f, -0.5f, -0.8660254f));
    expectVec3Near(camera.Up, glm::vec3(0.0f, 0.8660254f, -0.5f));
}

TEST(PlayerControlsTest, PitchIsClampedAtBothLimits)
{
    playerCamera camera;

    camera.ProcessMouseMovement(0.0f, 100000.0f);

    EXPECT_FLOAT_EQ(camera.Pitch, 89.0f);
    EXPECT_NEAR(camera.Front.y, std::sin(glm::radians(89.0f)), 1.0e-4f);
    expectVec3Near(camera.Right, glm::vec3(1.0f, 0.0f, 0.0f));
    EXPECT_NEAR(glm::length(camera.Up), 1.0f, 1.0e-5f);
    EXPECT_FLOAT_EQ(camera.Yaw, -90.0f);

    camera.ProcessMouseMovement(0.0f, -100000.0f);

    EXPECT_FLOAT_EQ(camera.Pitch, -89.0f);
    EXPECT_NEAR(camera.Front.y, -std::sin(glm::radians(89.0f)), 1.0e-4f);
    EXPECT_FLOAT_EQ(camera.Yaw, -90.0f);
    EXPECT_NEAR(glm::length(camera.Front), 1.0f, 1.0e-5f);
}

TEST(PlayerControlsTest, UnconstrainedPitchCanPassTheClamp)
{
    playerCamera camera;

    camera.ProcessMouseMovement(0.0f, 2000.0f, false);

    EXPECT_NEAR(camera.Pitch, 140.0f, 1.0e-3f);
    EXPECT_NEAR(camera.Front.y, std::sin(glm::radians(140.0f)), 1.0e-4f);
    EXPECT_NEAR(camera.Front.z, -std::cos(glm::radians(140.0f)), 1.0e-4f);
    EXPECT_NEAR(glm::length(camera.Up), 1.0f, 1.0e-5f);

    camera.ProcessMouseMovement(0.0f, 2000.0f, true);

    EXPECT_FLOAT_EQ(camera.Pitch, 89.0f);
    EXPECT_NEAR(glm::length(camera.Right), 1.0f, 1.0e-5f);
}

TEST(PlayerControlsTest, ScrollAdjustsZoomAndClampsBetweenOneAndFortyFive)
{
    playerCamera camera;
    camera.Zoom = 20.0f;

    camera.ProcessMouseScroll(5.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 15.0f);
    camera.ProcessMouseScroll(-10.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 25.0f);
    camera.ProcessMouseScroll(1000.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 1.0f);
    camera.ProcessMouseScroll(-1000.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 45.0f);
    camera.ProcessMouseScroll(-1.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 45.0f);

    expectVec3Near(camera.Front, glm::vec3(0.0f, 0.0f, -1.0f));
    expectVec3Near(camera.Right, glm::vec3(1.0f, 0.0f, 0.0f));
    expectVec3Near(camera.Up, glm::vec3(0.0f, 1.0f, 0.0f));
    EXPECT_FLOAT_EQ(camera.Yaw, -90.0f);
    EXPECT_FLOAT_EQ(camera.Pitch, 0.0f);
}

TEST(PlayerControlsTest, ViewMatrixPlacesCameraAtOriginAndFrontAtNegativeZ)
{
    playerCamera origin;
    const glm::mat4 identity = origin.GetViewMatrix();
    for (int column = 0; column < 4; ++column)
    {
        for (int row = 0; row < 4; ++row)
        {
            const float expected = (column == row) ? 1.0f : 0.0f;
            EXPECT_NEAR(identity[column][row], expected, 1.0e-4f);
        }
    }

    playerCamera moved(glm::vec3(1.0f, 2.0f, 3.0f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, 0.0f);
    const glm::mat4 view = moved.GetViewMatrix();
    const glm::vec4 cameraSpaceOrigin = view * glm::vec4(moved.Position, 1.0f);
    EXPECT_NEAR(cameraSpaceOrigin.x, 0.0f, 1.0e-4f);
    EXPECT_NEAR(cameraSpaceOrigin.y, 0.0f, 1.0e-4f);
    EXPECT_NEAR(cameraSpaceOrigin.z, 0.0f, 1.0e-4f);
    const glm::vec4 cameraSpaceAhead = view * glm::vec4(moved.Position + moved.Front, 1.0f);
    EXPECT_NEAR(cameraSpaceAhead.x, 0.0f, 1.0e-4f);
    EXPECT_NEAR(cameraSpaceAhead.y, 0.0f, 1.0e-4f);
    EXPECT_NEAR(cameraSpaceAhead.z, -1.0f, 1.0e-4f);
    const glm::vec4 cameraSpaceRight = view * glm::vec4(moved.Position + moved.Right, 1.0f);
    EXPECT_NEAR(cameraSpaceRight.x, 1.0f, 1.0e-4f);
    EXPECT_NEAR(cameraSpaceRight.y, 0.0f, 1.0e-4f);
    EXPECT_NEAR(cameraSpaceRight.z, 0.0f, 1.0e-4f);
}

TEST(PlayerControlsTest, ViewMatrixTracksUpdatedYaw)
{
    playerCamera camera;
    camera.MouseSensitivity = 1.0f;
    camera.ProcessMouseMovement(90.0f, 0.0f);
    ASSERT_FLOAT_EQ(camera.Yaw, 0.0f);

    const glm::mat4 view = camera.GetViewMatrix();
    const glm::vec4 ahead = view * glm::vec4(5.0f, 0.0f, 0.0f, 1.0f);
    EXPECT_NEAR(ahead.x, 0.0f, 1.0e-4f);
    EXPECT_NEAR(ahead.y, 0.0f, 1.0e-4f);
    EXPECT_NEAR(ahead.z, -5.0f, 1.0e-4f);
    const glm::vec4 rightAndBehind = view * glm::vec4(1.0f, 1.0f, -2.0f, 1.0f);
    EXPECT_NEAR(rightAndBehind.x, -2.0f, 1.0e-4f);
    EXPECT_NEAR(rightAndBehind.y, 1.0f, 1.0e-4f);
    EXPECT_NEAR(rightAndBehind.z, -1.0f, 1.0e-4f);
}

TEST(PlayerControlsTest, UpperFloorRoomsAndHallFallback)
{
    playerCamera camera;
    struct Case
    {
        float x;
        float y;
        float z;
        ROOMTAG expected;
    };
    const Case cases[] = {
        {5.0f, 1.6f, -7.0f, ROOMTAG::CORRIDOR},
        {5.0f, 1.6f, -3.0f, ROOMTAG::LIVINGROOM},
        {10.0f, 1.6f, -3.0f, ROOMTAG::KITCHEN},
        {5.0f, 1.6f, 0.0f, ROOMTAG::BEDROOM},
        {9.5f, 1.6f, 0.0f, ROOMTAG::BATHROOM},
        {12.5f, 1.6f, 0.0f, ROOMTAG::UNILITYROOM},
        {0.1f, 1.6f, -3.0f, ROOMTAG::HALL},
        {14.0f, 1.6f, 0.0f, ROOMTAG::HALL},
        {10.0f, 1.6f, -7.0f, ROOMTAG::CORRIDOR},
        {15.0f, 1.6f, -7.0f, ROOMTAG::HALL},
    };

    for (const Case& item : cases)
    {
        EXPECT_EQ(classifyAt(camera, item.x, item.y, item.z), item.expected)
            << "position (" << item.x << ", " << item.y << ", " << item.z << ")";
    }
}

TEST(PlayerControlsTest, UpperFloorClassificationRespectsZoneBoundaries)
{
    playerCamera camera;

    EXPECT_EQ(classifyAt(camera, 5.0f, 1.6f, -7.66f), ROOMTAG::CORRIDOR);
    EXPECT_EQ(classifyAt(camera, 5.0f, 1.6f, -7.67f), ROOMTAG::BEDROOM);
    EXPECT_EQ(classifyAt(camera, 5.0f, 1.6f, -6.33f), ROOMTAG::CORRIDOR);
    EXPECT_EQ(classifyAt(camera, 5.0f, 1.6f, -6.32f), ROOMTAG::LIVINGROOM);
    EXPECT_EQ(classifyAt(camera, 5.0f, 1.6f, -0.33f), ROOMTAG::LIVINGROOM);
    EXPECT_EQ(classifyAt(camera, 5.0f, 1.6f, -0.32f), ROOMTAG::BEDROOM);
    EXPECT_EQ(classifyAt(camera, 8.674f, 1.6f, -3.0f), ROOMTAG::LIVINGROOM);
    EXPECT_EQ(classifyAt(camera, 8.6741f, 1.6f, -3.0f), ROOMTAG::KITCHEN);
    EXPECT_EQ(classifyAt(camera, 8.3301f, 1.6f, 0.0f), ROOMTAG::BEDROOM);
    EXPECT_EQ(classifyAt(camera, 8.3302f, 1.6f, 0.0f), ROOMTAG::BATHROOM);
    EXPECT_EQ(classifyAt(camera, 11.671f, 1.6f, 0.0f), ROOMTAG::BATHROOM);
    EXPECT_EQ(classifyAt(camera, 11.6712f, 1.6f, 0.0f), ROOMTAG::UNILITYROOM);
    EXPECT_EQ(classifyAt(camera, 5.0f, 3.7f, 0.0f), ROOMTAG::BEDROOM);
    EXPECT_EQ(classifyAt(camera, 5.0f, 3.71f, 0.0f), ROOMTAG::OUTOFMAP);
    EXPECT_EQ(classifyAt(camera, 5.0f, -1.0f, -3.0f), ROOMTAG::BSMT_MAINHALL);
    EXPECT_EQ(classifyAt(camera, 5.0f, -3.0f, -3.0f), ROOMTAG::OUTOFMAP);
}

TEST(PlayerControlsTest, BasementRoomsFollowZoneAndXRange)
{
    playerCamera camera;

    EXPECT_EQ(classifyAt(camera, 5.0f, -2.0f, -3.0f), ROOMTAG::BSMT_MAINHALL);
    EXPECT_EQ(classifyAt(camera, 5.0f, -2.0f, -7.5f), ROOMTAG::BSMT_CORRIDOR);
    EXPECT_EQ(classifyAt(camera, 5.0f, -2.0f, -8.0f), ROOMTAG::BSMT_CORRIDOR);
    EXPECT_EQ(classifyAt(camera, 5.0f, -2.0f, -10.0f), ROOMTAG::BSMT_STORAGE);
    EXPECT_EQ(classifyAt(camera, 10.0f, -2.0f, -10.0f), ROOMTAG::BSMT_WORKSHOP);
    EXPECT_EQ(classifyAt(camera, 0.1f, -2.0f, -10.0f), ROOMTAG::BSMT_ELEC);
    EXPECT_EQ(classifyAt(camera, 15.0f, -2.0f, -10.0f), ROOMTAG::BSMT_ELEC);
}

TEST(PlayerControlsTest, BasementBoundariesAndStaleFallback)
{
    playerCamera camera;

    EXPECT_EQ(classifyAt(camera, 5.0f, -2.0f, -8.5f), ROOMTAG::BSMT_STORAGE);
    EXPECT_EQ(classifyAt(camera, 10.0f, -2.0f, -8.5f), ROOMTAG::BSMT_WORKSHOP);
    EXPECT_EQ(classifyAt(camera, 5.0f, -2.0f, -8.4f), ROOMTAG::BSMT_CORRIDOR);
    EXPECT_EQ(classifyAt(camera, 5.0f, -2.0f, -7.37f), ROOMTAG::BSMT_CORRIDOR);
    EXPECT_EQ(classifyAt(camera, 5.0f, -2.0f, -7.36f), ROOMTAG::BSMT_MAINHALL);
    EXPECT_EQ(classifyAt(camera, 5.0f, -2.0f, -0.27f), ROOMTAG::BSMT_MAINHALL);

    camera.room = ROOMTAG::OUTDOOR;
    EXPECT_EQ(classifyAt(camera, 5.0f, -2.0f, 0.0f), ROOMTAG::OUTDOOR);
    camera.room = ROOMTAG::HALL;
    EXPECT_EQ(classifyAt(camera, 5.0f, -2.0f, -0.26f), ROOMTAG::HALL);
    EXPECT_EQ(classifyAt(camera, 5.0f, -2.999f, -3.0f), ROOMTAG::BSMT_MAINHALL);
}

TEST(PlayerControlsTest, BLOCKED_SprintRequestedButNoSprintApiExists)
{
    GTEST_SKIP() << "BLOCKED: playerCamera exposes no sprint state, key modifier, or speed selection; "
                    "sprint movement can only be exercised through the engine input path, which this suite does not run.";
}

TEST(PlayerControlsTest, BLOCKED_JumpRequestedButNoJumpApiExists)
{
    GTEST_SKIP() << "BLOCKED: playerCamera exposes no vertical velocity, jump, or gravity handling; "
                    "jump behaviour lives in the engine and is not exercised by these camera unit tests.";
}
