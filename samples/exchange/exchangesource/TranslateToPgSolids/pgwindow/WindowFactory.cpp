#include "IWindow.h"

#ifdef _WIN32
#include "WindowsWindow.h"
#elif defined(__APPLE__)
#include "CocoaWindow.h"
#else
#include "X11Window.h"
#endif

std::unique_ptr<IWindow> CreatePlatformWindow() {
#ifdef _WIN32
    return std::make_unique<WindowsWindow>();
#elif defined(__APPLE__)
    return std::make_unique<CocoaWindow>();
#else
    return std::make_unique<X11Window>();
#endif
}
