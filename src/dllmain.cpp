#include "config/config.hpp"
#include "core/log.hpp"
#include "features/speedhack.hpp"
#include "game/game.hpp"
#include "hooks/hook.hpp"
#include "hooks/renderer.hpp"

#include <Windows.h>

#include <filesystem>

namespace {

constexpr wchar_t kConfigDirectory[] = L"C:\\millionware-hw";

// The log lives next to the DLL.
std::filesystem::path ModuleDirectory(HMODULE module)
{
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(module, path, MAX_PATH);
    return std::filesystem::path(path).parent_path();
}

DWORD WINAPI MainThread(LPVOID parameter)
{
    const auto module = static_cast<HMODULE>(parameter);
    logger::Open(ModuleDirectory(module));
    if (!config::SetDirectory(kConfigDirectory))
        logger::Write("could not create the config folder, configs will not save");

    if (hook::Initialize()) {
        if (renderer::Install() && speedhack::Install() && game::Install() && hook::EnableAll()) {
            logger::Write("loaded");
            while (!renderer::UnloadRequested())
                Sleep(50);
        }
        hook::Shutdown();
        Sleep(500); // let threads that are inside a detour get out
        renderer::Release();
        game::Shutdown();
    }

    logger::Write("unloaded");
    logger::Close();
    FreeLibraryAndExitThread(module, 0);
}

} // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        if (const HANDLE thread = CreateThread(nullptr, 0, MainThread, module, 0, nullptr))
            CloseHandle(thread);
    }
    return TRUE;
}
