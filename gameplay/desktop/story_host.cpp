#include "story_host.h"
#include <windows.h>
#include <wrl.h>
#include <WebView2.h>
#include <WebView2EnvironmentOptions.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <utility>
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Callback;

namespace story {
namespace {
std::wstring wide(const std::string& text) {
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), (int)text.size(), nullptr, 0);
    std::wstring result(n, 0);
    if(n) MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), result.data(), n);
    return result;
}
std::string resource(const char* path) {
    std::ifstream in(path, std::ios::binary);
    if(!in) throw std::runtime_error(std::string("Missing story asset: ") + path);
    return {std::istreambuf_iterator<char>(in), {}};
}
}
struct Host::Window {
    HWND hwnd{}, scene{};
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> page;
    bool play=false, quit=false, shown=false, leave=false, success=false, failed=false;
    const bool test;
    std::string state, config;
    std::wstring pendingTestRecording;
    std::wstring url=L"https://oldhouse.example/index.html?native";
    explicit Window(bool check):test(check) {
        if(test) url+=L"&test";
        config="{\"op\":\"config\",\"items\":"+resource("resources/clues/catalog.json")+
            ",\"repairs\":"+resource("resources/clues/repairs.json")+"}";
        if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))
            throw std::runtime_error("Unable to initialize the Windows story UI");
    }
    ~Window() {
        if(controller) controller->Close();
        page.Reset(); controller.Reset();
        if(hwnd) DestroyWindow(hwnd);
        CoUninitialize();
    }
    void fail(HRESULT hr) {
        std::cerr<<"Story UI error "<<std::hex<<hr<<std::dec<<std::endl;
        failed=quit=true;
        if(!test) MessageBoxW(hwnd,L"无法载入本地界面。请检查 WebView2 运行时及游戏资源。可使用 --direct 直接启动场景。",L"旧宅",MB_OK|MB_ICONERROR);
        PostMessageW(hwnd,WM_NULL,0,0);
    }
    void resize() {
        RECT r{};
        if(controller && GetClientRect(hwnd,&r)) controller->put_Bounds(r);
    }
    void show() {
        if(!shown) {
            scene=GetActiveWindow();
            if(scene==hwnd) scene=nullptr;
            shown=true;
        }
        ShowWindow(hwnd,SW_SHOW);
        SetForegroundWindow(hwnd);
        if(controller) {
            controller->put_IsVisible(TRUE);
            controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
        }
    }
    void hide() {
        shown=false;
        controller->put_IsVisible(FALSE);
        ShowWindow(hwnd,SW_HIDE);
        if(scene && IsWindow(scene)) SetForegroundWindow(scene);
        scene=nullptr;
    }
    void send(const std::string& message) {
        const auto hr=page->PostWebMessageAsJson(wide(message).c_str());
        if(FAILED(hr)) fail(hr);
    }
    void receive(const std::wstring& msg) {
        if(msg==L"ready") {
            send(config);
        } else if(msg==L"loaded") {
            KillTimer(hwnd,1);
            if(test) std::cout<<"Story UI ready"<<std::endl;
        } else if(msg==L"home") {
            leave=true;
        } else if(msg==L"resume" && shown) {
            hide();
        } else if(msg.rfind(L"play:",0)==0 && msg.size()<65536 && shown) {
            const int length=static_cast<int>(msg.size()-5);
            int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,msg.data()+5,length,nullptr,0,nullptr,nullptr);
            if(!size) { fail(E_INVALIDARG); return; }
            state.resize(size);
            WideCharToMultiByte(CP_UTF8,0,msg.data()+5,length,state.data(),size,nullptr,nullptr);
            play=leave=true;
            hide();
        } else if(test && msg.rfind(L"playing:",0)==0) {
            if(shown || pendingTestRecording.empty() || msg.substr(8)!=pendingTestRecording) {
                fail(E_FAIL);
                return;
            }
            std::wcout<<L"Autoplay verified: "<<pendingTestRecording<<std::endl;
            pendingTestRecording.clear();
        } else if(test && msg==L"passed") {
            quit=success=true;
        } else if(msg.rfind(L"error:",0)==0) {
            std::wcerr<<msg<<std::endl;
            fail(E_FAIL);
        }
    }
    HRESULT attach(ICoreWebView2Controller* c) {
        controller=c;
        resize();
        HRESULT hr=c->get_CoreWebView2(&page);
        if(FAILED(hr)) return hr;
        ComPtr<ICoreWebView2_3> local;
        if(FAILED(hr=page.As(&local))) return hr;
        const auto root=std::filesystem::absolute("../gameplay/story").lexically_normal();
        const auto clues=std::filesystem::absolute("resources/clues");
        if(FAILED(hr=local->SetVirtualHostNameToFolderMapping(L"oldhouse.example",root.c_str(),
            COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY_CORS))) return hr;
        if(FAILED(hr=local->SetVirtualHostNameToFolderMapping(L"assets.example",clues.c_str(),
            COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY_CORS))) return hr;
        ComPtr<ICoreWebView2Settings> settings;
        if(SUCCEEDED(page->get_Settings(&settings))) {
            settings->put_AreDefaultContextMenusEnabled(FALSE);
            ComPtr<ICoreWebView2Settings3> keys;
            if(SUCCEEDED(settings.As(&keys))) keys->put_AreBrowserAcceleratorKeysEnabled(FALSE);
            settings->put_IsStatusBarEnabled(FALSE);
        }
        EventRegistrationToken token{};
        page->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
            [this](auto*,ICoreWebView2NavigationStartingEventArgs* a)->HRESULT{
                LPWSTR uri=nullptr; a->get_Uri(&uri);
                if(!uri || url!=uri) a->put_Cancel(TRUE);
                CoTaskMemFree(uri);
                return S_OK;
            }).Get(),&token);
        page->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>(
            [](auto*,ICoreWebView2NewWindowRequestedEventArgs* a)->HRESULT{
                return a->put_Handled(TRUE);
            }).Get(),&token);
        if(FAILED(hr=page->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>(
            [this](auto*,ICoreWebView2WebMessageReceivedEventArgs* a)->HRESULT {
                LPWSTR source=nullptr, message=nullptr;
                a->get_Source(&source);
                if(source && url==source && SUCCEEDED(a->TryGetWebMessageAsString(&message)) && message)
                    receive(message);
                CoTaskMemFree(source); CoTaskMemFree(message);
                return S_OK;
            }).Get(),&token))) return hr;
        return page->Navigate(url.c_str());
    }
    static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
        auto self=reinterpret_cast<Window*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(self) {
            if(msg==WM_SIZE) self->resize();
            if(msg==WM_CLOSE){ self->quit=true; return 0; }
            if(msg==WM_TIMER && (wp==1 || wp==2)) {
                KillTimer(h,wp); self->fail(HRESULT_FROM_WIN32(ERROR_TIMEOUT)); return 0;
            }
        }
        return DefWindowProcW(h,msg,wp,lp);
    }
    void open() {
        WNDCLASSW cls{};
        cls.lpfnWndProc=proc; cls.hInstance=GetModuleHandleW(nullptr);
        cls.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
        cls.hbrBackground=(HBRUSH)GetStockObject(BLACK_BRUSH);
        cls.lpszClassName=L"OldHouseStory";
        RegisterClassW(&cls);
        RECT r{}; SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);
        const int w=(r.right-r.left)*9/10,h=(r.bottom-r.top)*9/10;
        hwnd=CreateWindowW(cls.lpszClassName,L"旧宅　/　记忆采集计划",WS_OVERLAPPEDWINDOW,
            r.left+w/18,r.top+h/18,w,h,nullptr,nullptr,cls.hInstance,nullptr);
        if(!hwnd) throw std::runtime_error("Cannot create story window");
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(this));
        SetTimer(hwnd,1,30000,nullptr);
        if(test) SetTimer(hwnd,2,120000,nullptr);
        const auto home=_wgetenv(L"LOCALAPPDATA");
        if(!home) throw std::runtime_error("Missing Windows user profile");
        const auto profile=std::filesystem::path(home)/L"VendorOldHouse"/
            (test?L"TestView":L"StoryView");
        std::filesystem::create_directories(profile);
        // The player repairs props in the 3D window. Those key presses are not
        // DOM gestures. Only this app's local, navigation-locked WebView uses this policy.
        auto options=Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>();
        if(!options || FAILED(options->put_AdditionalBrowserArguments(
                L"--autoplay-policy=no-user-gesture-required")))
            throw std::runtime_error("Cannot configure the story audio player");
        auto hr=CreateCoreWebView2EnvironmentWithOptions(nullptr,profile.c_str(),options.Get(),
            Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
                [this](HRESULT result,ICoreWebView2Environment* env)->HRESULT {
                    if(FAILED(result)||!env) { fail(result); return S_OK; }
                    auto status=env->CreateCoreWebView2Controller(hwnd,
                        Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                            [this](HRESULT res,ICoreWebView2Controller* c)->HRESULT {
                                if(SUCCEEDED(res) && c) res=attach(c);
                                if(FAILED(res)||!c) fail(res);
                                return S_OK;
                            }).Get());
                    if(FAILED(status)) fail(status);
                    return S_OK;
                }).Get());
        if(FAILED(hr)) fail(hr);
    }
};

Host::Host(bool test):win(std::make_unique<Window>(test)) {win->open();}
Host::~Host()=default;
bool Host::waitForPlay() {
    if(!win->play && !win->quit) win->show();
    MSG m{};
    while(!win->play && !win->quit && GetMessageW(&m,nullptr,0,0)>0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if(win->failed) throw std::runtime_error("Story UI unavailable");
    if(!win->play || win->quit) return false;
    win->leave=win->play=false;
    return true;
}
bool Host::paused() const { return win->shown; }
bool Host::leaving() const { return win->quit || win->leave; }
bool Host::awaitingPlaybackTest() const { return !win->pendingTestRecording.empty(); }
bool Host::passed() const { return win->success; }
const std::string& Host::checkpoint() const { return win->state; }
void Host::publish(const std::string& event,const std::string& progress) {
    if(win->test && event=="recording" && progress!="null")
        win->pendingTestRecording=wide(progress);
    if(event!="sync" && event!="recording") win->show();
    win->send("{\"op\":\""+event+"\",\"state\":"+progress+"}");
}
}
