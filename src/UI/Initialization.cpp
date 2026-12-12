#include "Common.hpp"

#include "UI/Initialization.h"

#include "Main/Module.hpp"
#include "Main/Resource.h"
#include "UI/Panels/Notification/Notification.h"
#include "Utils/Keys/Keys.hpp"
#include "Utils/Logger/Logger.hpp"

#include <imgui.h>
#include <imgui_impl_win32.h>

namespace UI::Initialization
{
    static void* LoadFontResource(int id, int* size)
    {
        const HMODULE module = Module::Handle();
        const HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10)); // RT_RCDATA
        if (!resource)
            return nullptr;
        const HGLOBAL loaded = LoadResource(module, resource);
        *size = static_cast<int>(SizeofResource(module, resource));
        return loaded ? LockResource(loaded) : nullptr;
    }

    static void LoadFonts()
    {
        ImGuiIO& io = ImGui::GetIO();

        int size = 0;
        ImFontConfig textConfig;
        textConfig.FontDataOwnedByAtlas = false;
        void* textFont = LoadFontResource(IDR_FONT_ROBOTO, &size);
        if (!textFont || !io.Fonts->AddFontFromMemoryTTF(textFont, size, 0.f, &textConfig))
        {
            Log::Warn("Embedded font missing, using the ImGui default font");
            io.Fonts->AddFontDefault();
        }

        ImFontConfig iconConfig;
        iconConfig.FontDataOwnedByAtlas = false;
        iconConfig.MergeMode = true;
        iconConfig.PixelSnapH = true;
        if (void* iconFont = LoadFontResource(IDR_FONT_AWESOME_SOLID, &size))
            io.Fonts->AddFontFromMemoryTTF(iconFont, size, 0.f, &iconConfig);
    }

    bool Initialize(HWND window)
    {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        io.MouseDrawCursor = false;

        ImGui::StyleColorsDark();
        LoadFonts();

        if (!ImGui_ImplWin32_Init(window))
        {
            ImGui::DestroyContext();
            return false;
        }
        Panels::InitializeNotifications();
        Log::Info("ImGui {} ready", ImGui::GetVersion());
        return true;
    }

    void Shutdown()
    {
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        Keys::Shutdown();
    }
}
