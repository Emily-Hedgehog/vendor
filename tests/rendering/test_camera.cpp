#include <gtest/gtest.h>

#include "qa_support.h"

#include "playercamera.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <limits>

// playerCamera is entirely header-inline and never enters glad for construction,
// matrix math, input handling or its room classification helper. No GL context
// is started here; projection matrices are not part of the class API.
namespace {

void expectVec(const glm::vec3& value, float x, float y, float z, float eps = 1e-4f)
{
    EXPECT_NEAR(value.x, x, eps);
    EXPECT_NEAR(value.y, y, eps);
    EXPECT_NEAR(value.z, z, eps);
}

playerCamera cameraAt(float x, float y, float z)
{
    playerCamera camera;
    camera.Position = glm::vec3(x, y, z);
    camera.updateCameraPosition();
    return camera;
}

} // namespace

TEST(Camera, DefaultConstructorSetsStandardBasisAndOptions)
{
    playerCamera camera;
    EXPECT_TRUE(camera.Position == glm::vec3(0.0f));
    EXPECT_TRUE(camera.WorldUp == glm::vec3(0.0f, 1.0f, 0.0f));
    EXPECT_FLOAT_EQ(camera.Yaw, -90.0f);
    EXPECT_FLOAT_EQ(camera.Pitch, 0.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 45.0f);
    EXPECT_FLOAT_EQ(camera.MovementSpeed, 2.5f);
    EXPECT_FLOAT_EQ(camera.MouseSensitivity, 0.07f);
    expectVec(camera.Front, 0.0f, 0.0f, -1.0f);
    expectVec(camera.Right, 1.0f, 0.0f, 0.0f);
    expectVec(camera.Up, 0.0f, 1.0f, 0.0f);
    EXPECT_TRUE(camera.getDir() == glm::vec3(0.0f));
    EXPECT_EQ(camera.room, ROOMTAG::OUTDOOR);
}

TEST(Camera, VectorConstructorAppliesPositionAndEulerAngles)
{
    playerCamera camera(glm::vec3(1.0f, 2.0f, 3.0f), glm::vec3(0.0f, 1.0f, 0.0f),
                        0.0f, 0.0f);
    EXPECT_TRUE(camera.Position == glm::vec3(1.0f, 2.0f, 3.0f));
    EXPECT_TRUE(camera.WorldUp == glm::vec3(0.0f, 1.0f, 0.0f));
    EXPECT_FLOAT_EQ(camera.Yaw, 0.0f);
    EXPECT_FLOAT_EQ(camera.Pitch, 0.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 45.0f);
    expectVec(camera.Front, 1.0f, 0.0f, 0.0f);
    expectVec(camera.Right, 0.0f, 0.0f, 1.0f);
    expectVec(camera.Up, 0.0f, 1.0f, 0.0f);
}

TEST(Camera, ScalarConstructorMatchesVectorConstructor)
{
    playerCamera scalar(1.0f, 2.0f, 3.0f, 0.0f, 1.0f, 0.0f, 30.0f, -15.0f);
    playerCamera vector(glm::vec3(1.0f, 2.0f, 3.0f), glm::vec3(0.0f, 1.0f, 0.0f),
                        30.0f, -15.0f);
    EXPECT_TRUE(scalar.Position == vector.Position);
    EXPECT_TRUE(scalar.WorldUp == vector.WorldUp);
    EXPECT_TRUE(scalar.Front == vector.Front);
    EXPECT_TRUE(scalar.Right == vector.Right);
    EXPECT_TRUE(scalar.Up == vector.Up);
    EXPECT_FLOAT_EQ(scalar.Yaw, vector.Yaw);
    EXPECT_FLOAT_EQ(scalar.Pitch, vector.Pitch);
    EXPECT_FLOAT_EQ(scalar.Zoom, vector.Zoom);
    EXPECT_FLOAT_EQ(scalar.MovementSpeed, vector.MovementSpeed);
    EXPECT_FLOAT_EQ(scalar.MouseSensitivity, vector.MouseSensitivity);
}

