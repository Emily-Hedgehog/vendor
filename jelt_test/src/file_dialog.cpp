#define WIN32_LEAN_AND_MEAN
#define GLFW_EXPOSE_NATIVE_WIN32
#include <windows.h>
#include <commdlg.h>
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#include <filesystem>
#include <stdexcept>

namespace studio {
namespace fs=std::filesystem;
fs::path chooseFile(GLFWwindow* owner,bool save){
    wchar_t path[32768]{};
    if(save)wcscpy_s(path,L"scene.transforms.json");
    OPENFILENAMEW info{};
    info.lStructSize=sizeof(info);
    info.hwndOwner=glfwGetWin32Window(owner);
    info.lpstrTitle=save?L"保存场景变换配置":L"载入场景变换配置";
    info.lpstrFile=path;
    info.nMaxFile=32768;
    info.lpstrFilter=L"场景配置 (*.json)\0*.json\0\0";
    info.lpstrDefExt=L"json";
    info.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_EXPLORER|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(save?GetSaveFileNameW(&info):GetOpenFileNameW(&info))return fs::path(path);
    if(CommDlgExtendedError())throw std::runtime_error("Dialog failed");
    return {};
}
void replaceFile(const fs::path& tmp,const fs::path& dest){
    if(!MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Save failed");
}
}

