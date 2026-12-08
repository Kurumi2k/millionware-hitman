#include "features/speedhack.hpp"

#include "config/settings.hpp"
#include "hooks/hook.hpp"

#include <Windows.h>
#include <timeapi.h>

#include <algorithm>
#include <atomic>
#include <mutex>
#include <shared_mutex>

namespace speedhack {
namespace {

using QueryPerformanceCounterFn = BOOL WINAPI(LARGE_INTEGER*);
using GetTickCountFn = DWORD WINAPI();
using GetTickCount64Fn = ULONGLONG WINAPI();
using TimeGetTimeFn = DWORD WINAPI();

QueryPerformanceCounterFn* g_originalQpc = nullptr;
GetTickCountFn* g_originalTickCount = nullptr;
GetTickCount64Fn* g_originalTickCount64 = nullptr;
TimeGetTimeFn* g_originalTimeGetTime = nullptr;

// A fake clock that runs at `speed` and never jumps when the speed changes.
struct Clock {
    long long realBase = 0;
    long long fakeBase = 0;

    long long At(long long real, double speed) const
    {
        return fakeBase + static_cast<long long>((real - realBase) * speed);
    }

    void Rebase(long long real, double oldSpeed)
    {
        fakeBase = At(real, oldSpeed);
        realBase = real;
    }
};

std::shared_mutex g_mutex;
double g_speed = 1.0;
Clock g_qpc, g_tick, g_tick64, g_multimedia;
// False until the speed is first changed. Until then every fake clock equals the real one.
std::atomic<bool> g_altered{false};

long long Scale(const Clock& clock, long long real)
{
    // The game reads these clocks constantly, so skip the lock while it makes no difference.
    if (!g_altered.load(std::memory_order_acquire))
        return real;
    std::shared_lock lock(g_mutex);
    return clock.At(real, g_speed);
}

BOOL WINAPI HookedQpc(LARGE_INTEGER* counter)
{
    const BOOL result = g_originalQpc(counter);
    if (result)
        counter->QuadPart = Scale(g_qpc, counter->QuadPart);
    return result;
}

DWORD WINAPI HookedTickCount()
{
    return static_cast<DWORD>(Scale(g_tick, g_originalTickCount()));
}

ULONGLONG WINAPI HookedTickCount64()
{
    return static_cast<ULONGLONG>(Scale(g_tick64, static_cast<long long>(g_originalTickCount64())));
}

DWORD WINAPI HookedTimeGetTime()
{
    return static_cast<DWORD>(Scale(g_multimedia, g_originalTimeGetTime()));
}

} // namespace

bool Install()
{
    const bool created =
        hook::Create("QueryPerformanceCounter", reinterpret_cast<void*>(&QueryPerformanceCounter), &HookedQpc,
                     g_originalQpc) &&
        hook::Create("GetTickCount", reinterpret_cast<void*>(&GetTickCount), &HookedTickCount,
                     g_originalTickCount) &&
        hook::Create("GetTickCount64", reinterpret_cast<void*>(&GetTickCount64), &HookedTickCount64,
                     g_originalTickCount64) &&
        hook::Create("timeGetTime", reinterpret_cast<void*>(&timeGetTime), &HookedTimeGetTime,
                     g_originalTimeGetTime);
    if (!created)
        return false;

    // Start every fake clock equal to the real one. Hooks are not enabled yet, so call directly.
    LARGE_INTEGER counter{};
    QueryPerformanceCounter(&counter);
    g_qpc = {counter.QuadPart, counter.QuadPart};
    const long long tick = GetTickCount();
    g_tick = {tick, tick};
    const long long tick64 = static_cast<long long>(GetTickCount64());
    g_tick64 = {tick64, tick64};
    const long long multimedia = timeGetTime();
    g_multimedia = {multimedia, multimedia};
    return true;
}

void Update()
{
    const double wanted =
        g_settings.misc.speedhack.IsOn() ? std::clamp(static_cast<double>(g_settings.misc.speed), 0.1, 10.0) : 1.0;

    if (wanted == g_speed) // only this thread writes it
        return;

    std::unique_lock lock(g_mutex);
    LARGE_INTEGER counter{};
    g_originalQpc(&counter);
    g_qpc.Rebase(counter.QuadPart, g_speed);
    g_tick.Rebase(g_originalTickCount(), g_speed);
    g_tick64.Rebase(static_cast<long long>(g_originalTickCount64()), g_speed);
    g_multimedia.Rebase(g_originalTimeGetTime(), g_speed);
    g_speed = wanted;
    g_altered.store(true, std::memory_order_release);
}

} // namespace speedhack
