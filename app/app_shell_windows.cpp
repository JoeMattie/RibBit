// Built only for Windows: JUCE goes by the end of this file's name.
#include "app.h"

#include "shell/DoubleClickTime.h"
#include "shell/LessMovement.h"
#include "shell/LostReleases.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <commctrl.h>

namespace {

bool isTouchOrPen(WPARAM pointer)
{
    POINTER_INPUT_TYPE type = PT_POINTER;
    return GetPointerType(GET_POINTERID_WPARAM(pointer), &type) != 0 && (type == PT_TOUCH || type == PT_PEN);
}

// Windows still knows it while it takes a finger or a pen away. JUCE reads the place of a pen from the message.
LPARAM lastPlaceOf(WPARAM pointer)
{
    POINTER_INFO info{};
    GetPointerInfo(GET_POINTERID_WPARAM(pointer), &info);
    return MAKELPARAM(info.ptPixelLocation.x, info.ptPixelLocation.y);
}

bool isLastButtonUp(UINT message, WPARAM buttons)
{
    const auto isUp = message == WM_LBUTTONUP || message == WM_RBUTTONUP || message == WM_MBUTTONUP;
    return isUp && (buttons & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON)) == 0;
}

juce::ComponentPeer* peerOf(HWND window)
{
    for (int index = 0; index < juce::ComponentPeer::getNumPeers(); ++index)
        if (auto* peer = juce::ComponentPeer::getPeer(index); peer->getNativeHandle() == window)
            return peer;
    return nullptr;
}

LRESULT CALLBACK watchReleases(HWND window, UINT message, WPARAM first, LPARAM second, UINT_PTR id, DWORD_PTR)
{
    if (message == WM_NCDESTROY)
        RemoveWindowSubclass(window, watchReleases, id);
    const auto isFingerLost = message == WM_POINTERCAPTURECHANGED && isTouchOrPen(first);
    const auto result = isFingerLost ? DefSubclassProc(window, WM_POINTERUP, first, lastPlaceOf(first))
                                     : DefSubclassProc(window, message, first, second);
    if (isLastButtonUp(message, first))
        if (auto* peer = peerOf(window))
            iconsequence::releaseMouse(*peer);
    return result;
}

} // namespace

double iconsequence::systemDoubleClickTime()
{
    return GetDoubleClickTime();
}

bool iconsequence::systemShowsLessMovement()
{
    BOOL movesInWindows = TRUE; // "Animation effects" in the settings of Windows.
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &movesInWindows, 0);
    return movesInWindows == FALSE;
}

void iconsequence::catchLostReleases(void* window)
{
    constexpr UINT_PTR onlyOne = 1; // Another call for the same window replaces the first.
    SetWindowSubclass(static_cast<HWND>(window), watchReleases, onlyOne, 0);
}
