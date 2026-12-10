#include <windows.h>

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow) {
    (void)hInst;
    (void)hPrev;
    (void)lpCmd;
    (void)nShow;
    MessageBoxW(NULL, L"Built & launched from AVIS Studio v2!", L"AVIS MSVC x64 Target", MB_OK | MB_ICONINFORMATION);
    return 0;
}
