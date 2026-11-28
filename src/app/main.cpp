#include "dgc/app/Application.hpp"

#include <windows.h>
#include <cstring>

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/, PWSTR pCmdLine, int nCmdShow) {
    bool enforceSingleInstance = true;
    if (pCmdLine && std::wcsstr(pCmdLine, L"--allow-multiple") != nullptr) {
        enforceSingleInstance = false;
    }
    dgc::Application app;
    return app.Run(hInstance, nCmdShow, enforceSingleInstance);
}
