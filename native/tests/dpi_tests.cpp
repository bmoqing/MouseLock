#include "../dpi_helpers.h"
#include "../settings.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

namespace
{
    struct ChildInfo
    {
        HWND hwnd = nullptr;
        int id = 0;
        RECT rect{};
        HFONT font = nullptr;
        LONG absFontHeight = 0;
    };

    struct CollectCtx
    {
        HWND parent = nullptr;
        std::vector<ChildInfo>* children = nullptr;
    };

    LRESULT CALLBACK TestHostWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        if (msg == WM_COMMAND || msg == WM_NOTIFY || msg == WM_SIZE ||
            msg == WM_GETMINMAXINFO || msg == WM_DPICHANGED ||
            msg == WM_CTLCOLORSTATIC || msg == WM_CTLCOLORBTN)
        {
            LRESULT settingsResult = 0;
            if (HandleSettingsMessage(hwnd, msg, wp, lp, settingsResult))
                return settingsResult;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    BOOL CALLBACK CollectDirectChildrenProc(HWND child, LPARAM lp)
    {
        auto* ctx = reinterpret_cast<CollectCtx*>(lp);
        if (!ctx || GetParent(child) != ctx->parent)
            return TRUE;

        RECT rect{};
        GetWindowRect(child, &rect);
        MapWindowPoints(nullptr, ctx->parent, reinterpret_cast<POINT*>(&rect), 2);

        HFONT font = reinterpret_cast<HFONT>(SendMessageW(child, WM_GETFONT, 0, 0));
        LONG absHeight = 0;
        if (font)
        {
            LOGFONTW lf{};
            if (GetObjectW(font, sizeof(lf), &lf) == sizeof(lf))
                absHeight = lf.lfHeight < 0 ? -lf.lfHeight : lf.lfHeight;
        }

        ctx->children->push_back({
            child,
            GetDlgCtrlID(child),
            rect,
            font,
            absHeight
        });
        return TRUE;
    }

    std::vector<ChildInfo> CollectDirectChildren(HWND parent)
    {
        std::vector<ChildInfo> children;
        CollectCtx ctx{ parent, &children };
        EnumChildWindows(parent, CollectDirectChildrenProc, reinterpret_cast<LPARAM>(&ctx));
        return children;
    }

    const ChildInfo* FindById(const std::vector<ChildInfo>& children, int id)
    {
        for (const auto& child : children)
            if (child.id == id)
                return &child;
        return nullptr;
    }

    bool RectsOverlap(const RECT& a, const RECT& b)
    {
        return a.left < b.right && b.left < a.right &&
               a.top < b.bottom && b.top < a.bottom;
    }

    bool TestScaleForDpi()
    {
        return mouse_lock::ScaleForDpi(100, 0) == 100 &&
            mouse_lock::ScaleForDpi(100, 96) == 100 &&
            mouse_lock::ScaleForDpi(100, 120) == 125 &&
            mouse_lock::ScaleForDpi(100, 144) == 150 &&
            mouse_lock::ScaleForDpi(100, 168) == 175 &&
            mouse_lock::ScaleForDpi(100, 192) == 200 &&
            mouse_lock::ScaleForDpi(100, 240) == 250;
    }

    bool TestComputeLayoutDpi()
    {
        return mouse_lock::ComputeLayoutDpi(96, -12) == 96 &&
            mouse_lock::ComputeLayoutDpi(144, -18) == 144 &&
            mouse_lock::ComputeLayoutDpi(192, -24) == 192 &&
            mouse_lock::ComputeLayoutDpi(96, -11) == 96 &&
            mouse_lock::ComputeLayoutDpi(96, -16) == 128;
    }

    bool TestClampMinTrackSizeToWorkArea()
    {
        RECT smallWork{ 0, 0, 1280, 720 };
        POINT clamped = mouse_lock::ClampMinTrackSizeToWorkArea(POINT{ 1600, 1200 }, smallWork);
        if (clamped.x != 1280 || clamped.y != 720)
            return false;

        RECT largeWork{ 100, 50, 2660, 1490 };
        POINT preserved = mouse_lock::ClampMinTrackSizeToWorkArea(POINT{ 1600, 1200 }, largeWork);
        return preserved.x == 1600 && preserved.y == 1200;
    }

    bool TestCreateUiFontForDpi()
    {
        HFONT reg96 = mouse_lock::CreateUiFontForDpi(96, false);
        HFONT bold96 = mouse_lock::CreateUiFontForDpi(96, true);
        HFONT reg144 = mouse_lock::CreateUiFontForDpi(144, false);
        HFONT reg192 = mouse_lock::CreateUiFontForDpi(192, false);
        if (!reg96 || !bold96 || !reg144 || !reg192)
        {
            if (reg96) DeleteObject(reg96);
            if (bold96) DeleteObject(bold96);
            if (reg144) DeleteObject(reg144);
            if (reg192) DeleteObject(reg192);
            return false;
        }

        LOGFONTW lfReg96{}, lfBold96{}, lfReg144{}, lfReg192{};
        bool ok = GetObjectW(reg96, sizeof(lfReg96), &lfReg96) == sizeof(lfReg96) &&
            GetObjectW(bold96, sizeof(lfBold96), &lfBold96) == sizeof(lfBold96) &&
            GetObjectW(reg144, sizeof(lfReg144), &lfReg144) == sizeof(lfReg144) &&
            GetObjectW(reg192, sizeof(lfReg192), &lfReg192) == sizeof(lfReg192);

        DeleteObject(reg96);
        DeleteObject(bold96);
        DeleteObject(reg144);
        DeleteObject(reg192);

        if (!ok)
            return false;

        const LONG h96 = std::abs(lfReg96.lfHeight);
        const LONG h144 = std::abs(lfReg144.lfHeight);
        const LONG h192 = std::abs(lfReg192.lfHeight);
        return lfBold96.lfWeight >= FW_BOLD && h96 > 0 && h144 > h96 && h192 > h144;
    }

    bool CheckLayoutInvariants(const std::vector<ChildInfo>& children, HFONT defaultGuiFont)
    {
        if (children.size() != 37)
        {
            std::fprintf(stderr, "FAIL: expected 37 direct child controls, got %zu\n",
                children.size());
            return false;
        }

        for (const auto& child : children)
        {
            if (!child.font || child.font == defaultGuiFont || child.absFontHeight <= 0)
            {
                std::fprintf(stderr,
                    "FAIL: child id=%d has invalid/DEFAULT_GUI_FONT font (font=%p, h=%ld)\n",
                    child.id, static_cast<void*>(child.font), child.absFontHeight);
                return false;
            }
        }

        const ChildInfo* customLock = FindById(children, IDC_CHK_CUSTOM_LOCK);
        const ChildInfo* pickPos = FindById(children, IDC_BTN_PICK_LOCK_POSITION);
        const ChildInfo* appList = FindById(children, IDC_LIST_BIND_WINDOWS);
        const ChildInfo* showHidden = FindById(children, IDC_CHK_SHOW_HIDDEN);
        const ChildInfo* btnRefresh = FindById(children, IDC_BTN_REFRESH_BINDINGS);
        const ChildInfo* btnBind = FindById(children, IDC_BTN_BIND_SELECTED);
        const ChildInfo* btnRemove = FindById(children, IDC_BTN_REMOVE_BINDINGS);
        const ChildInfo* btnClear = FindById(children, IDC_BTN_CLEAR_BINDINGS);
        if (!customLock || !pickPos || !appList || !showHidden ||
            !btnRefresh || !btnBind || !btnRemove || !btnClear)
        {
            std::fprintf(stderr, "FAIL: missing expected control IDs\n");
            return false;
        }

        if (RectsOverlap(customLock->rect, pickPos->rect))
        {
            std::fprintf(stderr, "FAIL: custom lock checkbox overlaps pick button\n");
            return false;
        }
        if (appList->rect.bottom > showHidden->rect.top ||
            showHidden->rect.bottom > btnRefresh->rect.top)
        {
            std::fprintf(stderr,
                "FAIL: vertical overlap in bottom list/controls "
                "(appList=[%ld..%ld], showHidden=[%ld..%ld], btn=[%ld..%ld])\n",
                appList->rect.top, appList->rect.bottom,
                showHidden->rect.top, showHidden->rect.bottom,
                btnRefresh->rect.top, btnRefresh->rect.bottom);
            return false;
        }

        const ChildInfo* buttons[] = { btnRefresh, btnBind, btnRemove, btnClear };
        for (size_t i = 0; i + 1 < std::size(buttons); ++i)
        {
            if (RectsOverlap(buttons[i]->rect, buttons[i + 1]->rect) ||
                buttons[i]->rect.right > buttons[i + 1]->rect.left)
            {
                std::fprintf(stderr, "FAIL: bottom action buttons overlap\n");
                return false;
            }
        }

        return true;
    }

    bool TestSettingsWindowDpiScaling()
    {
        const wchar_t* kClassName = L"MouseLockDpiTestHost";
        HINSTANCE instance = GetModuleHandleW(nullptr);
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = TestHostWndProc;
        wc.hInstance = instance;
        wc.lpszClassName = kClassName;
        if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
            return false;

        HMONITOR primary = MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
        const UINT initialDpi = mouse_lock::GetMonitorDpi(primary);
        const UINT initialLayoutDpi = mouse_lock::GetLayoutDpiForDpi(initialDpi);
        RECT windowRect{
            0,
            0,
            mouse_lock::ScaleForDpi(800, initialLayoutDpi),
            mouse_lock::ScaleForDpi(832, initialLayoutDpi)
        };
        const DWORD style = WS_OVERLAPPEDWINDOW;
        mouse_lock::AdjustWindowRectForDpi(&windowRect, style, FALSE, 0, initialDpi);

        HWND host = CreateWindowExW(0, kClassName, L"DPI Test", style,
            0, 0, windowRect.right - windowRect.left, windowRect.bottom - windowRect.top,
            nullptr, nullptr, instance, nullptr);
        if (!host)
            return false;

        AppConfig cfg;
        SettingsCallbacks callbacks;
        CreateSettingsControls(host, cfg, false, {}, {}, callbacks);

        HFONT defaultGuiFont = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        std::vector<ChildInfo> initialChildren = CollectDirectChildren(host);
        if (!CheckLayoutInvariants(initialChildren, defaultGuiFont))
        {
            DestroySettingsControls();
            DestroyWindow(host);
            return false;
        }

        const ChildInfo* initialRefresh = FindById(initialChildren, IDC_BTN_REFRESH_BINDINGS);
        const ChildInfo* initialClear = FindById(initialChildren, IDC_BTN_CLEAR_BINDINGS);
        const LONG initialFontHeight = initialRefresh->absFontHeight;
        const LONG initialBtnWidth = initialRefresh->rect.right - initialRefresh->rect.left;
        const LONG initialClearLeft = initialClear->rect.left;

        const UINT targetDpi = initialDpi < 192 ? 192 : 240;
        const UINT targetLayoutDpi = mouse_lock::GetLayoutDpiForDpi(targetDpi);
        RECT scaledClient{
            0,
            0,
            mouse_lock::ScaleForDpi(800, targetLayoutDpi),
            mouse_lock::ScaleForDpi(832, targetLayoutDpi)
        };
        mouse_lock::AdjustWindowRectForDpi(&scaledClient, style, FALSE, 0, targetDpi);
        RECT suggested{
            0,
            0,
            scaledClient.right - scaledClient.left,
            scaledClient.bottom - scaledClient.top
        };
        SendMessageW(host, WM_DPICHANGED, MAKEWPARAM(targetDpi, targetDpi),
            reinterpret_cast<LPARAM>(&suggested));

        std::vector<ChildInfo> scaledChildren = CollectDirectChildren(host);
        bool ok = CheckLayoutInvariants(scaledChildren, defaultGuiFont);
        if (ok)
        {
            const ChildInfo* scaledRefresh = FindById(scaledChildren, IDC_BTN_REFRESH_BINDINGS);
            const ChildInfo* scaledClear = FindById(scaledChildren, IDC_BTN_CLEAR_BINDINGS);
            const LONG scaledFontHeight = scaledRefresh->absFontHeight;
            const LONG scaledBtnWidth = scaledRefresh->rect.right - scaledRefresh->rect.left;
            const LONG scaledClearLeft = scaledClear->rect.left;

            if (scaledFontHeight <= initialFontHeight ||
                scaledBtnWidth <= initialBtnWidth ||
                scaledClearLeft <= initialClearLeft)
            {
                std::fprintf(stderr,
                    "FAIL: DPI change (%u->%u) did not scale fonts/geometry as expected "
                    "(font %ld->%ld, btnW %ld->%ld, clearX %ld->%ld)\n",
                    initialDpi, targetDpi,
                    initialFontHeight, scaledFontHeight,
                    initialBtnWidth, scaledBtnWidth,
                    initialClearLeft, scaledClearLeft);
                ok = false;
            }
        }

        DestroySettingsControls();
        DestroyWindow(host);
        return ok;
    }
}

int wmain()
{
    using SetProcessDpiAwarenessContextFn = BOOL(WINAPI*)(HANDLE);
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll"))
    {
        auto setDpiContext = reinterpret_cast<SetProcessDpiAwarenessContextFn>(
            GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
        if (setDpiContext)
            setDpiContext(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)));
    }

    if (!TestScaleForDpi())
    {
        std::fprintf(stderr, "FAIL: ScaleForDpi\n");
        return 1;
    }
    if (!TestComputeLayoutDpi())
    {
        std::fprintf(stderr, "FAIL: ComputeLayoutDpi\n");
        return 1;
    }
    if (!TestClampMinTrackSizeToWorkArea())
    {
        std::fprintf(stderr, "FAIL: ClampMinTrackSizeToWorkArea\n");
        return 1;
    }
    if (!TestCreateUiFontForDpi())
    {
        std::fprintf(stderr, "FAIL: CreateUiFontForDpi\n");
        return 1;
    }
    if (!TestSettingsWindowDpiScaling())
    {
        std::fprintf(stderr, "FAIL: TestSettingsWindowDpiScaling\n");
        return 1;
    }

    std::puts("PASS: DPI helpers, font scaling, and settings layout");
    return 0;
}
