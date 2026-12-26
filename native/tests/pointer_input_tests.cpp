#include "../pointer_input_policy.h"

#include <cstdio>

namespace
{
    bool TestExtraInfoPenAndTouchDetection()
    {
        return mouse_lock::IsPenOrTouchExtraInfo(0xFF515700ULL) &&
            mouse_lock::IsPenOrTouchExtraInfo(0xFF515701ULL) &&
            mouse_lock::IsPenOrTouchExtraInfo(0xFF515780ULL) &&
            mouse_lock::IsPenOrTouchExtraInfo(0xFF515781ULL) &&
            !mouse_lock::IsPenOrTouchExtraInfo(0) &&
            !mouse_lock::IsPenOrTouchExtraInfo(0x12345678ULL);
    }

    bool TestRawMouseClassification()
    {
        RAWMOUSE relativeMove{};
        relativeMove.usFlags = MOUSE_MOVE_RELATIVE;
        relativeMove.lLastX = 3;
        relativeMove.lLastY = -2;
        if (!mouse_lock::IsRelativePhysicalMouseInput(relativeMove) ||
            mouse_lock::IsAbsolutePointerMouseInput(relativeMove))
            return false;

        RAWMOUSE buttonOnly{};
        buttonOnly.usFlags = MOUSE_MOVE_RELATIVE;
        buttonOnly.usButtonFlags = RI_MOUSE_LEFT_BUTTON_DOWN;
        if (!mouse_lock::IsRelativePhysicalMouseInput(buttonOnly) ||
            mouse_lock::IsAbsolutePointerMouseInput(buttonOnly))
            return false;

        RAWMOUSE emptyRelative{};
        emptyRelative.usFlags = MOUSE_MOVE_RELATIVE;
        if (mouse_lock::IsRelativePhysicalMouseInput(emptyRelative) ||
            mouse_lock::IsAbsolutePointerMouseInput(emptyRelative))
            return false;

        RAWMOUSE absoluteMove{};
        absoluteMove.usFlags = MOUSE_MOVE_ABSOLUTE;
        absoluteMove.lLastX = 32768;
        absoluteMove.lLastY = 32768;
        return !mouse_lock::IsRelativePhysicalMouseInput(absoluteMove) &&
            mouse_lock::IsAbsolutePointerMouseInput(absoluteMove);
    }

    bool TestPenYieldAndResumeTracker()
    {
        mouse_lock::PenInputYieldTracker tracker;

        if (!tracker.OnPenInput(1000) || !tracker.penActive)
            return false;
        if (tracker.OnPenInput(1020) || !tracker.penActive)
            return false;

        // Physical mouse jitter inside the grace period must not resume lock.
        if (tracker.OnPhysicalMouseInput(20, 20, false, 1100) || !tracker.penActive)
            return false;

        // Absolute pointer events extend the pen session timestamp.
        tracker.OnAbsoluteMouseInput(1120);
        if (tracker.OnPhysicalMouseInput(20, 20, false, 1200) || !tracker.penActive)
            return false;

        // Tiny desk vibration after the grace period must not resume yet.
        if (tracker.OnPhysicalMouseInput(1, -1, false, 1300) || !tracker.penActive)
            return false;

        // Reaching the distance threshold resumes lock cleanly.
        if (!tracker.OnPhysicalMouseInput(3, 1, false, 1320) || tracker.penActive)
            return false;

        // Mouse button activity after the grace period resumes immediately.
        if (!tracker.OnPenInput(2000) || !tracker.penActive)
            return false;
        if (!tracker.OnPhysicalMouseInput(0, 0, true, 2200) || tracker.penActive)
            return false;

        return true;
    }

    bool TestClampPointToRect()
    {
        RECT bounds{ 100, 200, 500, 600 };
        POINT clampedLow = mouse_lock::ClampPointToRect(POINT{ 10, 20 }, bounds);
        POINT clampedHigh = mouse_lock::ClampPointToRect(POINT{ 500, 600 }, bounds);
        POINT inside = mouse_lock::ClampPointToRect(POINT{ 250, 350 }, bounds);
        RECT emptyRect{ 0, 0, 0, 0 };
        POINT untouched = mouse_lock::ClampPointToRect(POINT{ 42, 84 }, emptyRect);

        return clampedLow.x == 100 && clampedLow.y == 200 &&
            clampedHigh.x == 499 && clampedHigh.y == 599 &&
            inside.x == 250 && inside.y == 350 &&
            untouched.x == 42 && untouched.y == 84;
    }
}

int wmain()
{
    if (!TestExtraInfoPenAndTouchDetection())
    {
        std::fprintf(stderr, "FAIL: IsPenOrTouchExtraInfo\n");
        return 1;
    }
    if (!TestRawMouseClassification())
    {
        std::fprintf(stderr, "FAIL: RawMouse classification\n");
        return 1;
    }
    if (!TestPenYieldAndResumeTracker())
    {
        std::fprintf(stderr, "FAIL: PenInputYieldTracker\n");
        return 1;
    }
    if (!TestClampPointToRect())
    {
        std::fprintf(stderr, "FAIL: ClampPointToRect\n");
        return 1;
    }

    std::puts("PASS: pen/touch yield and physical mouse resume policy");
    return 0;
}
