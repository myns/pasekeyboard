#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <string>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(linker, "/subsystem:windows")

// ── Kontrol ID'leri ──────────────────────────────────────────────────────────
#define IDC_TEXTBOX    101
#define IDC_STATUS     102
#define IDC_START      103
#define IDC_STOP       104
#define IDC_CLEAR      105
#define IDC_CHARCOUNT  106
#define IDC_DELAY_EDIT 107
#define IDC_DELAY_UD   108
#define IDC_SPEED_EDIT 109
#define IDC_SPEED_UD   110

#define TIMER_COUNTDOWN 1
#define TIMER_TYPING    2

// ── Global durum ─────────────────────────────────────────────────────────────
static std::wstring g_text;
static int  g_charIndex      = 0;
static int  g_countdown      = 0;
static bool g_stopped        = false;
static int  g_typingInterval = 50;

// ── Pencere tutamaçları ──────────────────────────────────────────────────────
static HWND g_hWnd, g_hTextBox, g_hStatus, g_hStart, g_hStop, g_hClear;
static HWND g_hCharCount, g_hDelayEdit, g_hDelayUD, g_hSpeedEdit, g_hSpeedUD;
static HFONT g_hFont, g_hMonoFont;

// ── Klavye gönderimi (windows.h INPUT yapısı zaten doğru layout'ta) ──────────
static void TypeChar(wchar_t c)
{
    if (c == L'\r') return;
    INPUT inp[2] = {};
    inp[0].type = inp[1].type = INPUT_KEYBOARD;
    if (c == L'\n') {
        inp[0].ki.wVk    = inp[1].ki.wVk = VK_RETURN;
        inp[1].ki.dwFlags = KEYEVENTF_KEYUP;
    } else {
        inp[0].ki.wScan   = inp[1].ki.wScan = (WORD)c;
        inp[0].ki.dwFlags = KEYEVENTF_UNICODE;
        inp[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
    }
    SendInput(2, inp, sizeof(INPUT));
}

// ── Yardımcılar ──────────────────────────────────────────────────────────────
static void StopAll()
{
    KillTimer(g_hWnd, TIMER_COUNTDOWN);
    KillTimer(g_hWnd, TIMER_TYPING);
    EnableWindow(g_hStop,  FALSE);
    EnableWindow(g_hStart, TRUE);
    EnableWindow(g_hClear, TRUE);
}

static int GetEditInt(HWND hEdit, int fallback)
{
    wchar_t buf[32];
    GetWindowText(hEdit, buf, 32);
    int v = _wtoi(buf);
    return (v > 0) ? v : fallback;
}

static HWND MakeLabel(HWND parent, const wchar_t* text, int x, int y, int w, int ht, UINT style = SS_LEFT)
{
    HWND hLbl = CreateWindowEx(0, L"STATIC", text,
        WS_CHILD | WS_VISIBLE | style,
        x, y, w, ht, parent, nullptr,
        (HINSTANCE)GetWindowLongPtr(parent, GWLP_HINSTANCE), nullptr);
    SendMessage(hLbl, WM_SETFONT, (WPARAM)g_hFont, TRUE);
    return hLbl;
}

// ── WndProc ──────────────────────────────────────────────────────────────────
LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CREATE:
    {
        HINSTANCE hInst = (HINSTANCE)GetWindowLongPtr(hWnd, GWLP_HINSTANCE);

        g_hFont     = CreateFont(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        g_hMonoFont = CreateFont(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");

        INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_UPDOWN_CLASS };
        InitCommonControlsEx(&icc);

        // Metin kutusu
        g_hTextBox = CreateWindowEx(WS_EX_CLIENTEDGE, L"EDIT", nullptr,
            WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL |
            WS_VSCROLL | ES_WANTRETURN,
            0, 0, 500, 250, hWnd, (HMENU)IDC_TEXTBOX, hInst, nullptr);
        SendMessage(g_hTextBox, WM_SETFONT, (WPARAM)g_hMonoFont, TRUE);

        // Yatay ayırıcı
        CreateWindowEx(0, L"STATIC", nullptr,
            WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ,
            0, 252, 500, 2, hWnd, nullptr, hInst, nullptr);

        // Durum etiketi
        g_hStatus = MakeLabel(hWnd,
            L"Metni yapıştırın. Hedef pencereyi hazırlayın. Başlat'a tıklayın ve hedef pencereye geçiniz.",
            10, 262, 490, 34, SS_LEFT);

        // Gecikme satırı
        MakeLabel(hWnd, L"Gecikme (sn):", 10, 308, 90, 24);
        g_hDelayEdit = CreateWindowEx(WS_EX_CLIENTEDGE, L"EDIT", L"3",
            WS_CHILD | WS_VISIBLE | ES_NUMBER | ES_RIGHT,
            102, 307, 58, 24, hWnd, (HMENU)IDC_DELAY_EDIT, hInst, nullptr);
        SendMessage(g_hDelayEdit, WM_SETFONT, (WPARAM)g_hFont, TRUE);
        g_hDelayUD = CreateWindowEx(0, UPDOWN_CLASS, nullptr,
            WS_CHILD | WS_VISIBLE | UDS_SETBUDDYINT | UDS_ALIGNRIGHT |
            UDS_ARROWKEYS | UDS_NOTHOUSANDS,
            0, 0, 0, 0, hWnd, (HMENU)IDC_DELAY_UD, hInst, nullptr);
        SendMessage(g_hDelayUD, UDM_SETBUDDY,  (WPARAM)g_hDelayEdit, 0);
        SendMessage(g_hDelayUD, UDM_SETRANGE32, 1, 30);
        SendMessage(g_hDelayUD, UDM_SETPOS32,   0, 3);

        // Hız satırı
        MakeLabel(hWnd, L"Hız (ms/karakter):", 172, 308, 110, 24);
        g_hSpeedEdit = CreateWindowEx(WS_EX_CLIENTEDGE, L"EDIT", L"50",
            WS_CHILD | WS_VISIBLE | ES_NUMBER | ES_RIGHT,
            284, 307, 58, 24, hWnd, (HMENU)IDC_SPEED_EDIT, hInst, nullptr);
        SendMessage(g_hSpeedEdit, WM_SETFONT, (WPARAM)g_hFont, TRUE);
        g_hSpeedUD = CreateWindowEx(0, UPDOWN_CLASS, nullptr,
            WS_CHILD | WS_VISIBLE | UDS_SETBUDDYINT | UDS_ALIGNRIGHT |
            UDS_ARROWKEYS | UDS_NOTHOUSANDS,
            0, 0, 0, 0, hWnd, (HMENU)IDC_SPEED_UD, hInst, nullptr);
        SendMessage(g_hSpeedUD, UDM_SETBUDDY,  (WPARAM)g_hSpeedEdit, 0);
        SendMessage(g_hSpeedUD, UDM_SETRANGE32, 15, 2000);
        SendMessage(g_hSpeedUD, UDM_SETPOS32,   0, 50);

        // Karakter sayacı
        g_hCharCount = MakeLabel(hWnd, L"0 karakter", 356, 308, 134, 24, SS_RIGHT);

        // Butonlar
        auto MakeBtn = [&](const wchar_t* txt, int x, int id, bool enabled = true) {
            HWND h = CreateWindowEx(0, L"BUTTON", txt,
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | (enabled ? 0 : WS_DISABLED),
                x, 346, (id == IDC_START ? 100 : 80), 34,
                hWnd, (HMENU)(UINT_PTR)id, hInst, nullptr);
            SendMessage(h, WM_SETFONT, (WPARAM)g_hFont, TRUE);
            return h;
        };
        g_hStart = MakeBtn(L"Başlat",  10,  IDC_START);
        g_hStop  = MakeBtn(L"Durdur",  120, IDC_STOP,  false);
        g_hClear = MakeBtn(L"Temizle", 210, IDC_CLEAR);

        SetFocus(g_hTextBox);
        return 0;
    }

    case WM_SIZE:
    {
        int w = LOWORD(lParam);
        SetWindowPos(g_hTextBox,  nullptr, 0,    0,       w,      250, SWP_NOZORDER);
        SetWindowPos(g_hStatus,   nullptr, 10,   262,     w - 20, 34,  SWP_NOZORDER);
        SetWindowPos(g_hCharCount,nullptr, w-144,308,     134,    24,  SWP_NOZORDER);
        return 0;
    }

    case WM_GETMINMAXINFO:
    {
        auto* mmi = (MINMAXINFO*)lParam;
        mmi->ptMinTrackSize.x = 420;
        mmi->ptMinTrackSize.y = 430;
        return 0;
    }

    case WM_COMMAND:
    {
        WORD id    = LOWORD(wParam);
        WORD notif = HIWORD(wParam);

        if (id == IDC_TEXTBOX && notif == EN_CHANGE) {
            wchar_t buf[32];
            wsprintf(buf, L"%d karakter", GetWindowTextLength(g_hTextBox));
            SetWindowText(g_hCharCount, buf);
        }

        if (id == IDC_START) {
            int len = GetWindowTextLength(g_hTextBox);
            if (len == 0) {
                SetWindowText(g_hStatus, L"Hata: Metin alanı boş!");
                break;
            }
            g_text.resize((size_t)len + 1);
            GetWindowText(g_hTextBox, &g_text[0], len + 1);
            g_text.resize((size_t)len);

            g_charIndex      = 0;
            g_stopped        = false;
            g_countdown      = GetEditInt(g_hDelayEdit, 3);
            g_typingInterval = GetEditInt(g_hSpeedEdit, 50);

            EnableWindow(g_hStart, FALSE);
            EnableWindow(g_hClear, FALSE);
            EnableWindow(g_hStop,  TRUE);

            wchar_t buf[128];
            wsprintf(buf, L"Hedef pencereye geçin!  %d saniye kaldı...", g_countdown);
            SetWindowText(g_hStatus, buf);
            SetTimer(hWnd, TIMER_COUNTDOWN, 1000, nullptr);
        }

        if (id == IDC_STOP)
            g_stopped = true;

        if (id == IDC_CLEAR) {
            SetWindowText(g_hTextBox, L"");
            SetFocus(g_hTextBox);
            SetWindowText(g_hStatus,
                L"Metni yapıştırın. Hedef pencereyi hazırlayın. Başlat'a tıklayın ve hedef pencereye geçiniz.");
        }
        return 0;
    }

    case WM_TIMER:
    {
        if (wParam == TIMER_COUNTDOWN) {
            g_countdown--;
            if (g_countdown <= 0) {
                KillTimer(hWnd, TIMER_COUNTDOWN);
                wchar_t buf[64];
                wsprintf(buf, L"Yazılıyor...  0 / %d", (int)g_text.size());
                SetWindowText(g_hStatus, buf);
                SetTimer(hWnd, TIMER_TYPING, g_typingInterval, nullptr);
            } else {
                wchar_t buf[128];
                wsprintf(buf, L"Hedef pencereye geçin!  %d saniye kaldı...", g_countdown);
                SetWindowText(g_hStatus, buf);
            }
        }

        if (wParam == TIMER_TYPING) {
            if (g_stopped || g_charIndex >= (int)g_text.size()) {
                StopAll();
                wchar_t buf[128];
                if (g_stopped)
                    wsprintf(buf, L"Durduruldu.  %d / %d karakter yazıldı.",
                             g_charIndex, (int)g_text.size());
                else
                    wsprintf(buf, L"Tamamlandı!  %d karakter yazıldı.", (int)g_text.size());
                SetWindowText(g_hStatus, buf);
            } else {
                TypeChar(g_text[g_charIndex++]);
                if (g_charIndex % 20 == 0) {
                    wchar_t buf[64];
                    wsprintf(buf, L"Yazılıyor...  %d / %d", g_charIndex, (int)g_text.size());
                    SetWindowText(g_hStatus, buf);
                }
            }
        }
        return 0;
    }

    case WM_DESTROY:
        DeleteObject(g_hFont);
        DeleteObject(g_hMonoFont);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hWnd, msg, wParam, lParam);
}

// ── WinMain ──────────────────────────────────────────────────────────────────
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow)
{
    WNDCLASSEX wc    = {};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"PasteKeyboardWnd";
    wc.hIcon         = LoadIcon(nullptr, IDI_APPLICATION);
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassEx(&wc);

    // Pencere boyutunu ekran ortasında aç
    RECT rc = { 0, 0, 520, 420 };
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;

    g_hWnd = CreateWindowEx(0, L"PasteKeyboardWnd", L"PasteKeyboard",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        x, y, w, h, nullptr, nullptr, hInst, nullptr);

    ShowWindow(g_hWnd, nCmdShow);
    UpdateWindow(g_hWnd);

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        if (!IsDialogMessage(g_hWnd, &msg)) {  // Tab ile kontroller arası geçiş
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
    return (int)msg.wParam;
}
