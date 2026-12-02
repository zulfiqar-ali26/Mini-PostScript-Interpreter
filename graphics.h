#ifndef GRAPHICS_H
#define GRAPHICS_H

#include <stdbool.h>

#define MAX_PAGE_POINTS 4096
#define GRAPHICS_PAGE_WIDTH 595
#define GRAPHICS_PAGE_HEIGHT 842

typedef struct {
    double x;
    double y;
    bool startsSubpath;
} GraphicsPoint;

typedef struct {
    bool hasPoint;
    double x;
    double y;
    GraphicsPoint points[MAX_PAGE_POINTS];
    int pointCount;
    int paintedCount;
} GraphicsState;

/* Returns 0 after the window closes, -1 on failure. The page is read-only.
 * GRAPHICS_HEADLESS is for automated handler tests and console-only builds.
 */
int viewerShow(const GraphicsState *graphics);

#endif
