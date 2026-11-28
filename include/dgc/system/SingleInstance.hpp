#pragma once

#include <windows.h>
#include <string>

namespace dgc {

/// Ensures only one instance of DualGlassCalendar runs per user session.
class SingleInstance {
public:
    explicit SingleInstance(const wchar_t* mutexName);
    ~SingleInstance();

    SingleInstance(const SingleInstance&) = delete;
    SingleInstance& operator=(const SingleInstance&) = delete;

    [[nodiscard]] bool IsPrimaryInstance() const noexcept { return isPrimary_; }

    /// Signals the existing primary instance window to show and focus itself.
    static void NotifyExistingInstance(const wchar_t* windowClassName, UINT wakeMessage);

private:
    HANDLE mutex_ = nullptr;
    bool isPrimary_ = false;
};

}  // namespace dgc
