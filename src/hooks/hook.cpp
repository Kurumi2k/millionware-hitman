#include "hooks/hook.hpp"
#include "core/log.hpp"

#include <MinHook.h>

namespace hook {

bool Initialize()
{
    const MH_STATUS status = MH_Initialize();
    if (status != MH_OK)
        logger::Write("MinHook init failed: %s", MH_StatusToString(status));
    return status == MH_OK;
}

void Shutdown()
{
    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();
}

bool Create(const char* name, void* target, void* detour, void** original)
{
    const MH_STATUS status = MH_CreateHook(target, detour, original);
    if (status != MH_OK)
        logger::Write("hook '%s' failed: %s", name, MH_StatusToString(status));
    return status == MH_OK;
}

bool EnableAll()
{
    const MH_STATUS status = MH_EnableHook(MH_ALL_HOOKS);
    if (status != MH_OK)
        logger::Write("enabling hooks failed: %s", MH_StatusToString(status));
    return status == MH_OK;
}

} // namespace hook
