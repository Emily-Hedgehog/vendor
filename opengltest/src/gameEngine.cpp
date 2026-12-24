#include<gameEngine.h>

void gameEngine::togglePause()
{
    paused = !paused;
    clock.remainder = 0.0;
    loader->phymachine.player->jumpRequested = false;
    if (!desktop::smoke)
        glfwSetInputMode(window, GLFW_CURSOR, paused ? GLFW_CURSOR_NORMAL : GLFW_CURSOR_DISABLED);
    firstMouse = true;
    lastFrame = glfwGetTime();
    deltaTime = 0.0f;
}

void gameEngine::presentScene(int width, int height)
{
    glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneFBO);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBlitFramebuffer(0, 0, SCR_WIDTH, SCR_HEIGHT, 0, 0, width, height,
                      GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
}

void gameEngine::drawPausePanel(int width, int height)
{
    glEnable(GL_SCISSOR_TEST);
    glScissor(width / 3, height * 2 / 5, width / 3, height / 5);
    glClearColor(0.035f, 0.055f, 0.075f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);

    const auto centered = [this](const std::string& label, float y, float scale, glm::vec3 color) {
        float span = 0.0f;
        for (char ch : label)
            span += (textrender->dictionary.at(ch).Advance >> 6) * scale;
        text(label, (SCR_WIDTH - span) * 0.5f, y, scale, color);
    };
    centered("PAUSED", SCR_HEIGHT * 0.5f + 12.0f, 1.5f, {0.95f, 0.83f, 0.55f});
    centered("[P] Resume       [Esc] Quit", SCR_HEIGHT * 0.5f - 60.0f, 0.75f, {0.95f, 0.96f, 1.0f});
}

void gameEngine::high_level_processInput(GLFWwindow *window)
{
    Keypressedthismoment.reset();
    Keyreleasedthismoment.reset();


    for (int key = GLFW_KEY_SPACE; key <= GLFW_KEY_LAST; ++key)
    {
        bool down = glfwGetKey(window, key) == GLFW_PRESS;
        if (down)
        {
            if (!Keypressed[key])
                Keypressedthismoment[key] = 1;
            Keypressed[key] = 1;
        }
        else
        {
            if (Keypressed[key])
                Keyreleasedthismoment[key] = 1;
            Keypressed[key] = 0;
        }
    }

    if (!paused) applyMovementInput(Keypressed);
}

void gameEngine::applyMovementInput(const std::bitset<512>& keys)
{
    loader->phymachine.player->runHeld = keys[GLFW_KEY_LEFT_SHIFT] || keys[GLFW_KEY_RIGHT_SHIFT];
    const int forward = int(keys[GLFW_KEY_W]) - int(keys[GLFW_KEY_S]);
    const int strafe = int(keys[GLFW_KEY_D]) - int(keys[GLFW_KEY_A]);
    const glm::vec3 right = playercam->Right;
    const glm::vec3 front = glm::cross(playercam->WorldUp, right);
    const glm::vec3 direction = float(forward) * front + float(strafe) * right;
    playercam->movdir = (forward || strafe) ? glm::normalize(direction) : glm::vec3(0.0f);
}

void gameEngine::advancePhysics(double elapsed)
{
    const int count = clock.consume(elapsed);
    deltaTime = float(count * FixedClock::step);
    for (int i = 0; i < count; ++i)
    {
        loader->step(float(FixedClock::step));
        currentFrame += FixedClock::step;
    }
    // Mouse look can change even on a render frame without a physics step.
    loader->getRay(*playercam);
}

// glfw: whenever the window size changed (by OS or user resize) this callback function executes
// ---------------------------------------------------------------------------------------------
void gameEngine::framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    // make sure the viewport matches the new window dimensions; note that width and 
    // height will be significantly larger than specified on retina displays.
    glViewport(0, 0, width, height);
}

