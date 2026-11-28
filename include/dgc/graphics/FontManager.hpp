#pragma once

#include "dgc/utilities/ComPtr.hpp"

#include <dwrite.h>
#include <dwrite_2.h>
#include <windows.h>
#include <filesystem>
#include <string>
#include <vector>

namespace dgc {

/// Manages bundled private DirectWrite fonts (Vazirmatn) loaded from embedded Win32
/// RCDATA resources or a directory, plus system font fallback for mixed scripts.
class FontManager {
public:
    FontManager() = default;
    ~FontManager();

    FontManager(const FontManager&) = delete;
    FontManager& operator=(const FontManager&) = delete;

    /// Loads bundled Vazirmatn TTFs from embedded RCDATA resources (201..204).
    HRESULT InitializeFromResources(IDWriteFactory* dwriteFactory, HMODULE moduleHandle);

    /// Loads bundled Vazirmatn TTFs from a directory on disk (useful for standalone tests).
    HRESULT InitializeFromDirectory(IDWriteFactory* dwriteFactory, const std::filesystem::path& fontDir);

    void Shutdown();

    [[nodiscard]] bool HasPrivatePersianFont() const noexcept { return privateCollection_ != nullptr && vazirmatnLoaded_; }
    [[nodiscard]] IDWriteFontCollection* GetPrivateCollection() const noexcept { return privateCollection_.Get(); }
    [[nodiscard]] const std::wstring& GetPersianFontFamily() const noexcept { return activePersianFamily_; }
    [[nodiscard]] const std::wstring& GetLatinFontFamily() const noexcept { return activeLatinFamily_; }

    /// Creates a DirectWrite text format using the private Vazirmatn collection when requested,
    /// falling back gracefully to system fonts if unavailable.
    HRESULT CreateTextFormat(
        const std::wstring& familyName,
        bool preferPrivateCollection,
        DWRITE_FONT_WEIGHT weight,
        float fontSizeDip,
        const wchar_t* localeName,
        bool rtl,
        IDWriteTextFormat** outFormat) const;

    /// Creates a cached IDWriteTextLayout and attaches system font fallback when supported.
    HRESULT CreateTextLayout(
        const std::wstring& text,
        IDWriteTextFormat* format,
        float maxWidthDip,
        float maxHeightDip,
        IDWriteTextLayout** outLayout) const;

    static constexpr UINT kResVazirmatnRegular = 201;
    static constexpr UINT kResVazirmatnMedium = 202;
    static constexpr UINT kResVazirmatnSemiBold = 203;
    static constexpr UINT kResVazirmatnBold = 204;

private:
    HRESULT RegisterAndBuildCollection(std::vector<std::vector<uint8_t>> fontBlobs);
    void DetectBestLatinFamily();

    ComPtr<IDWriteFactory> dwriteFactory_;
    ComPtr<IDWriteFactory2> dwriteFactory2_;
    ComPtr<IDWriteFontFallback> systemFallback_;
    ComPtr<IDWriteFontCollectionLoader> collectionLoader_;
    ComPtr<IDWriteFontFileLoader> fileLoader_;
    ComPtr<IDWriteFontCollection> privateCollection_;

    std::wstring activePersianFamily_ = L"Tahoma";
    std::wstring activeLatinFamily_ = L"Segoe UI";
    bool vazirmatnLoaded_ = false;
    bool loaderRegistered_ = false;
};

}  // namespace dgc
