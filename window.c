/*---------------------------------------------------------------------------------------
  File: window.c
  Main Functions: Win32 GDI Single-Page PostScript Stroke Viewer (A4 Ratio Sheet,
                  Flicker-Free Double Buffering, Esc to Close), with a GRAPHICS_HEADLESS
                  Non-Blocking Stub Mode
  Course: Advanced Data Structures (Prof. Lee Jong Yun)
  Owner: Akhtamov Azimjon
  Date: December 7, 2026
  Included functions: screenCoordinate()  [static, Win32]
                      drawPage()          [static, Win32]
                      viewerProc()        [static, Win32]
                      viewerShow()        [public]
  @Copyright by Chungbuk National University School of Computer Science
---------------------------------------------------------------------------------------*/

#if defined(_WIN32) && !defined(GRAPHICS_HEADLESS)

/* windows.h의 ERROR 매크로(0)와 interpreter.h의 ERROR(-1) 충돌 방지 */
#include <windows.h>
#undef ERROR
#include "interpreter.h"

/*---------------------------------------------------------------------------------------
  Interface: static int screenCoordinate(double value)
  Function:  Clamp a floating-point screen coordinate cleanly into safe Win32 GDI range.
  Parameters:
    - [in] value : Computed device pixel coordinate.
  Return:    Clamped integer pixel coordinate inside [-1000000, 1000000].
  Pre/Post:  Prevents signed integer overflow during extreme coordinate rendering.
---------------------------------------------------------------------------------------*/
static int screenCoordinate(double value) {
    if (value < -1000000.0) {
        return -1000000;
    }
    if (value > 1000000.0) {
        return 1000000;
    }
    return (int)value;
}

/*---------------------------------------------------------------------------------------
  Interface: static void drawPage(HDC dc, const RECT *client,
                                  const GraphicsState *graphics)
  Function:  Render the single A4 sheet using Azimjon's retained-stroke viewer layout
             and PostScript bottom-left coordinates (y upwards).
  Parameters:
    - [in,out] dc       : Target Win32 GDI device context (off-screen buffer).
    - [in]     client   : Client area bounds of the viewer window.
    - [in]     graphics : Read-only GraphicsState holding stroked vertices.
  Return:    None (void).
  Pre/Post:  Draws only committed points[0 .. paintedCount - 1]; pending points are
             ignored and clipping keeps all lines inside the A4 sheet.
---------------------------------------------------------------------------------------*/
static void drawPage(HDC dc, const RECT *client, const GraphicsState *graphics) {
    static const char kHint[] = "PostScript graphics - Esc or close window to return to terminal";
    double scaleX = (client->right - client->left - 40) / (double)GRAPHICS_PAGE_WIDTH;
    double scaleY = (client->bottom - client->top - 60) / (double)GRAPHICS_PAGE_HEIGHT;
    double scale  = (scaleX < scaleY) ? scaleX : scaleY;
    RECT   page;
    int    pageW;
    int    pageH;
    int    saved;
    int    i;

    FillRect(dc, client, (HBRUSH)GetStockObject(LTGRAY_BRUSH));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(30, 30, 30));
    SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    TextOutA(dc, 12, 8, kHint, (int)sizeof(kHint) - 1);

    if (scale <= 0.0) {
        return;
    }
    pageW       = (int)(GRAPHICS_PAGE_WIDTH * scale);
    pageH       = (int)(GRAPHICS_PAGE_HEIGHT * scale);
    page.left   = (client->right - pageW) / 2;
    page.top    = 30;
    page.right  = page.left + pageW;
    page.bottom = page.top + pageH;

    FillRect(dc, &page, (HBRUSH)GetStockObject(WHITE_BRUSH));
    FrameRect(dc, &page, (HBRUSH)GetStockObject(GRAY_BRUSH));

    saved = SaveDC(dc);
    if (saved == 0) {
        return;
    }
    IntersectClipRect(dc, page.left + 1, page.top + 1, page.right - 1, page.bottom - 1);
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

