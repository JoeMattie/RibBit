// Built only for Windows: JUCE goes by the end of this file's name.
#include "app.h"

#include "shell/DoubleClickTime.h"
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
    // JUCE asks Windows where the finger is, and Windows still knows its last place during this message.
    const auto isFingerLost = message == WM_POINTERCAPTURECHANGED && isTouchOrPen(first);
    const auto result = DefSubclassProc(window, isFingerLost ? WM_POINTERUP : message, first, second);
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

void iconsequence::catchLostReleases(void* window)
{
    constexpr UINT_PTR onlyOne = 1; // Another call for the same window replaces the first.
    SetWindowSubclass(static_cast<HWND>(window), watchReleases, onlyOne, 0);
}
