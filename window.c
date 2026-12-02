#include "graphics.h"

#if defined(_WIN32) && !defined(GRAPHICS_HEADLESS)
#include <windows.h>

/* Drawing uses PostScript coordinates: origin at bottom left, y upwards.
 * Fit the A4 page into the client area while preserving its aspect ratio.
 */
static int screenCoordinate(double value)
{
    /* Bound conversion to a GDI integer, including extreme finite operands. */
    if (value < -1000000.0) return -1000000;
    if (value > 1000000.0) return 1000000;
    return (int)value;
}

static void drawPage(HDC dc, const RECT *client, const GraphicsState *graphics)
{
    double scaleX = (client->right - client->left - 40) /
                    (double)GRAPHICS_PAGE_WIDTH;
    double scaleY = (client->bottom - client->top - 60) /
                    (double)GRAPHICS_PAGE_HEIGHT;
    double scale = scaleX < scaleY ? scaleX : scaleY;
    RECT page;
    int saved;
    int i;

    FillRect(dc, client, (HBRUSH)GetStockObject(LTGRAY_BRUSH));
    if (scale <= 0) return;
    page.left = (client->right - (int)(GRAPHICS_PAGE_WIDTH * scale)) / 2;
    page.top = 30;
    page.right = page.left + (int)(GRAPHICS_PAGE_WIDTH * scale);
    page.bottom = page.top + (int)(GRAPHICS_PAGE_HEIGHT * scale);
    SetBkMode(dc, TRANSPARENT);
    TextOutA(dc, 12, 8, "PostScript graphics - close window to return to terminal",
             (int)sizeof("PostScript graphics - close window to return to terminal") - 1);
    FillRect(dc, &page, (HBRUSH)GetStockObject(WHITE_BRUSH));
    FrameRect(dc, &page, (HBRUSH)GetStockObject(GRAY_BRUSH));

    saved = SaveDC(dc);
    if (saved == 0) return;
    IntersectClipRect(dc, page.left + 1, page.top + 1,
                      page.right - 1, page.bottom - 1);
    SelectObject(dc, GetStockObject(BLACK_PEN));
    for (i = 0; i < graphics->paintedCount; ++i) {
        const GraphicsPoint *point = &graphics->points[i];
        int x = screenCoordinate(page.left + point->x * scale);
        int y = screenCoordinate(page.bottom - point->y * scale);
        if (point->startsSubpath) {
            MoveToEx(dc, x, y, NULL);
        } else {
            LineTo(dc, x, y);
        }
    }
    RestoreDC(dc, saved);
}

static LRESULT CALLBACK viewerProc(HWND window, UINT message,
                                   WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_NCCREATE: {
        const CREATESTRUCTA *creation = (const CREATESTRUCTA *)lParam;
        SetWindowLongPtrA(window, GWLP_USERDATA, (LONG_PTR)creation->lpCreateParams);
        return TRUE;
    }
    case WM_PAINT: {
        const GraphicsState *graphics = (const GraphicsState *)
            GetWindowLongPtrA(window, GWLP_USERDATA);
        PAINTSTRUCT paint;
        RECT client;
        HDC dc = BeginPaint(window, &paint);
        GetClientRect(window, &client);
        if (graphics != NULL) drawPage(dc, &client, graphics);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcA(window, message, wParam, lParam);
    }
}

int viewerShow(const GraphicsState *graphics)
{
    const char className[] = "MiniPostScriptGraphicsViewer";
    HINSTANCE instance = GetModuleHandleA(NULL);
    WNDCLASSA windowClass = {0};
    HWND window;
    MSG message;
    int status;

    if (graphics == NULL) return -1;
    windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = viewerProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursor(NULL, IDC_ARROW);
    windowClass.lpszClassName = className;
    if (!RegisterClassA(&windowClass) &&
        GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return -1;
    window = CreateWindowExA(0, className, "Mini PostScript - Graphics",
                             WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                             680, 940, NULL, NULL, instance, (LPVOID)graphics);
    if (window == NULL) return -1;
    ShowWindow(window, SW_SHOWNORMAL);
    UpdateWindow(window);
    while ((status = GetMessageA(&message, NULL, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    if (status == -1) {
        DestroyWindow(window);
        /* Remove the WM_QUIT posted by WM_DESTROY before a later showpage. */
        PeekMessageA(&message, NULL, WM_QUIT, WM_QUIT, PM_REMOVE);
        return -1;
    }
    return 0;
}

#else
int viewerShow(const GraphicsState *graphics)
{
    (void)graphics;
#ifdef GRAPHICS_HEADLESS
    return 0;
#else
    return -1; /* Native viewer is currently supported on Windows. */
#endif
}
#endif
