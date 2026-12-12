#if defined (__linux__) || defined (__FreeBSD__) || defined (__NetBSD__) || defined (__OpenBSD__)
    // The virtual pointer below replaces JUCE's X11 pointer query, whose
    // declaration needs X11's headers.
    #ifndef JUCE_GUI_BASICS_INCLUDE_XHEADERS
        #define JUCE_GUI_BASICS_INCLUDE_XHEADERS 1
    #endif
#endif

#include "jucewright.h"

#if JUCEWRIGHT_ENABLE_AUTOMATION
    #include "private/native_services.cpp"
#endif

#include "private/automation_public.cpp"

#if JUCEWRIGHT_ENABLE_AUTOMATION && (JUCE_LINUX || JUCE_BSD)
namespace jucewright
{
    namespace
    {
        // Where automation last put the pointer, in physical screen pixels.
        juce::Point<int> virtualPointer;
        juce::X11Symbols::XQueryPointer originalQueryPointer = nullptr;

        // X11's pointer query with the pointer where automation last put it;
        // the buttons, and the windows it reports, are still the real ones.
        Bool queryVirtualPointer (::Display* display, ::Window window, ::Window* root, ::Window* child, int* rootX, int* rootY, int* windowX, int* windowY, unsigned int* mask)
        {
            const auto result = originalQueryPointer (display, window, root, child, rootX, rootY, windowX, windowY, mask);
            *windowX += virtualPointer.x - *rootX;
            *windowY += virtualPointer.y - *rootY;
            *rootX = virtualPointer.x;
            *rootY = virtualPointer.y;
            return result;
        }
    }

    // As on macOS (see jucewright.mm): once automation sends pointer input,
    // JUCE's pointer queries in this app answer where it last put it, and
    // the real pointer is left alone.
    void setVirtualPointer (juce::Point<float> rawScreenPosition)
    {
        virtualPointer = juce::Desktop::getInstance().getDisplays().logicalToPhysical (rawScreenPosition).roundToInt();

        auto* symbols = juce::X11Symbols::getInstance();

        if (originalQueryPointer == nullptr)
        {
            originalQueryPointer = symbols->xQueryPointer;
            symbols->xQueryPointer = queryVirtualPointer;
        }
    }
}
#endif
