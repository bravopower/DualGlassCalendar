#include "dgc/graphics/FontManager.hpp"
#include "dgc/utilities/HResult.hpp"
#include "dgc/utilities/Logger.hpp"

#include <atomic>
#include <cstring>
#include <fstream>
#include <memory>

namespace dgc {

namespace {

class MemoryFontFileStream final : public IDWriteFontFileStream {
public:
    explicit MemoryFontFileStream(std::shared_ptr<const std::vector<uint8_t>> data)
        : data_(std::move(data)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override {
        if (!ppvObject) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWriteFontFileStream)) {
            *ppvObject = static_cast<IDWriteFontFileStream*>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++refCount_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG n = --refCount_;
        if (n == 0) delete this;
        return n;
    }

    HRESULT STDMETHODCALLTYPE ReadFileFragment(
        const void** fragmentStart,
        UINT64 fileOffset,
        UINT64 fragmentSize,
        void** fragmentContext) override {
        if (!fragmentStart || !fragmentContext) return E_POINTER;
        *fragmentContext = nullptr;
        if (!data_ || fileOffset + fragmentSize > data_->size()) {
            *fragmentStart = nullptr;
            return E_FAIL;
        }
        *fragmentStart = data_->data() + fileOffset;
        return S_OK;
    }

    void STDMETHODCALLTYPE ReleaseFileFragment(void* /*fragmentContext*/) override {}

    HRESULT STDMETHODCALLTYPE GetFileSize(UINT64* fileSize) override {
        if (!fileSize) return E_POINTER;
        *fileSize = data_ ? static_cast<UINT64>(data_->size()) : 0;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetLastWriteTime(UINT64* lastWriteTime) override {
        if (!lastWriteTime) return E_POINTER;
        *lastWriteTime = 0;
        return E_NOTIMPL;
    }

private:
    std::atomic<ULONG> refCount_{1};
    std::shared_ptr<const std::vector<uint8_t>> data_;
};

class MemoryFontFileEnumerator final : public IDWriteFontFileEnumerator {
public:
    MemoryFontFileEnumerator(
        IDWriteFactory* factory,
        IDWriteFontFileLoader* fileLoader,
        size_t count)
        : factory_(factory), fileLoader_(fileLoader), count_(count) {
        if (factory_) factory_->AddRef();
        if (fileLoader_) fileLoader_->AddRef();
    }

    ~MemoryFontFileEnumerator() {
        if (currentFile_) currentFile_->Release();
        if (fileLoader_) fileLoader_->Release();
        if (factory_) factory_->Release();
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override {
        if (!ppvObject) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWriteFontFileEnumerator)) {
            *ppvObject = static_cast<IDWriteFontFileEnumerator*>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++refCount_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG n = --refCount_;
        if (n == 0) delete this;
        return n;
    }

    HRESULT STDMETHODCALLTYPE MoveNext(BOOL* hasCurrentFile) override {
        if (!hasCurrentFile) return E_POINTER;
        if (currentFile_) {
            currentFile_->Release();
            currentFile_ = nullptr;
        }
        if (nextIndex_ >= count_) {
            *hasCurrentFile = FALSE;
            return S_OK;
        }
        const UINT32 key = static_cast<UINT32>(nextIndex_++);
        const HRESULT hr = factory_->CreateCustomFontFileReference(
            &key,
            sizeof(key),
            fileLoader_,
            &currentFile_);
        *hasCurrentFile = SUCCEEDED(hr) ? TRUE : FALSE;
        return hr;
    }

