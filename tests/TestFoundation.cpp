#include "TestFramework.hpp"

#include "dgc/utilities/ComPtr.hpp"
#include "dgc/utilities/HResult.hpp"
#include "dgc/utilities/Logger.hpp"
#include "dgc/utilities/StringUtils.hpp"
#include "dgc/utilities/WindowsVersion.hpp"

#include <atomic>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

class DummyComObject final : public IUnknown {
public:
    explicit DummyComObject(std::atomic<int>* aliveCount)
        : aliveCount_(aliveCount) {
        ++(*aliveCount_);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override {
        if (!ppvObject) return E_POINTER;
        if (riid == IID_IUnknown) {
            *ppvObject = static_cast<IUnknown*>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++refCount_;
    }

    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG next = --refCount_;
        if (next == 0) {
            --(*aliveCount_);
            delete this;
        }
        return next;
    }

private:
    std::atomic<ULONG> refCount_{1};
    std::atomic<int>* aliveCount_;
};

}  // namespace

TEST_CASE("Foundation: ComPtr lifecycle and reference counting") {
    std::atomic<int> alive{0};
    {
        dgc::ComPtr<IUnknown> ptr1;
        ptr1.Attach(new DummyComObject(&alive));
        REQUIRE(ptr1 != nullptr);
        CHECK_EQ(alive.load(), 1);

        dgc::ComPtr<IUnknown> ptr2 = ptr1;
        CHECK_EQ(alive.load(), 1);

        dgc::ComPtr<IUnknown> ptr3 = std::move(ptr2);
        CHECK(ptr2 == nullptr);
        CHECK(ptr3 != nullptr);

        ptr1.Reset();
        CHECK_EQ(alive.load(), 1);
    }
    CHECK_EQ(alive.load(), 0);
}

TEST_CASE("Foundation: UTF-8 and UTF-16 conversion round-trip with Persian text") {
    const std::string utf8 = "\xDB\xB7 \xD8\xA2\xD8\xB0\xD8\xB1 1405 - Dual Glass";
    const std::wstring wide = dgc::Utf8ToWide(utf8);
    CHECK(!wide.empty());
    const std::string roundTrip = dgc::WideToUtf8(wide);
    CHECK_EQ(roundTrip, utf8);
    CHECK(dgc::Utf8ToWide("").empty());
    CHECK(dgc::WideToUtf8(L"").empty());
}

TEST_CASE("Foundation: WindowsVersion reports Windows 10 or 11") {
    const auto ver = dgc::QueryWindowsVersion();
    CHECK(ver.major >= 10);
    CHECK(ver.build >= 10240);
    CHECK(ver.IsWindows10OrGreater());
    CHECK(!ver.ToString().empty());
}

TEST_CASE("Foundation: Logger writes entries and shuts down cleanly") {
    const auto tempPath = std::filesystem::temp_directory_path() / L"dgc_test_foundation.log";
    std::error_code ec;
    std::filesystem::remove(tempPath, ec);

    auto& logger = dgc::Logger::Instance();
    logger.SetDebugOutputEnabled(false);
    logger.Initialize(tempPath, dgc::LogLevel::Debug);
    logger.Trace(L"Test", L"Should be filtered");
    logger.Info(L"Test", L"Hello Phase 0");
    logger.Warn(L"Test", L"Warning entry");
    logger.Shutdown();

    std::ifstream in(tempPath, std::ios::binary);
    REQUIRE(in.is_open());
    std::string contents((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();

    CHECK(contents.find("Hello Phase 0") != std::string::npos);
    CHECK(contents.find("Warning entry") != std::string::npos);
    CHECK(contents.find("Should be filtered") == std::string::npos);

    std::filesystem::remove(tempPath, ec);
}

TEST_CASE("Foundation: HResult helpers format codes and detect device loss") {
    const std::wstring text = dgc::FormatHResult(E_INVALIDARG);
    CHECK(text.find(L"0x80070057") != std::wstring::npos);
    CHECK(dgc::IsDeviceLostHResult(static_cast<HRESULT>(0x887A0005L)));
    CHECK(dgc::IsDeviceLostHResult(static_cast<HRESULT>(0x8899000CL)));
    CHECK(!dgc::IsDeviceLostHResult(S_OK));
}
