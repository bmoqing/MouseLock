// 指针输入来源识别与数位笔/触控让步策略。
#pragma once

#include <windows.h>

namespace mouse_lock
{
    constexpr ULONG_PTR kPenOrTouchSignatureMask = 0xFFFFFF00ULL;
    constexpr ULONG_PTR kPenOrTouchSignature = 0xFF515700ULL;
    constexpr ULONGLONG kPenToMouseResumeGraceMs = 150;
    constexpr int kMouseResumeDistanceThreshold = 6;

    inline bool IsPenOrTouchExtraInfo(ULONG_PTR extraInfo)
    {
        return (extraInfo & kPenOrTouchSignatureMask) == kPenOrTouchSignature;
    }

    inline bool IsRelativePhysicalMouseInput(const RAWMOUSE& mouse)
    {
        return (mouse.usFlags & MOUSE_MOVE_ABSOLUTE) == 0 &&
            (mouse.lLastX != 0 || mouse.lLastY != 0 || mouse.usButtonFlags != 0);
    }

    inline bool IsAbsolutePointerMouseInput(const RAWMOUSE& mouse)
    {
        return (mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0;
    }

    inline POINT ClampPointToRect(POINT pt, const RECT& rect)
    {
        if (rect.right <= rect.left || rect.bottom <= rect.top)
            return pt;

        if (pt.x < rect.left)
            pt.x = rect.left;
        else if (pt.x >= rect.right)
            pt.x = rect.right - 1;

        if (pt.y < rect.top)
            pt.y = rect.top;
        else if (pt.y >= rect.bottom)
            pt.y = rect.bottom - 1;

        return pt;
    }

    struct PenInputYieldTracker
    {
        bool penActive = false;
        ULONGLONG lastPenTick = 0;
        int mouseResumeDistance = 0;

        bool OnPenInput(ULONGLONG nowTick)
        {
            lastPenTick = nowTick;
            mouseResumeDistance = 0;
            if (!penActive)
            {
                penActive = true;
                return true;
            }
            return false;
        }

        void OnAbsoluteMouseInput(ULONGLONG nowTick)
        {
            if (penActive)
            {
                lastPenTick = nowTick;
                mouseResumeDistance = 0;
            }
        }

        bool OnPhysicalMouseInput(int deltaX, int deltaY, bool hasButtonActivity,
                                  ULONGLONG nowTick)
        {
            if (!penActive)
                return false;

            if (nowTick < lastPenTick ||
                (nowTick - lastPenTick) < kPenToMouseResumeGraceMs)
                return false;

            if (hasButtonActivity)
            {
                penActive = false;
                mouseResumeDistance = 0;
                return true;
            }

            const int absDx = deltaX < 0 ? -deltaX : deltaX;
            const int absDy = deltaY < 0 ? -deltaY : deltaY;
            mouseResumeDistance += absDx + absDy;
            if (mouseResumeDistance >= kMouseResumeDistanceThreshold)
            {
                penActive = false;
                mouseResumeDistance = 0;
                return true;
            }
            return false;
        }

        void Reset()
        {
            penActive = false;
            lastPenTick = 0;
            mouseResumeDistance = 0;
        }
    };
}