TEST(Camera, DefaultViewMatrixIsIdentityLookingDownNegativeZ)
{
    const playerCamera camera;
    const glm::mat4 view = camera.GetViewMatrix();
    const glm::mat4 expected = glm::lookAt(camera.Position, camera.Position + camera.Front,
                                           camera.Up);
    EXPECT_TRUE(view == expected);
    const glm::vec4 origin = view * glm::vec4(camera.Position, 1.0f);
    EXPECT_NEAR(origin.x, 0.0f, 1e-5f);
    EXPECT_NEAR(origin.y, 0.0f, 1e-5f);
    EXPECT_NEAR(origin.z, 0.0f, 1e-5f);
    EXPECT_NEAR(origin.w, 1.0f, 1e-5f);
    const glm::vec4 ahead = view * glm::vec4(camera.Position + camera.Front, 1.0f);
    EXPECT_NEAR(ahead.x, 0.0f, 1e-5f);
    EXPECT_NEAR(ahead.y, 0.0f, 1e-5f);
    EXPECT_NEAR(ahead.z, -1.0f, 1e-5f);
    EXPECT_NEAR(ahead.w, 1.0f, 1e-5f);
}

TEST(Camera, RotatedViewMatrixMapsFrontAndRightAsExpected)
{
    playerCamera camera(glm::vec3(3.0f, 1.5f, -2.0f), glm::vec3(0.0f, 1.0f, 0.0f),
                        30.0f, -15.0f);
    const glm::mat4 view = camera.GetViewMatrix();
    const glm::mat4 expected = glm::lookAt(camera.Position, camera.Position + camera.Front,
                                           camera.Up);
    EXPECT_TRUE(view == expected);

    const glm::vec4 ahead =
        view * glm::vec4(camera.Position + camera.Front * 4.0f, 1.0f);
    EXPECT_NEAR(ahead.x, 0.0f, 1e-4f);
    EXPECT_NEAR(ahead.y, 0.0f, 1e-4f);
    EXPECT_NEAR(ahead.z, -4.0f, 1e-4f);
    EXPECT_NEAR(ahead.w, 1.0f, 1e-4f);

    const glm::vec4 side =
        view * glm::vec4(camera.Position + camera.Right * 2.0f, 1.0f);
    EXPECT_NEAR(side.x, 2.0f, 1e-4f);
    EXPECT_NEAR(side.y, 0.0f, 1e-4f);
    EXPECT_NEAR(side.z, 0.0f, 1e-4f);
    EXPECT_NEAR(side.w, 1.0f, 1e-4f);
}

TEST(Camera, YawControlsFrontInHorizontalPlane)
{
    playerCamera camera;
    camera.Pitch = 0.0f;

    camera.Yaw = 0.0f;
    camera.ProcessMouseMovement(0.0f, 0.0f);
    expectVec(camera.Front, 1.0f, 0.0f, 0.0f);
    expectVec(camera.Right, 0.0f, 0.0f, 1.0f);
    expectVec(camera.Up, 0.0f, 1.0f, 0.0f);

    camera.Yaw = 90.0f;
    camera.ProcessMouseMovement(0.0f, 0.0f);
    expectVec(camera.Front, 0.0f, 0.0f, 1.0f);
    expectVec(camera.Right, -1.0f, 0.0f, 0.0f);

    camera.Yaw = 180.0f;
    camera.ProcessMouseMovement(0.0f, 0.0f);
    expectVec(camera.Front, -1.0f, 0.0f, 0.0f);
    EXPECT_NEAR(glm::length(camera.Front), 1.0f, 1e-5f);
}

TEST(Camera, PitchTiltsFrontAndKeepsBasisOrthonormal)
{
    playerCamera camera;
    camera.Yaw = -90.0f;
    camera.Pitch = 30.0f;
    camera.ProcessMouseMovement(0.0f, 0.0f);

    expectVec(camera.Front, 0.0f, 0.5f, -0.8660254f);
    expectVec(camera.Right, 1.0f, 0.0f, 0.0f);
    expectVec(camera.Up, 0.0f, 0.8660254f, 0.5f);
    EXPECT_NEAR(glm::length(camera.Front), 1.0f, 1e-5f);
    EXPECT_NEAR(glm::length(camera.Right), 1.0f, 1e-5f);
    EXPECT_NEAR(glm::length(camera.Up), 1.0f, 1e-5f);
    EXPECT_NEAR(glm::dot(camera.Front, camera.Right), 0.0f, 1e-5f);
    EXPECT_NEAR(glm::dot(camera.Front, camera.Up), 0.0f, 1e-5f);
    EXPECT_NEAR(glm::dot(camera.Right, camera.Up), 0.0f, 1e-5f);
}

