#pragma once
#include <atomic>
#include <cstdint>

// Keeps track of one live object of a game class, searching memory on a background thread.
class InstanceFinder {
public:
    // Rejects freed objects and stray copies of the vtable pointer.
    using Validator = bool (*)(std::uintptr_t address);

    InstanceFinder(const char* className, Validator validator) : className_(className), validator_(validator) {}

    // Call once per frame. Searches when `wanted` and nothing valid is known; forgets the
    // object when not wanted, so a stale one is never reused in the next mission.
    void Update(bool wanted);

    // The object, or 0 if none is valid right now.
    std::uintptr_t Get() const;

    // Waits for a running search. Call before the DLL unloads.
    void Shutdown() const;

private:
    bool IsValid(std::uintptr_t address) const;
    void Search();

    const char* className_;
    Validator validator_;
    std::atomic<std::uintptr_t> vtable_{0};
    std::atomic<std::uintptr_t> instance_{0};
    std::atomic<bool> searching_{false};
    unsigned long long lastSearch_ = 0;
};
