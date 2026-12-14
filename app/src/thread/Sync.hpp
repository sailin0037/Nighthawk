#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Sync.hpp
// Thin RAII wrappers around Win32 synchronization primitives.
// ═══════════════════════════════════════════════════════════════════════════════
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdint>
#include <cassert>

namespace Nighthawk::Sync {

// ── Auto-reset Event ──────────────────────────────────────────────────────────
class Event {
public:
    explicit Event(bool manualReset = false, bool initialState = false) noexcept {
        m_handle = CreateEventW(nullptr, manualReset, initialState, nullptr);
        assert(m_handle);
    }
    ~Event() noexcept { if (m_handle) CloseHandle(m_handle); }

    Event(const Event&)            = delete;
    Event& operator=(const Event&) = delete;

    void Set()   noexcept { SetEvent(m_handle); }
    void Reset() noexcept { ResetEvent(m_handle); }

    bool Wait(DWORD ms = INFINITE) noexcept {
        return WaitForSingleObject(m_handle, ms) == WAIT_OBJECT_0;
    }

    [[nodiscard]] HANDLE Handle() const noexcept { return m_handle; }

private:
    HANDLE m_handle = nullptr;
};

// ── Semaphore ─────────────────────────────────────────────────────────────────
class Semaphore {
public:
    explicit Semaphore(LONG initial = 0, LONG maxCount = LONG_MAX) noexcept {
        m_handle = CreateSemaphoreW(nullptr, initial, maxCount, nullptr);
        assert(m_handle);
    }
    ~Semaphore() noexcept { if (m_handle) CloseHandle(m_handle); }

    Semaphore(const Semaphore&)            = delete;
    Semaphore& operator=(const Semaphore&) = delete;

    void Release(LONG count = 1) noexcept { ReleaseSemaphore(m_handle, count, nullptr); }

    bool Wait(DWORD ms = INFINITE) noexcept {
        return WaitForSingleObject(m_handle, ms) == WAIT_OBJECT_0;
    }

private:
    HANDLE m_handle = nullptr;
};

// ── Slim Reader/Writer Lock (SRWLOCK) ─────────────────────────────────────────
class RWLock {
public:
    RWLock() noexcept  { InitializeSRWLock(&m_lock); }

    void AcquireRead()    noexcept { AcquireSRWLockShared(&m_lock); }
    void ReleaseRead()    noexcept { ReleaseSRWLockShared(&m_lock); }
    void AcquireWrite()   noexcept { AcquireSRWLockExclusive(&m_lock); }
    void ReleaseWrite()   noexcept { ReleaseSRWLockExclusive(&m_lock); }

    bool TryAcquireRead()  noexcept { return TryAcquireSRWLockShared(&m_lock)   != 0; }
    bool TryAcquireWrite() noexcept { return TryAcquireSRWLockExclusive(&m_lock) != 0; }

    // RAII guards
    struct ReadGuard {
        explicit ReadGuard(RWLock& l) noexcept : m_l(l)  { m_l.AcquireRead(); }
        ~ReadGuard() noexcept                             { m_l.ReleaseRead(); }
        RWLock& m_l;
    };
    struct WriteGuard {
        explicit WriteGuard(RWLock& l) noexcept : m_l(l) { m_l.AcquireWrite(); }
        ~WriteGuard() noexcept                            { m_l.ReleaseWrite(); }
        RWLock& m_l;
    };

private:
    SRWLOCK m_lock = SRWLOCK_INIT;
};

// ── Critical Section (spin-then-sleep) ────────────────────────────────────────
class CriticalSection {
public:
    CriticalSection() noexcept  { InitializeCriticalSectionAndSpinCount(&m_cs, 1000); }
    ~CriticalSection() noexcept { DeleteCriticalSection(&m_cs); }

    CriticalSection(const CriticalSection&)            = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;

    void Lock()   noexcept { EnterCriticalSection(&m_cs); }
    void Unlock() noexcept { LeaveCriticalSection(&m_cs); }

    struct Guard {
        explicit Guard(CriticalSection& cs) noexcept : m_cs(cs) { m_cs.Lock(); }
        ~Guard() noexcept                                        { m_cs.Unlock(); }
        CriticalSection& m_cs;
    };

private:
    CRITICAL_SECTION m_cs = {};
};

} // namespace Nighthawk::Sync