TEST(Camera, MouseMovementScalesBySensitivityAndUpdatesVectors)
{
    playerCamera camera;
    camera.ProcessMouseMovement(10.0f, 0.0f);
    EXPECT_NEAR(camera.Yaw, -89.3f, 1e-4f);
    EXPECT_NEAR(camera.Pitch, 0.0f, 1e-6f);
    EXPECT_NEAR(camera.Front.x, std::cos(glm::radians(-89.3f)), 1e-4f);
    EXPECT_NEAR(camera.Front.y, 0.0f, 1e-5f);
    EXPECT_NEAR(camera.Front.z, std::sin(glm::radians(-89.3f)), 1e-4f);

    camera.ProcessMouseMovement(0.0f, 10.0f);
    EXPECT_NEAR(camera.Yaw, -89.3f, 1e-4f);
    EXPECT_NEAR(camera.Pitch, 0.7f, 1e-4f);
    EXPECT_NEAR(camera.Front.y, std::sin(glm::radians(0.7f)), 1e-4f);
    EXPECT_NEAR(glm::length(camera.Front), 1.0f, 1e-5f);
}

TEST(Camera, PitchIsClampedTo89DegreesWhenConstrained)
{
    playerCamera camera;
    camera.ProcessMouseMovement(0.0f, 100000.0f);
    EXPECT_FLOAT_EQ(camera.Pitch, 89.0f);
    EXPECT_NEAR(camera.Front.y, std::sin(glm::radians(89.0f)), 1e-4f);
    EXPECT_NEAR(glm::length(camera.Front), 1.0f, 1e-5f);

    camera.ProcessMouseMovement(0.0f, -100000.0f);
    EXPECT_FLOAT_EQ(camera.Pitch, -89.0f);
    EXPECT_NEAR(camera.Front.y, -std::sin(glm::radians(89.0f)), 1e-4f);
    EXPECT_NEAR(glm::length(camera.Front), 1.0f, 1e-5f);
}

TEST(Camera, UnconstrainedMouseMovementAllowsPitchBeyondLimit)
{
    playerCamera camera;
    camera.ProcessMouseMovement(0.0f, 2000.0f, GL_FALSE);
    EXPECT_NEAR(camera.Pitch, 140.0f, 1e-3f);
    EXPECT_NEAR(camera.Front.y, std::sin(glm::radians(140.0f)), 1e-4f);
    EXPECT_NEAR(glm::length(camera.Front), 1.0f, 1e-5f);
    EXPECT_NEAR(glm::length(camera.Right), 1.0f, 1e-5f);
    EXPECT_NEAR(glm::length(camera.Up), 1.0f, 1e-5f);
}

TEST(Camera, MouseScrollZoomsAndClampsToOneThrough45)
{
    playerCamera camera;
    camera.ProcessMouseScroll(-5.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 45.0f);
    camera.ProcessMouseScroll(5.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 40.0f);
    camera.ProcessMouseScroll(1000.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 1.0f);
    camera.ProcessMouseScroll(-1000.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 45.0f);
    camera.ProcessMouseScroll(300.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 1.0f);
}

TEST(Camera, MouseScrollAtBoundsStaysStable)
{
    playerCamera camera;
    camera.Zoom = 1.0f;
    camera.ProcessMouseScroll(-0.5f);
    EXPECT_FLOAT_EQ(camera.Zoom, 1.5f);
    camera.ProcessMouseScroll(0.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 1.5f);
    camera.ProcessMouseScroll(100.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 1.0f);
    camera.ProcessMouseScroll(0.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 1.0f);

    camera.Zoom = 45.0f;
    camera.ProcessMouseScroll(-0.01f);
    EXPECT_FLOAT_EQ(camera.Zoom, 45.0f);
    camera.ProcessMouseScroll(0.0f);
    EXPECT_FLOAT_EQ(camera.Zoom, 45.0f);
}

