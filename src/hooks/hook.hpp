#pragma once

// Thin wrapper over MinHook so every hook reports failures the same way.
namespace hook {

bool Initialize();

// Disables and removes every hook. Detours may still be returning; wait before unloading.
void Shutdown();

bool Create(const char* name, void* target, void* detour, void** original);

template <class Function>
bool Create(const char* name, void* target, Function* detour, Function*& original)
{
    return Create(name, target, reinterpret_cast<void*>(detour), reinterpret_cast<void**>(&original));
}

bool EnableAll();

} // namespace hook