/*---------------------------------------------------------------------------------------
  Interface: static LRESULT CALLBACK viewerProc(HWND window, UINT message,
                                                WPARAM wParam, LPARAM lParam)
  Function:  Win32 window procedure: stores the GraphicsState pointer, paints through
             an off-screen buffer (no flicker), and closes cleanly on Esc or close.
  Parameters:
    - [in] window : Window handle.
    - [in] message: Win32 message identifier.
    - [in] wParam : Additional message parameter.
    - [in] lParam : Additional message parameter (CREATESTRUCTA* on WM_NCCREATE).
  Return:    Message processing status LRESULT.
  Pre/Post:  GraphicsState* lives in GWLP_USERDATA for the lifetime of the window.
---------------------------------------------------------------------------------------*/
static LRESULT CALLBACK viewerProc(HWND window, UINT message,
                                   WPARAM wParam, LPARAM lParam) {
    const GraphicsState *graphics = (const GraphicsState *)GetWindowLongPtrA(window, GWLP_USERDATA);

    switch (message) {
    case WM_NCCREATE: {
        const CREATESTRUCTA *creation = (const CREATESTRUCTA *)lParam;
        SetWindowLongPtrA(window, GWLP_USERDATA, (LONG_PTR)creation->lpCreateParams);
        return DefWindowProcA(window, message, wParam, lParam);
    }
    case WM_ERASEBKGND:
        return 1;   /* WM_PAINT가 전체를 다시 그리므로 배경 지우기 생략 */
    case WM_PAINT: {
        PAINTSTRUCT paint;
        RECT        client;
        HDC         dc = BeginPaint(window, &paint);
        HDC         mem;
        HBITMAP     bitmap;
        HGDIOBJ     oldBitmap;

        GetClientRect(window, &client);
        mem    = CreateCompatibleDC(dc);
        bitmap = CreateCompatibleBitmap(dc, client.right, client.bottom);
        if (mem != NULL && bitmap != NULL) {
            oldBitmap = SelectObject(mem, bitmap);
            if (graphics != NULL) {
                drawPage(mem, &client, graphics);
            }
            BitBlt(dc, 0, 0, client.right, client.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, oldBitmap);
        } else if (graphics != NULL) {
            drawPage(dc, &client, graphics);
        }
        if (bitmap != NULL) {
            DeleteObject(bitmap);
        }
        if (mem != NULL) {
            DeleteDC(mem);
        }
        EndPaint(window, &paint);
        return 0;
    }
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            DestroyWindow(window);
            return 0;
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcA(window, message, wParam, lParam);
}

/*---------------------------------------------------------------------------------------
  Interface: int viewerShow(const GraphicsState *graphics)
  Function:  Open the modal graphics viewer window on the rendered A4 page and run its
             message loop until the user closes the window (Esc or close button).
  Parameters:
    - [in] graphics : Read-only GraphicsState holding stroked vertices.
  Return:    OK (0) after the window closes; ERROR (-1) if graphics is NULL or the
             window cannot be created.
---------------------------------------------------------------------------------------*/
int viewerShow(const GraphicsState *graphics) {
    const char  className[] = "MiniPostScriptGraphicsViewer";
    HINSTANCE   instance    = GetModuleHandleA(NULL);
    WNDCLASSEXA wc          = { 0 };
    RECT        work;
    HWND        window;
    MSG         message;
    int         height      = 940;
    int         width;

    if (graphics == NULL) {
        return ERROR;
    }

    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = viewerProc;
    wc.hInstance     = instance;
    wc.hCursor       = LoadCursorA(NULL, IDC_ARROW);
    wc.lpszClassName = className;

    if (RegisterClassExA(&wc) == 0 &&
        GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return ERROR;
    }

    /* 작업 영역(작업 표시줄 제외) 높이에 맞춰 A4 비율 창 크기 결정 */
    if (SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0)) {
        int avail = (work.bottom - work.top) - 20;
        if (avail > 300 && avail < height) {
            height = avail;
        }
    }
    width = (int)((height - 100) * GRAPHICS_PAGE_WIDTH / (double)GRAPHICS_PAGE_HEIGHT) + 60;

    window = CreateWindowExA(0, className, "Mini PostScript - Graphics",
                             WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                             width, height, NULL, NULL, instance, (LPVOID)graphics);
    if (window == NULL) {
        return ERROR;
    }

    ShowWindow(window, SW_SHOWNORMAL);
    SetForegroundWindow(window);
    UpdateWindow(window);

    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return OK;
}

#else

#include "interpreter.h"

/*---------------------------------------------------------------------------------------
  Interface: int viewerShow(const GraphicsState *graphics)
  Function:  Headless / non-Windows fallback stub for viewerShow().
  Parameters:
    - [in] graphics : Read-only pointer to GraphicsState (unused in stub).
  Return:    OK (0) when compiled with GRAPHICS_HEADLESS; ERROR (-1) otherwise.
  Pre/Post:  Allows non-blocking execution of automated test suites.
---------------------------------------------------------------------------------------*/
int viewerShow(const GraphicsState *graphics) {
    (void)graphics;
#ifdef GRAPHICS_HEADLESS
    return OK;
#else
    return ERROR;
#endif
}

#endif
