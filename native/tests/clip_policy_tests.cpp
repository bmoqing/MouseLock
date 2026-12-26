#include "../clip_policy.h"

#include <cstdio>

namespace
{
    bool TestExactMatchYields()
    {
        RECT locked{ 0, 0, 1920, 1080 };
        RECT virtualScreen{ 0, 0, 3840, 1080 };
        RECT target{};
        return !mouse_lock::ResolveScreenBoundsClipTarget(
            locked, locked, true, virtualScreen, target);
    }

    bool TestStricterWindowedGameClipsYield()
    {
        RECT locked{ 0, 0, 1920, 1080 };
        RECT virtualScreen{ 0, 0, 3840, 1080 };
        RECT target{};

        // 窗口化游戏客户区裁剪
        RECT gameClient{ 200, 120, 1480, 840 };
        if (mouse_lock::ResolveScreenBoundsClipTarget(
                locked, gameClient, true, virtualScreen, target))
            return false;

        // FPS 1x1 中心点锁定
        RECT fpsCenter{ 840, 480, 841, 481 };
        if (mouse_lock::ResolveScreenBoundsClipTarget(
                locked, fpsCenter, true, virtualScreen, target))
            return false;

        return true;
    }

    bool TestUnclippedMultiMonitorRelocks()
    {
        RECT locked{ 0, 0, 1920, 1080 };
        RECT virtualScreen{ 0, 0, 3840, 1080 };
        RECT target{};

        if (!mouse_lock::ResolveScreenBoundsClipTarget(
                locked, virtualScreen, true, virtualScreen, target))
            return false;

        return mouse_lock::SameRect(target, locked);
    }

    bool TestUnclippedSingleMonitorYields()
    {
        RECT locked{ 0, 0, 1920, 1080 };
        RECT virtualScreen{ 0, 0, 1920, 1080 };
        RECT target{};

        return !mouse_lock::ResolveScreenBoundsClipTarget(
            locked, virtualScreen, true, virtualScreen, target);
    }

    bool TestCrossMonitorRestrictedClipClampsIdempotently()
    {
        RECT locked{ 0, 0, 1920, 1080 };
        RECT virtualScreen{ 0, 0, 3840, 1080 };
        RECT crossWindow{ 1280, 100, 2560, 820 };
        RECT expected{ 1280, 100, 1920, 820 };
        RECT target{};

        if (!mouse_lock::ResolveScreenBoundsClipTarget(
                locked, crossWindow, true, virtualScreen, target))
            return false;
        if (!mouse_lock::SameRect(target, expected))
            return false;

        // 用交集结果再次校验必须让步（幂等，不抖动）
        RECT secondTarget{};
        return !mouse_lock::ResolveScreenBoundsClipTarget(
            locked, target, true, virtualScreen, secondTarget);
    }

    bool TestOtherMonitorClipRelocksToTargetMonitor()
    {
        RECT locked{ 0, 0, 1920, 1080 };
        RECT virtualScreen{ 0, 0, 3840, 1080 };
        RECT otherMonitorClip{ 2000, 100, 3000, 800 };
        RECT target{};

        if (!mouse_lock::ResolveScreenBoundsClipTarget(
                locked, otherMonitorClip, true, virtualScreen, target))
            return false;

        return mouse_lock::SameRect(target, locked);
    }

    bool TestMissingOrEmptyClipRelocks()
    {
        RECT locked{ 0, 0, 1920, 1080 };
        RECT virtualScreen{ 0, 0, 3840, 1080 };
        RECT empty{ 100, 100, 100, 100 };
        RECT target{};

        if (!mouse_lock::ResolveScreenBoundsClipTarget(
                locked, empty, false, virtualScreen, target) ||
            !mouse_lock::SameRect(target, locked))
            return false;

        target = {};
        return mouse_lock::ResolveScreenBoundsClipTarget(
                locked, empty, true, virtualScreen, target) &&
            mouse_lock::SameRect(target, locked);
    }

    bool TestNegativeCoordinateMonitor()
    {
        RECT leftMonitor{ -1920, 0, 0, 1080 };
        RECT virtualScreen{ -1920, 0, 1920, 1080 };
        RECT gameInLeft{ -1600, 100, -320, 820 };
        RECT target{};

        if (mouse_lock::ResolveScreenBoundsClipTarget(
                leftMonitor, gameInLeft, true, virtualScreen, target))
            return false;

        if (!mouse_lock::ResolveScreenBoundsClipTarget(
                leftMonitor, virtualScreen, true, virtualScreen, target))
            return false;

        return mouse_lock::SameRect(target, leftMonitor);
    }
}

int wmain()
{
    if (!TestExactMatchYields())
    {
        std::fprintf(stderr, "FAIL: ExactMatchYields\n");
        return 1;
    }
    if (!TestStricterWindowedGameClipsYield())
    {
        std::fprintf(stderr, "FAIL: StricterWindowedGameClipsYield\n");
        return 1;
    }
    if (!TestUnclippedMultiMonitorRelocks())
    {
        std::fprintf(stderr, "FAIL: UnclippedMultiMonitorRelocks\n");
        return 1;
    }
    if (!TestUnclippedSingleMonitorYields())
    {
        std::fprintf(stderr, "FAIL: UnclippedSingleMonitorYields\n");
        return 1;
    }
    if (!TestCrossMonitorRestrictedClipClampsIdempotently())
    {
        std::fprintf(stderr, "FAIL: CrossMonitorRestrictedClipClampsIdempotently\n");
        return 1;
    }
    if (!TestOtherMonitorClipRelocksToTargetMonitor())
    {
        std::fprintf(stderr, "FAIL: OtherMonitorClipRelocksToTargetMonitor\n");
        return 1;
    }
    if (!TestMissingOrEmptyClipRelocks())
    {
        std::fprintf(stderr, "FAIL: MissingOrEmptyClipRelocks\n");
        return 1;
    }
    if (!TestNegativeCoordinateMonitor())
    {
        std::fprintf(stderr, "FAIL: NegativeCoordinateMonitor\n");
        return 1;
    }

    std::puts("PASS: ScreenBounds clip yield policy");
    return 0;
}