    HRESULT STDMETHODCALLTYPE GetCurrentFontFile(IDWriteFontFile** fontFile) override {
        if (!fontFile) return E_POINTER;
        if (!currentFile_) {
            *fontFile = nullptr;
            return E_FAIL;
        }
        currentFile_->AddRef();
        *fontFile = currentFile_;
        return S_OK;
    }

private:
    std::atomic<ULONG> refCount_{1};
    IDWriteFactory* factory_ = nullptr;
    IDWriteFontFileLoader* fileLoader_ = nullptr;
    IDWriteFontFile* currentFile_ = nullptr;
    size_t count_ = 0;
    size_t nextIndex_ = 0;
};

}  // namespace

class MemoryFontLoader final
    : public IDWriteFontCollectionLoader,
      public IDWriteFontFileLoader {
public:
    explicit MemoryFontLoader(std::vector<std::shared_ptr<const std::vector<uint8_t>>> blobs)
        : blobs_(std::move(blobs)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override {
        if (!ppvObject) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWriteFontCollectionLoader)) {
            *ppvObject = static_cast<IDWriteFontCollectionLoader*>(this);
            AddRef();
            return S_OK;
        }
        if (riid == __uuidof(IDWriteFontFileLoader)) {
            *ppvObject = static_cast<IDWriteFontFileLoader*>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++refCount_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG n = --refCount_;
        if (n == 0) delete this;
        return n;
    }

    HRESULT STDMETHODCALLTYPE CreateEnumeratorFromKey(
        IDWriteFactory* factory,
        const void* /*collectionKey*/,
        UINT32 /*collectionKeySize*/,
        IDWriteFontFileEnumerator** fontFileEnumerator) override {
        if (!fontFileEnumerator) return E_POINTER;
        *fontFileEnumerator = new MemoryFontFileEnumerator(
            factory,
            static_cast<IDWriteFontFileLoader*>(this),
            blobs_.size());
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE CreateStreamFromKey(
        const void* fontFileReferenceKey,
        UINT32 fontFileReferenceKeySize,
        IDWriteFontFileStream** fontFileStream) override {
        if (!fontFileStream) return E_POINTER;
        if (!fontFileReferenceKey || fontFileReferenceKeySize != sizeof(UINT32)) {
            *fontFileStream = nullptr;
            return E_INVALIDARG;
        }
        const UINT32 idx = *static_cast<const UINT32*>(fontFileReferenceKey);
        if (idx >= blobs_.size()) {
            *fontFileStream = nullptr;
            return E_INVALIDARG;
        }
        *fontFileStream = new MemoryFontFileStream(blobs_[idx]);
        return S_OK;
    }

private:
    std::atomic<ULONG> refCount_{1};
    std::vector<std::shared_ptr<const std::vector<uint8_t>>> blobs_;
};

FontManager::~FontManager() {
    Shutdown();
}

HRESULT FontManager::InitializeFromResources(IDWriteFactory* dwriteFactory, HMODULE moduleHandle) {
    Shutdown();
    if (!dwriteFactory) {
        return E_INVALIDARG;
    }
    dwriteFactory_ = dwriteFactory;
    DetectBestLatinFamily();

    std::vector<std::vector<uint8_t>> blobs;
    for (UINT resId : {kResVazirmatnRegular, kResVazirmatnMedium, kResVazirmatnSemiBold, kResVazirmatnBold}) {
        HRSRC res = ::FindResourceW(moduleHandle, MAKEINTRESOURCEW(resId), RT_RCDATA);
        if (!res) continue;
        HGLOBAL loaded = ::LoadResource(moduleHandle, res);
        if (!loaded) continue;
        const DWORD size = ::SizeofResource(moduleHandle, res);
        const void* ptr = ::LockResource(loaded);
        if (ptr && size > 0) {
            const auto* bytes = static_cast<const uint8_t*>(ptr);
            blobs.emplace_back(bytes, bytes + size);
        }
    }

    if (blobs.empty()) {
        Logger::Instance().Warn(L"Fonts", L"Embedded Vazirmatn font resources not found; using system fallback");
        return S_FALSE;
    }

    return RegisterAndBuildCollection(std::move(blobs));
}

HRESULT FontManager::InitializeFromDirectory(IDWriteFactory* dwriteFactory, const std::filesystem::path& fontDir) {
    Shutdown();
    if (!dwriteFactory) {
        return E_INVALIDARG;
    }
    dwriteFactory_ = dwriteFactory;
    DetectBestLatinFamily();

    std::vector<std::vector<uint8_t>> blobs;
    for (const wchar_t* filename : {
             L"Vazirmatn-Regular.ttf",
             L"Vazirmatn-Medium.ttf",
             L"Vazirmatn-SemiBold.ttf",
             L"Vazirmatn-Bold.ttf"}) {
        const auto fullPath = fontDir / filename;
        std::ifstream in(fullPath, std::ios::binary | std::ios::ate);
        if (!in.is_open()) continue;
        const auto size = static_cast<size_t>(in.tellg());
        if (size == 0) continue;
        in.seekg(0, std::ios::beg);
        std::vector<uint8_t> buf(size);
        if (in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(size))) {
            blobs.push_back(std::move(buf));
        }
    }

    if (blobs.empty()) {
        Logger::Instance().Warn(L"Fonts", L"No Vazirmatn TTF files found in directory; using system fallback");
        return S_FALSE;
    }

    return RegisterAndBuildCollection(std::move(blobs));
}

HRESULT FontManager::RegisterAndBuildCollection(std::vector<std::vector<uint8_t>> fontBlobs) {
    dwriteFactory_.As(&dwriteFactory2_);
    if (dwriteFactory2_) {
        dwriteFactory2_->GetSystemFontFallback(systemFallback_.ReleaseAndGetAddressOf());
    }

    std::vector<std::shared_ptr<const std::vector<uint8_t>>> sharedBlobs;
    sharedBlobs.reserve(fontBlobs.size());
    for (auto& b : fontBlobs) {
        sharedBlobs.push_back(std::make_shared<const std::vector<uint8_t>>(std::move(b)));
    }

    auto* loader = new MemoryFontLoader(std::move(sharedBlobs));
    collectionLoader_.Attach(static_cast<IDWriteFontCollectionLoader*>(loader));
    loader->AddRef();
    fileLoader_.Attach(static_cast<IDWriteFontFileLoader*>(loader));

    DGC_RETURN_IF_FAILED(dwriteFactory_->RegisterFontCollectionLoader(collectionLoader_.Get()));
    DGC_RETURN_IF_FAILED(dwriteFactory_->RegisterFontFileLoader(fileLoader_.Get()));
    loaderRegistered_ = true;

    static constexpr UINT32 kCollectionKey = 1;
    const HRESULT hr = dwriteFactory_->CreateCustomFontCollection(
        collectionLoader_.Get(),
        &kCollectionKey,
        sizeof(kCollectionKey),
        privateCollection_.ReleaseAndGetAddressOf());
    if (FAILED(hr)) {
        Logger::Instance().Warn(L"Fonts", L"CreateCustomFontCollection failed: " + FormatHResult(hr));
        return hr;
    }

    UINT32 familyIndex = 0;
    BOOL exists = FALSE;
    if (SUCCEEDED(privateCollection_->FindFamilyName(L"Vazirmatn", &familyIndex, &exists)) && exists) {
        vazirmatnLoaded_ = true;
        activePersianFamily_ = L"Vazirmatn";
        Logger::Instance().Info(L"Fonts", L"Private DirectWrite font collection loaded: Vazirmatn");
    } else {
        Logger::Instance().Warn(L"Fonts", L"Vazirmatn family missing from private collection; using system fallback");
    }

    return S_OK;
}

void FontManager::DetectBestLatinFamily() {
    ComPtr<IDWriteFontCollection> sysCollection;
    if (dwriteFactory_ && SUCCEEDED(dwriteFactory_->GetSystemFontCollection(sysCollection.ReleaseAndGetAddressOf()))) {
        UINT32 idx = 0;
        BOOL exists = FALSE;
        if (SUCCEEDED(sysCollection->FindFamilyName(L"Segoe UI Variable Display", &idx, &exists)) && exists) {
            activeLatinFamily_ = L"Segoe UI Variable Display";
            return;
        }
        if (SUCCEEDED(sysCollection->FindFamilyName(L"Segoe UI", &idx, &exists)) && exists) {
            activeLatinFamily_ = L"Segoe UI";
            return;
        }
    }
    activeLatinFamily_ = L"Arial";
}

void FontManager::Shutdown() {
    privateCollection_.Reset();
    systemFallback_.Reset();
    dwriteFactory2_.Reset();

    if (dwriteFactory_ && loaderRegistered_) {
        if (fileLoader_) dwriteFactory_->UnregisterFontFileLoader(fileLoader_.Get());
        if (collectionLoader_) dwriteFactory_->UnregisterFontCollectionLoader(collectionLoader_.Get());
    }
    loaderRegistered_ = false;
    fileLoader_.Reset();
    collectionLoader_.Reset();
    dwriteFactory_.Reset();
    vazirmatnLoaded_ = false;
    activePersianFamily_ = L"Tahoma";
}

HRESULT FontManager::CreateTextFormat(
    const std::wstring& familyName,
    bool preferPrivateCollection,
    DWRITE_FONT_WEIGHT weight,
    float fontSizeDip,
    const wchar_t* localeName,
    bool rtl,
    IDWriteTextFormat** outFormat) const {
    if (!dwriteFactory_ || !outFormat) {
        return E_INVALIDARG;
    }

    IDWriteFontCollection* collection = nullptr;
    std::wstring resolvedFamily = familyName;

    if (preferPrivateCollection && privateCollection_ && vazirmatnLoaded_) {
        UINT32 idx = 0;
        BOOL exists = FALSE;
        if (SUCCEEDED(privateCollection_->FindFamilyName(familyName.c_str(), &idx, &exists)) && exists) {
            collection = privateCollection_.Get();
        } else {
            resolvedFamily = L"Tahoma";
        }
    } else if (preferPrivateCollection && !vazirmatnLoaded_) {
        resolvedFamily = L"Tahoma";
    }

    ComPtr<IDWriteTextFormat> fmt;
    DGC_RETURN_IF_FAILED(dwriteFactory_->CreateTextFormat(
        resolvedFamily.c_str(),
        collection,
        weight,
        DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,
        fontSizeDip,
        localeName ? localeName : L"en-US",
        fmt.ReleaseAndGetAddressOf()));

    if (rtl) {
        fmt->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT);
    }
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    *outFormat = fmt.Detach();
    return S_OK;
}

HRESULT FontManager::CreateTextLayout(
    const std::wstring& text,
    IDWriteTextFormat* format,
    float maxWidthDip,
    float maxHeightDip,
    IDWriteTextLayout** outLayout) const {
    if (!dwriteFactory_ || !format || !outLayout) {
        return E_INVALIDARG;
    }

    ComPtr<IDWriteTextLayout> layout;
    DGC_RETURN_IF_FAILED(dwriteFactory_->CreateTextLayout(
        text.c_str(),
        static_cast<UINT32>(text.size()),
        format,
        maxWidthDip,
        maxHeightDip,
        layout.ReleaseAndGetAddressOf()));

    if (systemFallback_) {
        ComPtr<IDWriteTextLayout2> layout2;
        if (SUCCEEDED(layout.As(&layout2))) {
            layout2->SetFontFallback(systemFallback_.Get());
        }
    }

    *outLayout = layout.Detach();
    return S_OK;
}

}  // namespace dgc
