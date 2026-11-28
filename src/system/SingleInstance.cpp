#include "dgc/system/SingleInstance.hpp"

namespace dgc {

SingleInstance::SingleInstance(const wchar_t* mutexName) {
    mutex_ = ::CreateMutexW(nullptr, TRUE, mutexName);
    if (mutex_ != nullptr) {
        isPrimary_ = (::GetLastError() != ERROR_ALREADY_EXISTS);
    }
}

SingleInstance::~SingleInstance() {
    if (mutex_ != nullptr) {
        if (isPrimary_) {
            ::ReleaseMutex(mutex_);
        }
        ::CloseHandle(mutex_);
        mutex_ = nullptr;
    }
}

void SingleInstance::NotifyExistingInstance(const wchar_t* windowClassName, UINT wakeMessage) {
    const HWND existing = ::FindWindowW(windowClassName, nullptr);
    if (existing != nullptr) {
        ::PostMessageW(existing, wakeMessage, 0, 0);
    }
}

}  // namespace dgc