TEST(Camera, KeyboardForwardAndBackwardUseHorizontalFront)
{
    playerCamera camera(glm::vec3(4.0f, 1.0f, 4.0f), glm::vec3(0.0f, 1.0f, 0.0f),
                        0.0f, 30.0f);
    const glm::vec3 before = camera.Position;

    camera.ProcessKeyboard(FORWARD);
    expectVec(camera.getDir(), std::cos(glm::radians(30.0f)), 0.0f, 0.0f);
    EXPECT_TRUE(camera.Position == before);

    camera.ProcessKeyboard(BACKWARD);
    expectVec(camera.getDir(), -std::cos(glm::radians(30.0f)), 0.0f, 0.0f);
    EXPECT_TRUE(camera.Position == before);
}

TEST(Camera, KeyboardStrafeUsesRightVector)
{
    playerCamera camera;
    const glm::vec3 before = camera.Position;

    camera.ProcessKeyboard(RIGHT);
    expectVec(camera.getDir(), 1.0f, 0.0f, 0.0f);
    EXPECT_TRUE(camera.Position == before);

    camera.ProcessKeyboard(LEFT);
    expectVec(camera.getDir(), -1.0f, 0.0f, 0.0f);
    EXPECT_TRUE(camera.Position == before);
}

TEST(Camera, KeyboardReplacesDirectionInsteadOfAccumulating)
{
    playerCamera camera;
    camera.ProcessKeyboard(FORWARD);
    expectVec(camera.getDir(), 0.0f, 0.0f, -1.0f);

    camera.ProcessKeyboard(RIGHT);
    expectVec(camera.getDir(), 1.0f, 0.0f, 0.0f);

    camera.ProcessKeyboard(BACKWARD);
    expectVec(camera.getDir(), 0.0f, 0.0f, 1.0f);
    EXPECT_TRUE(camera.Position == glm::vec3(0.0f));
}

TEST(Camera, MouseLookDoesNotUpdateStoredMovementDirection)
{
    playerCamera camera;
    camera.ProcessKeyboard(FORWARD);
    expectVec(camera.getDir(), 0.0f, 0.0f, -1.0f);

    camera.ProcessMouseMovement(1000.0f, 0.0f);
    EXPECT_NEAR(camera.Yaw, -20.0f, 1e-3f);
    expectVec(camera.getDir(), 0.0f, 0.0f, -1.0f);

    camera.ProcessKeyboard(FORWARD);
    expectVec(camera.getDir(), std::cos(glm::radians(-20.0f)), 0.0f,
              std::sin(glm::radians(-20.0f)));
}

TEST(Camera, UpdateCameraPositionClassifiesUpperFloorRooms)
{
    EXPECT_EQ(cameraAt(5.0f, 1.6f, -7.0f).room, ROOMTAG::CORRIDOR);
    EXPECT_EQ(cameraAt(5.0f, 1.6f, -3.0f).room, ROOMTAG::LIVINGROOM);
    EXPECT_EQ(cameraAt(11.0f, 1.6f, -3.0f).room, ROOMTAG::KITCHEN);
    EXPECT_EQ(cameraAt(13.7f, 1.6f, -3.0f).room, ROOMTAG::HALL);
    EXPECT_EQ(cameraAt(4.0f, 1.6f, -9.0f).room, ROOMTAG::BEDROOM);
    EXPECT_EQ(cameraAt(10.0f, 1.6f, -9.0f).room, ROOMTAG::BATHROOM);
    EXPECT_EQ(cameraAt(12.5f, 1.6f, -9.0f).room, ROOMTAG::UNILITYROOM);
}

TEST(Camera, UpdateCameraPositionClassifiesBasementRooms)
{
    EXPECT_EQ(cameraAt(8.0f, -2.5f, -3.0f).room, ROOMTAG::BSMT_MAINHALL);
    EXPECT_EQ(cameraAt(8.0f, -2.5f, -7.5f).room, ROOMTAG::BSMT_CORRIDOR);
    EXPECT_EQ(cameraAt(5.0f, -2.5f, -10.0f).room, ROOMTAG::BSMT_STORAGE);
    EXPECT_EQ(cameraAt(11.0f, -2.5f, -10.0f).room, ROOMTAG::BSMT_WORKSHOP);
    EXPECT_EQ(cameraAt(16.0f, -2.5f, -10.0f).room, ROOMTAG::BSMT_ELEC);
}

