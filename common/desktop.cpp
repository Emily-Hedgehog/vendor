#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "desktop.h"
#include <filesystem>


void desktop::prepare(int argc, char** argv) {
    smoke = argc > 1 && std::string(argv[1]) == "--smoke-test";
    std::wstring path(32768, L'\0');
    DWORD n = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
    if (!n || n >= path.size()) throw std::runtime_error("Cannot locate executable");
    path.resize(n);
    std::filesystem::current_path(std::filesystem::path(path).parent_path());
    glfwSetErrorCallback([](int code, const char* msg) {
        std::cerr << "ERROR::GLFW " << code << " " << msg << std::endl;
    });
}
