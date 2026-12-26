// Per-Monitor DPI 辅助工具：缩放、字体查询与窗口尺寸适配。
#pragma once

#include <windows.h>
#include <cwchar>

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

namespace mouse_lock
{
    constexpr UINT kDefaultDpi = 96;

    inline int ScaleForDpi(int value, UINT dpi)
    {
        UINT safeDpi = dpi > 0 ? dpi : kDefaultDpi;
        return MulDiv(value, static_cast<int>(safeDpi), static_cast<int>(kDefaultDpi));
    }

    inline UINT GetSystemDpi()
    {
        using GetDpiForSystemFn = UINT(WINAPI*)();
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        if (user32)
        {
            auto getDpiForSystem = reinterpret_cast<GetDpiForSystemFn>(
                GetProcAddress(user32, "GetDpiForSystem"));
            if (getDpiForSystem)
            {
                UINT dpi = getDpiForSystem();
                if (dpi > 0)
                    return dpi;
            }
        }

        HDC dc = GetDC(nullptr);
        if (dc)
        {
            int dpi = GetDeviceCaps(dc, LOGPIXELSX);
            ReleaseDC(nullptr, dc);
            if (dpi > 0)
                return static_cast<UINT>(dpi);
        }
        return kDefaultDpi;
    }

    inline UINT GetMonitorDpi(HMONITOR monitor)
    {
        if (monitor)
        {
            using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
            static HMODULE shcore = LoadLibraryExW(
                L"shcore.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (shcore)
            {
                auto getDpiForMonitor = reinterpret_cast<GetDpiForMonitorFn>(
                    GetProcAddress(shcore, "GetDpiForMonitor"));
                if (getDpiForMonitor)
                {
                    UINT dpiX = 0;
                    UINT dpiY = 0;
                    if (SUCCEEDED(getDpiForMonitor(monitor, 0, &dpiX, &dpiY)) && dpiX > 0)
                        return dpiX;
                }
            }
        }
        return GetSystemDpi();
    }

    inline UINT GetWindowDpi(HWND hwnd)
    {
        if (hwnd)
        {
            using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
            HMODULE user32 = GetModuleHandleW(L"user32.dll");
            if (user32)
            {
                auto getDpiForWindow = reinterpret_cast<GetDpiForWindowFn>(
                    GetProcAddress(user32, "GetDpiForWindow"));
                if (getDpiForWindow)
                {
                    UINT dpi = getDpiForWindow(hwnd);
                    if (dpi > 0)
                        return dpi;
                }
            }

            HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
            if (monitor)
                return GetMonitorDpi(monitor);
        }
        return GetSystemDpi();
    }

    inline BOOL AdjustWindowRectForDpi(RECT* rect, DWORD style, BOOL hasMenu,
                                      DWORD exStyle, UINT dpi)
    {
        UINT safeDpi = dpi > 0 ? dpi : kDefaultDpi;
        using AdjustWindowRectExForDpiFn = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT);
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        if (user32)
        {
            auto adjustForDpi = reinterpret_cast<AdjustWindowRectExForDpiFn>(
                GetProcAddress(user32, "AdjustWindowRectExForDpi"));
            if (adjustForDpi)
                return adjustForDpi(rect, style, hasMenu, exStyle, safeDpi);
        }
        return AdjustWindowRectEx(rect, style, hasMenu, exStyle);
    }

    inline bool GetMessageFontLogFontForDpi(UINT dpi, LOGFONTW& outLogFont)
    {
        UINT safeDpi = dpi > 0 ? dpi : kDefaultDpi;
        NONCLIENTMETRICSW ncm{};
        ncm.cbSize = sizeof(ncm);

        using SystemParametersInfoForDpiFn = BOOL(WINAPI*)(UINT, UINT, PVOID, UINT, UINT);
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        auto spiForDpi = user32
            ? reinterpret_cast<SystemParametersInfoForDpiFn>(
                GetProcAddress(user32, "SystemParametersInfoForDpi"))
            : nullptr;

        bool ok = false;
        if (spiForDpi && spiForDpi(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0, safeDpi))
        {
            ok = true;
        }
        else if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
        {
            UINT systemDpi = GetSystemDpi();
            if (systemDpi == 0)
                systemDpi = kDefaultDpi;
            ncm.lfMessageFont.lfHeight = MulDiv(ncm.lfMessageFont.lfHeight,
                static_cast<int>(safeDpi), static_cast<int>(systemDpi));
            ok = true;
        }

        if (ok && ncm.lfMessageFont.lfHeight != 0)
        {
            outLogFont = ncm.lfMessageFont;
            outLogFont.lfQuality = CLEARTYPE_QUALITY;
            return true;
        }

        outLogFont = LOGFONTW{};
        outLogFont.lfHeight = -MulDiv(9, static_cast<int>(safeDpi), 72);
        outLogFont.lfWeight = FW_NORMAL;
        outLogFont.lfCharSet = DEFAULT_CHARSET;
        outLogFont.lfQuality = CLEARTYPE_QUALITY;
        outLogFont.lfPitchAndFamily = DEFAULT_PITCH;
        wcscpy_s(outLogFont.lfFaceName, L"Microsoft YaHei UI");
        return false;
    }

    inline UINT ComputeLayoutDpi(UINT windowDpi, LONG fontHeight)
    {
        UINT safeDpi = windowDpi > 0 ? windowDpi : kDefaultDpi;
        LONG absHeight = fontHeight < 0 ? -fontHeight : fontHeight;
        UINT fontDpi = absHeight > 0
            ? static_cast<UINT>(MulDiv(static_cast<int>(absHeight),
                static_cast<int>(kDefaultDpi), 12))
            : safeDpi;
        UINT layoutDpi = fontDpi > safeDpi ? fontDpi : safeDpi;
        if (layoutDpi < 72)
            layoutDpi = 72;
        if (layoutDpi > 480)
            layoutDpi = 480;
        return layoutDpi;
    }

    inline UINT GetLayoutDpiForDpi(UINT windowDpi)
    {
        LOGFONTW lf{};
        GetMessageFontLogFontForDpi(windowDpi, lf);
        return ComputeLayoutDpi(windowDpi, lf.lfHeight);
    }

    inline HFONT CreateUiFontForDpi(UINT dpi, bool bold, LOGFONTW* outLogFont = nullptr)
    {
        UINT safeDpi = dpi > 0 ? dpi : kDefaultDpi;
        LOGFONTW lf{};
        GetMessageFontLogFontForDpi(safeDpi, lf);
        if (bold)
            lf.lfWeight = FW_BOLD;
        if (outLogFont)
            *outLogFont = lf;

        HFONT font = CreateFontIndirectW(&lf);
        if (font)
            return font;

        return CreateFontW(
            -MulDiv(9, static_cast<int>(safeDpi), 72), 0, 0, 0,
            bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
    }

    inline POINT ClampMinTrackSizeToWorkArea(POINT scaledMinSize, const RECT& workArea)
    {
        const LONG workWidth = workArea.right - workArea.left;
        const LONG workHeight = workArea.bottom - workArea.top;
        if (workWidth > 0 && scaledMinSize.x > workWidth)
            scaledMinSize.x = workWidth;
        if (workHeight > 0 && scaledMinSize.y > workHeight)
            scaledMinSize.y = workHeight;
        return scaledMinSize;
    }
}