TEST(Camera, UpdateCameraPositionUsesHeightRangesAndOutOfMap)
{
    EXPECT_EQ(cameraAt(5.0f, -1.0f, -7.5f).room, ROOMTAG::BSMT_CORRIDOR);
    EXPECT_EQ(cameraAt(5.0f, -0.999f, -7.0f).room, ROOMTAG::CORRIDOR);
    EXPECT_EQ(cameraAt(5.0f, 3.7f, -7.0f).room, ROOMTAG::CORRIDOR);
    EXPECT_EQ(cameraAt(5.0f, 3.8f, -7.0f).room, ROOMTAG::OUTOFMAP);
    EXPECT_EQ(cameraAt(5.0f, -2.99f, -3.0f).room, ROOMTAG::BSMT_MAINHALL);
    EXPECT_EQ(cameraAt(5.0f, -3.01f, -3.0f).room, ROOMTAG::OUTOFMAP);

    playerCamera camera;
    camera.Position = glm::vec3(5.0f, std::numeric_limits<float>::quiet_NaN(), -7.0f);
    camera.updateCameraPosition();
    EXPECT_EQ(camera.room, ROOMTAG::OUTOFMAP);
}

TEST(Camera, UpdateCameraPositionNearCoordinateBoundaries)
{
    EXPECT_EQ(cameraAt(5.0f, 1.6f, -7.66f).room, ROOMTAG::CORRIDOR);
    EXPECT_EQ(cameraAt(5.0f, 1.6f, -6.34f).room, ROOMTAG::CORRIDOR);
    EXPECT_EQ(cameraAt(5.0f, 1.6f, -6.32f).room, ROOMTAG::LIVINGROOM);
    EXPECT_EQ(cameraAt(5.0f, 1.6f, -0.34f).room, ROOMTAG::LIVINGROOM);
    EXPECT_EQ(cameraAt(5.0f, 1.6f, -0.32f).room, ROOMTAG::BEDROOM);

    EXPECT_EQ(cameraAt(8.674f, 1.6f, -3.0f).room, ROOMTAG::LIVINGROOM);
    EXPECT_EQ(cameraAt(8.676f, 1.6f, -3.0f).room, ROOMTAG::KITCHEN);
    EXPECT_EQ(cameraAt(13.669f, 1.6f, -3.0f).room, ROOMTAG::KITCHEN);
    EXPECT_EQ(cameraAt(13.672f, 1.6f, -3.0f).room, ROOMTAG::HALL);

    EXPECT_EQ(cameraAt(8.3301f, 1.6f, -9.0f).room, ROOMTAG::BEDROOM);
    EXPECT_EQ(cameraAt(8.331f, 1.6f, -9.0f).room, ROOMTAG::BATHROOM);
    EXPECT_EQ(cameraAt(11.671f, 1.6f, -9.0f).room, ROOMTAG::BATHROOM);
    EXPECT_EQ(cameraAt(11.672f, 1.6f, -9.0f).room, ROOMTAG::UNILITYROOM);
    EXPECT_EQ(cameraAt(13.672f, 1.6f, -9.0f).room, ROOMTAG::HALL);

    EXPECT_EQ(cameraAt(8.0f, -2.5f, -7.36f).room, ROOMTAG::BSMT_MAINHALL);
    EXPECT_EQ(cameraAt(8.0f, -2.5f, -7.38f).room, ROOMTAG::BSMT_CORRIDOR);
    EXPECT_EQ(cameraAt(5.0f, -2.5f, -8.6f).room, ROOMTAG::BSMT_STORAGE);
    EXPECT_EQ(cameraAt(5.0f, -2.5f, -8.4f).room, ROOMTAG::BSMT_CORRIDOR);
    EXPECT_EQ(cameraAt(8.87f, -2.5f, -10.0f).room, ROOMTAG::BSMT_STORAGE);
    EXPECT_EQ(cameraAt(8.871f, -2.5f, -10.0f).room, ROOMTAG::BSMT_WORKSHOP);
    EXPECT_EQ(cameraAt(14.37f, -2.5f, -10.0f).room, ROOMTAG::BSMT_WORKSHOP);
    EXPECT_EQ(cameraAt(14.371f, -2.5f, -10.0f).room, ROOMTAG::BSMT_ELEC);
}
