#include<gameEngine.h>

void gameEngine::high_level_processInput(GLFWwindow *window)
{
    Keypressedthismoment.reset();
    Keyreleasedthismoment.reset();

    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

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

    applyMovementInput(Keypressed);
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
    camera.ProcessMouseScroll(static_cast<float>(yoffset));
}

void gameEngine::scroll_callback_p(GLFWwindow* window, double xoffset, double yoffset)
{
    playercam->ProcessMouseScroll(static_cast<float>(yoffset));
}


