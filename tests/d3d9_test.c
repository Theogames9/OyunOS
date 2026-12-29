/* A tiny Direct3D 9 "game" that draws for twenty seconds. */
#include <windows.h>
#include <d3d9.h>

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR args, int show)
{
    WNDCLASSA c = { .lpfnWndProc = DefWindowProcA, .hInstance = inst,
                    .lpszClassName = "t" };
    RegisterClassA(&c);
    HWND w = CreateWindowA("t", "t", WS_POPUP | WS_VISIBLE, 0, 0, 1280, 720,
                           NULL, NULL, inst, NULL);
    IDirect3D9 *d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!d3d) return 2;
    D3DPRESENT_PARAMETERS pp = { .Windowed = TRUE, .hDeviceWindow = w,
        .SwapEffect = D3DSWAPEFFECT_DISCARD, .BackBufferFormat = D3DFMT_X8R8G8B8,
        .BackBufferWidth = 1280, .BackBufferHeight = 720 };
    IDirect3DDevice9 *dev;
    if (FAILED(IDirect3D9_CreateDevice(d3d, 0, D3DDEVTYPE_HAL, w,
            D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &dev))) return 3;
    DWORD end = GetTickCount() + 20000;
    while (GetTickCount() < end) {
        MSG m;
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
        IDirect3DDevice9_Clear(dev, 0, NULL, D3DCLEAR_TARGET, 0xff3060a0, 1, 0);
        IDirect3DDevice9_Present(dev, NULL, NULL, NULL, NULL);
    }
    return 0;
}
