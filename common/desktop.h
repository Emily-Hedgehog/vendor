#pragma once
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <string>
#include <fstream>
#include <cstdlib>

namespace desktop {
inline bool smoke = false;
void prepare(int argc, char** argv);

struct Layout {
    int x, y, width, height, panel;
    Layout(bool editor, int maxWidth, int maxHeight) {
        int w, h;
        glfwGetMonitorWorkarea(glfwGetPrimaryMonitor(), &x, &y, &w, &h);
        panel = editor ? std::min(600, w * 36 / 100) : 0;
        width = std::min({maxWidth, w - panel - 72, (h - 100) * 5 / 3});
        height = std::min(maxHeight, width * 3 / 5);
        x += (w - width - panel - (editor ? 24 : 0)) / 2;
        y += (h - height) / 2 + 12;
    }
};

inline void checkFrame(GLFWwindow* window) {
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    if (width <= 0 || height <= 0) throw std::runtime_error("Empty window");
    std::vector<unsigned char> pixels(width * height * 4);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    if (auto error = glGetError())
        throw std::runtime_error("OpenGL error " + std::to_string(error));
    int changed = 0;
    for (size_t i = 4; i < pixels.size(); i += 4)
        if (pixels[i] != pixels[0] || pixels[i+1] != pixels[1] || pixels[i+2] != pixels[2]) ++changed;
    if (std::getenv("VENDOR_TEST_CAPTURE")) {
        static int index = 0;
        std::ofstream out("frame" + std::to_string(++index) + ".ppm", std::ios::binary);
        out << "P6\n" << width << " " << height << "\n255\n";
        for (int y = height-1; y >= 0; --y)
            for (int x = 0; x < width; ++x)
                out.write(reinterpret_cast<char*>(&pixels[(y*width+x)*4]),3);
    }
    if (changed < width * height / 200) throw std::runtime_error("Blank render");
    std::cout << "Frame OK: " << width << "x" << height << ", " << changed
              << " non-background pixels, " << glGetString(GL_RENDERER) << std::endl;
}
}
