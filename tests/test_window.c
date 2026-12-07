/* Check the native renderer against an offscreen bitmap and exercise the
 * window procedure with a hidden window, without requiring manual dismissal.
 */
#include <windows.h>
#include <assert.h>
#include <stdio.h>

static void CALLBACK closeTestViewer(HWND window, UINT message,
                                     UINT_PTR timer, DWORD elapsed)
{
    (void)message;
    (void)elapsed;
    KillTimer(window, timer);
    PostMessageA(window, WM_CLOSE, 0, 0);
}

/* Exercise the real viewer message loop while keeping automated tests hidden. */
static BOOL showHiddenForTest(HWND window, int command)
{
    (void)command;
    assert(SetTimer(window, 1, 50, closeTestViewer) != 0);
    return ShowWindow(window, SW_HIDE);
}

#define ShowWindow showHiddenForTest
#include "../window.c"
#undef ShowWindow

int main(void)
{
    GraphicsState graphics = {0};
    RECT client = {0, 0, 635, 902}; /* Scale exactly 1; page origin (20,872). */
    HDC dc = CreateCompatibleDC(NULL);
    BITMAPINFO info = {0};
    void *pixels;
    HBITMAP bitmap;
    HGDIOBJ oldBitmap;
    WNDCLASSA windowClass = {0};
    HWND window;
    MSG message;

    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = 635;
    info.bmiHeader.biHeight = -902;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
    assert(dc != NULL && bitmap != NULL);
    oldBitmap = SelectObject(dc, bitmap);
    graphics.points[0] = (GraphicsPoint){100, 100, true};
    graphics.points[1] = (GraphicsPoint){300, 100, false};
    graphics.points[2] = (GraphicsPoint){100, 200, true};
    graphics.points[3] = (GraphicsPoint){300, 200, false};
    graphics.points[4] = (GraphicsPoint){400, 400, true};
    graphics.points[5] = (GraphicsPoint){500, 400, false};
    graphics.pointCount = 6;
    graphics.paintedCount = 4; /* Pending path must not appear. */
    drawPage(dc, &client, &graphics);
    assert(GetPixel(dc, 220, 772) == RGB(0, 0, 0));
    assert(GetPixel(dc, 220, 672) == RGB(0, 0, 0));
    assert(GetPixel(dc, 220, 722) == RGB(255, 255, 255)); /* No subpath join. */
    assert(GetPixel(dc, 470, 472) == RGB(255, 255, 255)); /* No pending line. */
    assert(GetPixel(dc, 220, 130) == RGB(255, 255, 255)); /* Y is inverted. */

    graphics.points[0] = (GraphicsPoint){-1e300, 100, true};
    graphics.points[1] = (GraphicsPoint){1e300, 100, false};
    graphics.paintedCount = 2;
    drawPage(dc, &client, &graphics);
    assert(GetPixel(dc, 220, 772) == RGB(0, 0, 0));
    assert(GetPixel(dc, 10, 772) == RGB(192, 192, 192)); /* Clipped to page. */
    client.right = 10;
    client.bottom = 10;
    drawPage(dc, &client, &graphics); /* Minimized/tiny client is safe. */

    windowClass.lpfnWndProc = viewerProc;
    windowClass.hInstance = GetModuleHandleA(NULL);
    windowClass.lpszClassName = "MiniPostScriptHiddenViewerTest";
    assert(RegisterClassA(&windowClass) != 0);
    window = CreateWindowExA(0, windowClass.lpszClassName, "Viewer test",
                             WS_OVERLAPPEDWINDOW, 0, 0, 635, 902,
                             NULL, NULL, windowClass.hInstance, &graphics);
    assert(window != NULL);
    assert((const GraphicsState *)GetWindowLongPtrA(window, GWLP_USERDATA) == &graphics);
    SendMessageA(window, WM_PAINT, 0, 0);
    assert(SetWindowPos(window, NULL, 0, 0, 400, 600,
                        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
    SendMessageA(window, WM_PAINT, 0, 0);
    assert(DestroyWindow(window));
    assert(PeekMessageA(&message, NULL, WM_QUIT, WM_QUIT, PM_REMOVE));
    assert(viewerShow(NULL) == -1);
    assert(viewerShow(&graphics) == 0);
    assert(viewerShow(&graphics) == 0); /* Reopening must not see stale WM_QUIT. */
    assert(!PeekMessageA(&message, NULL, WM_QUIT, WM_QUIT, PM_REMOVE));

    SelectObject(dc, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
    puts("Viewer tests passed.");
    return 0;
}
