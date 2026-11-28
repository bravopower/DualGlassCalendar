#include "TestFramework.hpp"

#include "dgc/composition/BackdropController.hpp"
#include "dgc/graphics/GraphicsDevice.hpp"
#include "dgc/system/SingleInstance.hpp"
#include "dgc/window/FloatingWindow.hpp"

TEST_CASE("Phase1: GraphicsDevice + SwapChainForComposition + Resize + Recovery") {
    dgc::GraphicsDevice gfx;
    const HRESULT initHr = gfx.Initialize(360, 400, 96.0f);
    REQUIRE(SUCCEEDED(initHr));
    CHECK(gfx.IsInitialized());
    CHECK(gfx.GetD2DContext() != nullptr);
    CHECK(gfx.GetDWriteFactory() != nullptr);
    CHECK(gfx.GetSwapChain() != nullptr);

    DXGI_SWAP_CHAIN_DESC1 desc{};
    REQUIRE(SUCCEEDED(gfx.GetSwapChain()->GetDesc1(&desc)));
    CHECK_EQ(desc.Format, DXGI_FORMAT_B8G8R8A8_UNORM);
    CHECK_EQ(desc.AlphaMode, DXGI_ALPHA_MODE_PREMULTIPLIED);
    CHECK_EQ(desc.SwapEffect, DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL);

    CHECK(SUCCEEDED(gfx.Resize(480, 520, 144.0f)));
    CHECK_EQ(gfx.WidthPx(), 480u);
    CHECK_EQ(gfx.HeightPx(), 520u);

    CHECK(SUCCEEDED(gfx.RecoverDevice(480, 520, 144.0f)));
    CHECK(gfx.IsInitialized());
    gfx.Shutdown();
    CHECK(!gfx.IsInitialized());
}

TEST_CASE("Phase1: FloatingWindow creates, switches backdrops, resizes, and cleans up") {
    dgc::FloatingWindow win;
    dgc::WindowConfig cfg{};
    cfg.widthDip = 360;
    cfg.heightDip = 400;
    cfg.useNoRedirectionBitmap = true;
    cfg.backdropMode = dgc::BackdropMode::Acrylic;

    REQUIRE(win.Create(::GetModuleHandleW(nullptr), cfg));
    CHECK(win.Handle() != nullptr);
    CHECK(win.IsGraphicsReady());

    // Validate all backdrop modes without crash and inspect OS compatibility
    for (auto mode : {dgc::BackdropMode::Acrylic,
                      dgc::BackdropMode::Mica,
                      dgc::BackdropMode::MicaAlt,
                      dgc::BackdropMode::Direct2DFallback}) {
        win.SetBackdropMode(mode);
        const auto status = win.GetBackdropStatus();
        CHECK_EQ(status.requestedMode, mode);
    }

    win.SetAlwaysOnTop(true);
    CHECK(win.IsAlwaysOnTop());
    win.SetAlwaysOnTop(false);
    CHECK(!win.IsAlwaysOnTop());

    win.SetPositionLocked(true);
    CHECK(win.IsPositionLocked());

    // Simulate resize + paint
    ::SetWindowPos(win.Handle(), nullptr, 0, 0, 420, 460, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    ::UpdateWindow(win.Handle());

    win.Destroy();
    CHECK(win.Handle() == nullptr);
}

TEST_CASE("Phase1: SingleInstance blocks duplicate mutex acquisition") {
    const wchar_t* testMutex = L"Local\\DGC_UnitTest_UniqueMutex_918273";
    dgc::SingleInstance first(testMutex);
    CHECK(first.IsPrimaryInstance());

    dgc::SingleInstance second(testMutex);
    CHECK(!second.IsPrimaryInstance());
}
