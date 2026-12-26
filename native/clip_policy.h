// 屏幕边界模式下的光标裁剪让步策略。
#pragma once

#include <windows.h>

namespace mouse_lock
{
    inline bool IsNonEmptyRect(const RECT& rect)
    {
        return rect.left < rect.right && rect.top < rect.bottom;
    }

    inline bool SameRect(const RECT& a, const RECT& b)
    {
        return a.left == b.left && a.top == b.top &&
               a.right == b.right && a.bottom == b.bottom;
    }

    inline bool IsRectContainedIn(const RECT& inner, const RECT& outer)
    {
        return IsNonEmptyRect(inner) &&
               IsNonEmptyRect(outer) &&
               inner.left >= outer.left &&
               inner.top >= outer.top &&
               inner.right <= outer.right &&
               inner.bottom <= outer.bottom;
    }

    inline bool IntersectRectBounds(const RECT& a, const RECT& b, RECT& out)
    {
        RECT intersected{
            a.left > b.left ? a.left : b.left,
            a.top > b.top ? a.top : b.top,
            a.right < b.right ? a.right : b.right,
            a.bottom < b.bottom ? a.bottom : b.bottom
        };
        if (!IsNonEmptyRect(intersected))
            return false;
        out = intersected;
        return true;
    }

    // 决定 ScreenBounds 模式下是否需要调用 ClipCursor 以及目标区域：
    // 1. 当前系统裁剪区已完全位于 lockedRect 内（含相等或更小，如窗口化游戏自带锁）时，
    //    返回 false 让步，避免把更严格的裁剪放宽回整屏。
    // 2. 当前系统裁剪区小于整个虚拟桌面（外部程序设置了受限裁剪）且与 lockedRect 相交时，
    //    返回 true 并输出二者交集，防止跨屏同时保留窗口侧约束。
    // 3. 其余情况（读取失败、未裁剪、或裁剪区完全落在其他屏幕）返回 true 并恢复 lockedRect。
    inline bool ResolveScreenBoundsClipTarget(const RECT& lockedRect,
                                              const RECT& currentClip,
                                              bool hasCurrentClip,
                                              const RECT& virtualScreen,
                                              RECT& targetOut)
    {
        if (!hasCurrentClip || !IsNonEmptyRect(currentClip))
        {
            targetOut = lockedRect;
            return true;
        }

        if (IsRectContainedIn(currentClip, lockedRect))
            return false;

        const bool isRestrictedClip =
            IsNonEmptyRect(virtualScreen) && !SameRect(currentClip, virtualScreen);
        if (isRestrictedClip)
        {
            RECT intersected{};
            if (IntersectRectBounds(currentClip, lockedRect, intersected))
            {
                targetOut = intersected;
                return !SameRect(currentClip, intersected);
            }
        }

        targetOut = lockedRect;
        return true;
    }
}
