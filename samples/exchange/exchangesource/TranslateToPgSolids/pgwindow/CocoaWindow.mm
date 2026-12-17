#ifdef __APPLE__

#import <Cocoa/Cocoa.h>
#include "CocoaWindow.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

// View that Polygonica renders into. Flipped so that coordinates start at the
// top left, like the Windows and X11 windows.
@interface PGView : NSView
@end

@implementation PGView
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)isFlipped { return YES; }
@end

// Process all pending events without waiting.
static void PumpEvents()
{
    for (;;) {
        @autoreleasepool {
            NSEvent* e = [NSApp nextEventMatchingMask:NSEventMaskAny
                                            untilDate:[NSDate distantPast]
                                               inMode:NSDefaultRunLoopMode
                                              dequeue:YES];
            if (!e)
                break;
            [NSApp sendEvent:e];
        }
    }
}

WindowHandle CocoaWindow::Create(const std::string& caption, int x, int y, int width, int height)
{
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp finishLaunching];

    NSWindow* window = [[NSWindow alloc]
        initWithContentRect:NSMakeRect(x, y, width, height)
                  styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable)
                    backing:NSBackingStoreBuffered
                      defer:NO];
    [window setTitle:[NSString stringWithUTF8String:caption.c_str()]];
    [window setReleasedWhenClosed:NO];

    PGView* view = [[PGView alloc] initWithFrame:NSMakeRect(0, 0, width, height)];
    [window setContentView:view];
    [window center];
    [window makeKeyAndOrderFront:nil];
    [window makeFirstResponder:view];
    [NSApp activateIgnoringOtherApps:YES];
    PumpEvents();

    // Keep the window and view alive for the lifetime of the sample.
    m_window = (__bridge_retained void*)window;
    m_view = (__bridge_retained void*)view;
    return m_view;
}

int CocoaWindow::DrawableCreate(PTEnvironment environment, WindowHandle window, PTDrawableOpts* options, PTDrawable* drawable)
{
    return PFDrawableCreate(environment, window, options, drawable);
}

int CocoaWindow::Register(WindowHandle window, PTDrawable drawable, PTViewport vp)
{
    m_view = window;
    m_drawable = drawable;
    m_vp = vp;
    return 0;
}

void CocoaWindow::Redraw(const std::string& text)
{
    if (m_drawable && m_vp)
        PFDrawableRender(m_drawable, m_vp, PV_RENDER_MODE_SOLID);

    NSWindow* window = (__bridge NSWindow*)m_window;
    if (window && !text.empty()) {
        if (@available(macOS 11.0, *))
            [window setSubtitle:[NSString stringWithUTF8String:text.c_str()]];
    }
}

int CocoaWindow::Mouse(const std::string& text, PTNat32* x, PTNat32* y)
{
    NSWindow* window = (__bridge NSWindow*)m_window;
    NSView* view = (__bridge NSView*)m_view;
    if (!window || !view) {
        printf("%s", text.c_str());
        getchar();
        return 0;
    }

    Redraw(text);
    NSPoint last = NSZeroPoint;

    for (;;) {
        @autoreleasepool {
            NSEvent* e = [NSApp nextEventMatchingMask:NSEventMaskAny
                                            untilDate:[NSDate distantFuture]
                                               inMode:NSDefaultRunLoopMode
                                              dequeue:YES];
            if (!e)
                continue;

            NSEventType type = [e type];
            if ([e window] == window) {
                NSPoint p = [view convertPoint:[e locationInWindow] fromView:nil];
                switch (type) {
                    case NSEventTypeKeyDown:
                        // Any key ends the wait, as in the X11 window.
                        return 0;

                    case NSEventTypeLeftMouseDown:
                        last = p;
                        if ([e clickCount] == 2) {
                            // Polygonica picks in drawable pixels. If the view
                            // uses a high-resolution surface, convert to pixels.
                            CGFloat scale = [view wantsBestResolutionOpenGLSurface] ? [window backingScaleFactor] : 1.0;
                            *x = (PTNat32)std::max<CGFloat>(0.0, p.x * scale);
                            *y = (PTNat32)std::max<CGFloat>(0.0, p.y * scale);
                            return 0;
                        }
                        break;

                    case NSEventTypeLeftMouseDragged: {
                        int dx = (int)(p.x - last.x);
                        int dy = (int)(p.y - last.y);
                        last = p;
                        PFViewportOrbit(m_vp, dx * -1, dy);
                        Redraw(text);
                        break;
                    }

                    case NSEventTypeRightMouseDown:
                        last = p;
                        break;

                    case NSEventTypeRightMouseDragged: {
                        double dy = p.y - last.y;
                        last = p;
                        PFViewportZoom(m_vp, pow(1.01, dy));
                        Redraw(text);
                        break;
                    }

                    default:
                        break;
                }
            }

            [NSApp sendEvent:e];

            if (type == NSEventTypeAppKitDefined)
                Redraw(text);

            // Closing the window ends the sample.
            if (![window isVisible])
                exit(0);
        }
    }
}

int CocoaWindow::Text(const std::string& text)
{
    PTNat32 dummy_x = 0, dummy_y = 0;
    return Mouse(text, &dummy_x, &dummy_y);
}

PTStatus CocoaWindow::Destroy(WindowHandle window)
{
    NSWindow* w = (__bridge NSWindow*)m_window;
    if (!w)
        return PV_STATUS_BAD_CALL;
    [w close];
    return PV_STATUS_OK;
}

#endif // __APPLE__
