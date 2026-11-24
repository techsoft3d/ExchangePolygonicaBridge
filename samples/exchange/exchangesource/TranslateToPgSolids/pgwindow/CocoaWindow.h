#ifndef COCOA_WINDOW_H
#define COCOA_WINDOW_H

#ifdef __APPLE__

#include "IWindow.h"

// Implementation of IWindow interface for macOS (Cocoa).
// Polygonica draws into the NSView returned by Create.

class CocoaWindow : public IWindow {
private:
    void* m_window = nullptr;   // NSWindow*
    void* m_view = nullptr;     // NSView*
    PTDrawable m_drawable{};
    PTViewport m_vp{};

    void Redraw(const std::string& text);

public:
    WindowHandle Create(const std::string& caption, int x, int y, int width, int height) override;
    int Register(WindowHandle window, PTDrawable drawable, PTViewport vp) override;
    int Mouse(const std::string& text, PTNat32* x, PTNat32* y) override;
    int Text(const std::string& text) override;
    PTStatus Destroy(WindowHandle window) override;
    int DrawableCreate(PTEnvironment environment, WindowHandle window, PTDrawableOpts* options, PTDrawable* drawable) override;
};

#endif // __APPLE__
#endif // COCOA_WINDOW_H
