#include "Mod.h"
#include "Panel.h"
#include "Renderer.h"

#include <windows.h>
#include <imgui.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

namespace Kit::App
{
    static constexpr int StartWidth = 1280;
    static constexpr int StartHeight = 720;

    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (ImGui_ImplWin32_WndProcHandler(window, message, wParam, lParam))
            return 1;

        switch (message)
        {
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED)
                Kit::Renderer::Resize(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_KEYDOWN:
            if (!(lParam & (1 << 30)) && Kit::Panel::HandleKey(wParam)) // first press, not the key repeat
                return 0;
            break;
        case WM_SYSCOMMAND:
            if ((wParam & 0xFFF0) == SC_KEYMENU)
                return 0;
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
        }
        return DefWindowProcW(window, message, wParam, lParam);
    }

    static int Run(HINSTANCE instance)
    {
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        CoInitializeEx(nullptr, COINIT_MULTITHREADED); // for WIC (background images)

        SetCurrentDirectoryW(Kit::Mod::Folder().c_str());

        WNDCLASSEXW windowClass = { sizeof(windowClass) };
        windowClass.style = CS_HREDRAW | CS_VREDRAW;
        windowClass.lpfnWndProc = WindowProc;
        windowClass.hInstance = instance;
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.lpszClassName = L"EasyAimAssistUITestKit";
        RegisterClassExW(&windowClass);

        RECT rect = { 0, 0, StartWidth, StartHeight };
        AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
        const HWND window = CreateWindowExW(0, windowClass.lpszClassName, L"EasyAimAssist UI Test Kit", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
            CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr, instance, nullptr);
        if (!window || !Kit::Renderer::Initialize(window, StartWidth, StartHeight))
        {
            MessageBoxW(nullptr, L"Couldn't start DirectX 12.", L"EasyAimAssist UI Test Kit", MB_ICONERROR);
            return 1;
        }
        ShowWindow(window, SW_SHOWNORMAL);
        UpdateWindow(window);

        Kit::Panel::Initialize(window);
        if (!Kit::Mod::Initialize())
        {
            MessageBoxW(window, L"The fake ScriptHookRDR2.dll isn't next to the kit. Build the whole solution (it builds FakeScriptHook too).",
                L"EasyAimAssist UI Test Kit", MB_ICONERROR);
            return 1;
        }

        bool running = true;
        while (running)
        {
            MSG message;
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
            {
                TranslateMessage(&message);
                DispatchMessageW(&message);
                if (message.message == WM_QUIT)
                    running = false;
            }
            if (!running)
                break;
            if (IsIconic(window))
            {
                Sleep(16);
                continue;
            }

            Kit::Mod::Tick();
            Kit::Renderer::BeginFrame();
            Kit::Panel::Draw();
            Kit::Renderer::EndFrame();
        }

        Kit::Panel::Shutdown();
        if (const char* ini = ImGui::GetIO().IniFilename)
            ImGui::SaveIniSettingsToDisk(ini);

        TerminateProcess(GetCurrentProcess(), 0);
        return 0;
    }

}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int)
{
    return Kit::App::Run(instance);
}
