#include "config/config.hpp"
#include "core/log.hpp"
#include "features/speedhack.hpp"
#include "game/game.hpp"
#include "hooks/hook.hpp"
#include "hooks/renderer.hpp"

#include <Windows.h>

namespace {

constexpr wchar_t kConfigDirectory[] = L"C:\\millionware-hw";

DWORD WINAPI MainThread(LPVOID parameter)
{
    const auto module = static_cast<HMODULE>(parameter);
    // Configs and the log share one folder.
    const bool haveDirectory = config::SetDirectory(kConfigDirectory);
    logger::Open(config::Directory());
    if (!haveDirectory)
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
