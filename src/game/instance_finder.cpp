#include "game/instance_finder.hpp"

#include "core/log.hpp"
#include "core/memory.hpp"
#include "game/rtti.hpp"

#include <thread>

void InstanceFinder::Update(bool wanted)
{
    if (!wanted) {
        instance_ = 0;
        lastSearch_ = 0;
        return;
    }
    if (searching_ || Get())
        return;

    const unsigned long long now = GetTickCount64();
    if (lastSearch_ && now - lastSearch_ < 5000)
        return;
    lastSearch_ = now;

    instance_ = 0;
    searching_ = true;
    // Detached: a joinable thread left in a global would terminate the game on exit.
    std::thread([this] { Search(); }).detach();
}

std::uintptr_t InstanceFinder::Get() const
{
    const std::uintptr_t address = instance_;
    return IsValid(address) ? address : 0;
}

void InstanceFinder::Shutdown() const
{
    while (searching_)
        Sleep(10);
    Sleep(50); // let the search thread finish returning
}

bool InstanceFinder::IsValid(std::uintptr_t address) const
{
    return address && memory::ReadOr<std::uintptr_t>(address) == vtable_ && validator_(address);
}

void InstanceFinder::Search()
{
    // A whole memory scan: let the game's own threads go first.
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);

    vtable_ = rtti::FindVTable(className_);
    for (const std::uintptr_t candidate : rtti::FindInstances(vtable_, 64)) {
        if (!IsValid(candidate))
            continue;
        logger::Write("%s found at %llX", className_, static_cast<unsigned long long>(candidate));
        if (!instance_)
            instance_ = candidate;
    }
    searching_ = false;
}
