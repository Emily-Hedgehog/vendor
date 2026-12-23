#include<gameEngine.h>

void gameEngine::togglePause()
{
    paused = !paused;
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
    playercam->movdir = glm::vec3(0.0f);
    if (keys[GLFW_KEY_W]) playercam->ProcessKeyboard(FORWARD);
    if (keys[GLFW_KEY_S]) playercam->ProcessKeyboard(BACKWARD);
    if (keys[GLFW_KEY_A]) playercam->ProcessKeyboard(LEFT);
    if (keys[GLFW_KEY_D]) playercam->ProcessKeyboard(RIGHT);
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