// glfw: whenever the mouse moves, this callback is called
// -------------------------------------------------------
void gameEngine::mouse_callback(GLFWwindow* window, double xposIn, double yposIn)
{
    if (paused) return;
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    if (firstMouse)
    {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos; // reversed since y-coordinates go from bottom to top

    lastX = xpos;
    lastY = ypos;

    camera.ProcessMouseMovement(xoffset, yoffset);
}

void gameEngine::mouse_callback_p(GLFWwindow* window, double xposIn, double yposIn)
{
    if (paused) return;
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    if (firstMouse)
    {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos; // reversed since y-coordinates go from bottom to top

    lastX = xpos;
    lastY = ypos;

    playercam->ProcessMouseMovement(xoffset, yoffset);
}

// glfw: whenever the mouse scroll wheel scrolls, this callback is called
// ----------------------------------------------------------------------
void gameEngine::scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    if (paused) return;
    camera.ProcessMouseScroll(static_cast<float>(yoffset));
}

void gameEngine::scroll_callback_p(GLFWwindow* window, double xoffset, double yoffset)
{
    if (paused) return;
    playercam->ProcessMouseScroll(static_cast<float>(yoffset));
}

// Run after the entrance walkthrough, in the same Jolt world as the game.
void gameEngine::checkPhysics(const RayHit& entrance)
{
    auto& physics = loader->phymachine;
    auto& character = *physics.player->playerCharacter;
    constexpr double dt = FixedClock::step;
    const glm::vec3 eye(-1.25f, 1.30f, -7.0f);
    const glm::vec3 forward(1, 0, 0);
    if (entrance.status != RayStatus::Target || entrance.name != "ARCH_Door_Entrance_32" ||
        glm::abs(entrance.distance - 1.14f) > 0.03f || entrance.usable(1.0f) ||
        physics.castRay(eye, forward, 0.1f).status != RayStatus::Miss ||
        physics.castRay(eye, {0, -1, 0}, 3).status != RayStatus::Blocked ||
        physics.castRay(eye, {}, 10).status != RayStatus::Invalid)
        throw std::runtime_error("Ray classification failed");

    const auto resetPlayer = [&](float x) {
        character.SetPosition(JPH::RVec3(x, 0.55f, -7.0f));
        character.SetLinearVelocity(JPH::Vec3::sZero());
        applyMovementInput({});
        advancePhysics(dt);
    };
    FixedClock slowFrame;
    if (slowFrame.consume(dt * 0.5) != 0 || slowFrame.consume(10 * dt) != 4 ||
        slowFrame.dropped != 6 || slowFrame.consume(dt * 0.5) != 1)
        throw std::runtime_error("Physics catch-up budget failed");

    for (int fps : {30, 60, 144})
    {
        resetPlayer(eye.x);
        std::bitset<512> keys;
        keys.set(GLFW_KEY_W).set(GLFW_KEY_D);
        applyMovementInput(keys);
        const double start = currentFrame;
        for (int frame = 0; frame < fps / 6; ++frame)
            advancePhysics(1.0 / fps);
        const auto offset = getPos() - eye;
        const float expected = 0.5f / glm::sqrt(2.0f);
        if (std::abs(currentFrame - start - 10 * dt) > 1e-6 ||
            glm::abs(offset.x - expected) > 0.002f || glm::abs(offset.z - expected) > 0.002f)
            throw std::runtime_error("Diagonal motion failed at " + std::to_string(fps) + " FPS");
        keys.set(GLFW_KEY_S).set(GLFW_KEY_A);
        applyMovementInput(keys);
        const auto before = getPos();
        advancePhysics(dt);
        if (glm::distance(before, getPos()) > 0.002f)
            throw std::runtime_error("Opposite keys did not cancel");
    }

    // Close on a stationary player, then clear the doorway and let the same command finish.
    resetPlayer(-0.085f);
    const auto occupied = getPos();
    setDoorOpen(entrance.name, false);
    const auto& bodies = physics.system.GetBodyInterface();
    const auto& roots = loader->rootnode->children.at(0)->children.at(0)->children;
    const auto it = std::find_if(roots.begin(), roots.end(), [&](const auto& n) {
        return n->id == entrance.node;
    });
    if (it == roots.end()) throw std::runtime_error("Entrance binding missing");
    const auto& door = **it;
    const auto checkPose = [&]() {
        JPH::RVec3 position;
        JPH::Quat rotation;
        bodies.GetPositionAndRotation(entrance.body, position, rotation);
        const glm::quat q(rotation.GetW(), rotation.GetX(), rotation.GetY(), rotation.GetZ());
        const glm::vec3 origin(position.GetX(), position.GetY(), position.GetZ());
        if (glm::distance(origin, glm::vec3(door.modelMatrix[3])) > 0.001f ||
            glm::distance(q * forward, glm::vec3(door.modelMatrix[0])) > 0.001f)
            throw std::runtime_error("Door model and body out of sync");
    };
    const auto openAxis = glm::vec3(door.modelMatrix[0]);
    for (int i = 0; i < 150; ++i)
    {
        advancePhysics(dt);
        checkPose();
        if (glm::distance(occupied, getPos()) > 0.01f || physics.overlapsPlayer(door.id, door.modelMatrix))
        {
            std::cout << "Physics: tick " << i << " spawn " << glm::to_string(occupied)
                      << " now " << glm::to_string(getPos()) << " contact "
                      << physics.overlapsPlayer(door.id, door.modelMatrix) << " door "
                      << glm::to_string(door.modelMatrix[0]) << std::endl;
            throw std::runtime_error("Closing door clipped or displaced player");
        }
    }
    if (glm::distance(openAxis, glm::vec3(door.modelMatrix[0])) < 0.1f)
        throw std::runtime_error("Door never approached the player");
    resetPlayer(eye.x);
    for (int i = 0; i < 125; ++i)
    {
        advancePhysics(dt);
        checkPose();
    }
    const auto& closed = getFocusHit();
    if (closed.status != RayStatus::Target || closed.node != entrance.node ||
        closed.body != entrance.body || glm::abs(closed.distance - entrance.distance) > 0.002f)
        throw std::runtime_error("Door failed to resume closing");
    // The corridor photo is a thin, pickable object with a scene transform override.
    const glm::vec3 photoEye(6.55f, 2.227f, -7.55f);
    const glm::vec3 towardWall(0, 0, -1);
    const auto photo = physics.castRay(photoEye, towardWall, 0.5f);
    if (photo.status != RayStatus::Target || photo.name != "PROP_Corridor_Photo_3_147")
        throw std::runtime_error("Photo binding missing");
    loader->setShowState(photo.name, true);
    advancePhysics(dt);
    if (bodies.IsAdded(photo.body) || physics.castRay(photoEye, towardWall, 0.5f).node == photo.node)
        throw std::runtime_error("Hidden item still blocks rays");
    loader->setShowState(photo.name, false);
    advancePhysics(dt);
    const auto restored = physics.castRay(photoEye, towardWall, 0.5f);
    if (restored.node != photo.node || restored.body != photo.body)
        throw std::runtime_error("Restored item lost binding");
    std::cout << "Physics: rays, 30/60/144 FPS, opposing keys, door safety and sync OK" << std::endl;
}
