#pragma once

#include <cstddef>
#include <utility>
#include <Unknwn.h>

namespace dgc {

/// Lightweight RAII smart pointer for Win32/DirectX COM interfaces.
/// Compatible with both MSVC and MinGW-w64 without relying on WRL headers.
template <typename T>
class ComPtr {
public:
    ComPtr() noexcept = default;
    ComPtr(std::nullptr_t) noexcept {}

    explicit ComPtr(T* ptr) noexcept : ptr_(ptr) {
        InternalAddRef();
    }

    ComPtr(const ComPtr& other) noexcept : ptr_(other.ptr_) {
        InternalAddRef();
    }

    ComPtr(ComPtr&& other) noexcept : ptr_(other.ptr_) {
        other.ptr_ = nullptr;
    }

    template <typename U>
    requires std::convertible_to<U*, T*>
    ComPtr(const ComPtr<U>& other) noexcept : ptr_(other.Get()) {
        InternalAddRef();
    }

    template <typename U>
    requires std::convertible_to<U*, T*>
    ComPtr(ComPtr<U>&& other) noexcept : ptr_(other.Detach()) {}

    ~ComPtr() noexcept {
        InternalRelease();
    }

    ComPtr& operator=(std::nullptr_t) noexcept {
        InternalRelease();
        return *this;
    }

    ComPtr& operator=(T* ptr) noexcept {
        if (ptr_ != ptr) {
            ComPtr(ptr).Swap(*this);
        }
        return *this;
    }

    ComPtr& operator=(const ComPtr& other) noexcept {
        if (this != &other) {
            ComPtr(other).Swap(*this);
        }
        return *this;
    }

    ComPtr& operator=(ComPtr&& other) noexcept {
        if (this != &other) {
            ComPtr(std::move(other)).Swap(*this);
        }
        return *this;
    }

    void Swap(ComPtr& other) noexcept {
        std::swap(ptr_, other.ptr_);
    }

    [[nodiscard]] T* Get() const noexcept {
        return ptr_;
    }

    [[nodiscard]] T* const* GetAddressOf() const noexcept {
        return &ptr_;
    }

    [[nodiscard]] T** GetAddressOf() noexcept {
        return &ptr_;
    }

    [[nodiscard]] T** ReleaseAndGetAddressOf() noexcept {
        InternalRelease();
        return &ptr_;
    }

    void Attach(T* ptr) noexcept {
        if (ptr_ != ptr) {
            InternalRelease();
            ptr_ = ptr;
        }
    }

    [[nodiscard]] T* Detach() noexcept {
        T* tmp = ptr_;
        ptr_ = nullptr;
        return tmp;
    }

    unsigned long Reset() noexcept {
        return InternalRelease();
    }

    template <typename U>
    HRESULT As(ComPtr<U>* out) const noexcept {
        if (!out) {
            return E_POINTER;
        }
        if (!ptr_) {
            out->Reset();
            return E_NOINTERFACE;
        }
        return ptr_->QueryInterface(__uuidof(U), reinterpret_cast<void**>(out->ReleaseAndGetAddressOf()));
    }

    T* operator->() const noexcept {
        return ptr_;
    }

    explicit operator bool() const noexcept {
        return ptr_ != nullptr;
    }

    bool operator==(std::nullptr_t) const noexcept {
        return ptr_ == nullptr;
    }

    bool operator!=(std::nullptr_t) const noexcept {
        return ptr_ != nullptr;
    }

private:
    void InternalAddRef() noexcept {
        if (ptr_) {
            ptr_->AddRef();
        }
    }

    unsigned long InternalRelease() noexcept {
        unsigned long ref = 0;
        if (ptr_) {
            T* tmp = ptr_;
            ptr_ = nullptr;
            ref = tmp->Release();
        }
        return ref;
    }

    T* ptr_ = nullptr;
};

}  // namespace dgc
