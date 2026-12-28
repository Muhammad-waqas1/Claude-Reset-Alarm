#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <shellapi.h>
#include <time.h>
#include <wchar.h>
#include <stdio.h>

#pragma comment(lib, "Shell32.lib")

#define ID_HOUR       101
#define ID_MINUTE     102
#define ID_AMPM       103
#define ID_SET        104
#define ID_CANCEL     105
#define ID_SNOOZE     106
#define ID_DISMISS    107
#define ID_COUNTDOWN  108
#define ID_STATUS     109

#define ID_TRAY       1
#define WM_TRAY       (WM_APP + 1)
#define TIMER_ALARM   1
#define TIMER_BEEP    2
#define MENU_OPEN     201
#define MENU_EXIT     202

static HWND g_hourBox;
static HWND g_minuteBox;
static HWND g_ampmBox;
static HWND g_setButton;
static HWND g_cancelButton;
static HWND g_snoozeButton;
static HWND g_dismissButton;
static HWND g_countdownText;
static HWND g_statusText;

static BOOL g_alarmActive = FALSE;
static BOOL g_isRinging = FALSE;
static BOOL g_trayAdded = FALSE;
static time_t g_targetTime = 0;

static void SetText(HWND control, const wchar_t *value)
{
    if (control != NULL) SetWindowTextW(control, value);
}

static void SetNormalControls(BOOL alarmActive)
{
    ShowWindow(g_setButton, SW_SHOW);
    ShowWindow(g_cancelButton, SW_SHOW);
    ShowWindow(g_snoozeButton, SW_HIDE);
    ShowWindow(g_dismissButton, SW_HIDE);

    EnableWindow(g_cancelButton, alarmActive);
    EnableWindow(g_hourBox, TRUE);
    EnableWindow(g_minuteBox, TRUE);
    EnableWindow(g_ampmBox, TRUE);
}

static void SetRingingControls(void)
{
    ShowWindow(g_setButton, SW_HIDE);
    ShowWindow(g_cancelButton, SW_HIDE);
    ShowWindow(g_snoozeButton, SW_SHOW);
    ShowWindow(g_dismissButton, SW_SHOW);

    EnableWindow(g_hourBox, FALSE);
    EnableWindow(g_minuteBox, FALSE);
    EnableWindow(g_ampmBox, FALSE);
}

static void AddTrayIcon(HWND hwnd)
{
    NOTIFYICONDATAW data = { 0 };
    data.cbSize = sizeof(data);
    data.hWnd = hwnd;
    data.uID = ID_TRAY;
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    data.uCallbackMessage = WM_TRAY;
    data.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    lstrcpynW(data.szTip, L"Claude Reset Alarm", (int)(sizeof(data.szTip) / sizeof(data.szTip[0])));

    g_trayAdded = Shell_NotifyIconW(NIM_ADD, &data);
}

static void RemoveTrayIcon(HWND hwnd)
{
    if (!g_trayAdded) return;

    NOTIFYICONDATAW data = { 0 };
    data.cbSize = sizeof(data);
    data.hWnd = hwnd;
    data.uID = ID_TRAY;
    Shell_NotifyIconW(NIM_DELETE, &data);
    g_trayAdded = FALSE;
}

static void ShowMainWindow(HWND hwnd)
{
    ShowWindow(hwnd, SW_SHOW);
    ShowWindow(hwnd, SW_RESTORE);
    SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(hwnd);
}

/* Arm one timer for the remaining delay instead of waking once per second.
   The maximum delay here is about one day, so it safely fits in a Win32 UINT. */
static void ArmAlarmTimer(HWND hwnd)
{
    double secondsRemaining = difftime(g_targetTime, time(NULL));
    if (secondsRemaining < 1.0) secondsRemaining = 1.0;

    UINT delayMilliseconds = (UINT)(secondsRemaining * 1000.0);
    if (delayMilliseconds == 0) delayMilliseconds = 1;

    SetTimer(hwnd, TIMER_ALARM, delayMilliseconds, NULL);
}

static void UpdateCountdown(HWND hwnd)
{
    if (!g_alarmActive) return;

    time_t now = time(NULL);
    double difference = difftime(g_targetTime, now);

    if (difference <= 0.0) {
        g_alarmActive = FALSE;
        KillTimer(hwnd, TIMER_ALARM);
        g_isRinging = TRUE;

        SetText(g_countdownText, L"TIME'S UP!");
        SetText(g_statusText, L"Your Claude reset reminder is due.");
        SetRingingControls();

        ShowWindow(hwnd, SW_SHOW);
        ShowWindow(hwnd, SW_RESTORE);
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
        SetForegroundWindow(hwnd);

        MessageBeep(MB_ICONEXCLAMATION);
        SetTimer(hwnd, TIMER_BEEP, 1200, NULL);
        return;
    }

    ArmAlarmTimer(hwnd);

    int remaining = (int)(difference + 0.999);
    int hours = remaining / 3600;
    int minutes = (remaining % 3600) / 60;
    int seconds = remaining % 60;
    wchar_t display[64];

    swprintf_s(display, (sizeof(display) / sizeof(display[0])), L"%02d:%02d:%02d", hours, minutes, seconds);
    SetText(g_countdownText, display);
}

static void SetAlarmFromControls(HWND hwnd)
{
    int hourIndex = (int)SendMessageW(g_hourBox, CB_GETCURSEL, 0, 0);
    int minuteIndex = (int)SendMessageW(g_minuteBox, CB_GETCURSEL, 0, 0);
    int ampmIndex = (int)SendMessageW(g_ampmBox, CB_GETCURSEL, 0, 0);

    if (hourIndex == CB_ERR || minuteIndex == CB_ERR || ampmIndex == CB_ERR) {
        SetText(g_statusText, L"Please choose an hour, minute and AM/PM.");
        return;
    }

    int hour12 = hourIndex + 1;
    int hour24 = hour12 % 12;
    if (ampmIndex == 1) hour24 += 12;
    int minute = minuteIndex;

    time_t now = time(NULL);
    struct tm targetLocal;
    if (localtime_s(&targetLocal, &now) != 0) {
        SetText(g_statusText, L"Could not read the system clock.");
        return;
    }

    targetLocal.tm_hour = hour24;
    targetLocal.tm_min = minute;
    targetLocal.tm_sec = 0;
    targetLocal.tm_isdst = -1;

    time_t target = mktime(&targetLocal);
    if (target == (time_t)-1) {
        SetText(g_statusText, L"Could not set that alarm time.");
        return;
    }

    if (target <= now) {
        targetLocal.tm_mday += 1;
        targetLocal.tm_isdst = -1;
        target = mktime(&targetLocal);
        if (target == (time_t)-1) {
            SetText(g_statusText, L"Could not set that alarm time.");
            return;
        }
    }

    g_targetTime = target;
    g_alarmActive = TRUE;
    g_isRinging = FALSE;

    wchar_t message[96];
    const wchar_t *period = (ampmIndex == 0) ? L"AM" : L"PM";
    swprintf_s(message, (sizeof(message) / sizeof(message[0])), L"Alarm set for %d:%02d %s.", hour12, minute, period);
    SetText(g_statusText, message);

    SetText(g_countdownText, L"Alarm is running in the system tray.");
    SetNormalControls(TRUE);
    if (!g_trayAdded) AddTrayIcon(hwnd);
    UpdateCountdown(hwnd);

    if (g_trayAdded && g_alarmActive) {
        ShowWindow(hwnd, SW_HIDE);
    } else if (!g_trayAdded && g_alarmActive) {
        SetText(g_statusText, L"Tray icon unavailable. Keep this window open.");
    }
}

static void CancelAlarm(HWND hwnd, const wchar_t *message)
{
    g_alarmActive = FALSE;
    g_isRinging = FALSE;
    g_targetTime = 0;
    KillTimer(hwnd, TIMER_ALARM);
    KillTimer(hwnd, TIMER_BEEP);
    RemoveTrayIcon(hwnd);

    SetText(g_countdownText, L"No alarm set");
    SetText(g_statusText, message);
    SetNormalControls(FALSE);
    SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE);
}

static void SnoozeAlarm(HWND hwnd)
{
    KillTimer(hwnd, TIMER_BEEP);
    g_isRinging = FALSE;
    g_alarmActive = TRUE;
    g_targetTime = time(NULL) + (5 * 60);

    SetNormalControls(TRUE);
    SetText(g_statusText, L"Snoozed for 5 minutes. Running in the tray.");
    ArmAlarmTimer(hwnd);
    if (!g_trayAdded) AddTrayIcon(hwnd);

    if (g_trayAdded) ShowWindow(hwnd, SW_HIDE);
}

static void ShowTrayMenu(HWND hwnd)
{
    HMENU menu = CreatePopupMenu();
    if (menu == NULL) return;

    AppendMenuW(menu, MF_STRING, MENU_OPEN, L"Open Claude Reset Alarm");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, MENU_EXIT, L"Exit");

    POINT point;
    GetCursorPos(&point);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_BOTTOMALIGN,
                   point.x, point.y, 0, hwnd, NULL);
    DestroyMenu(menu);
}

static void CreateControls(HWND hwnd)
{
    CreateWindowExW(0, L"STATIC", L"CLAUDE RESET ALARM",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        20, 14, 350, 26, hwnd, NULL, NULL, NULL);

    CreateWindowExW(0, L"STATIC", L"Hour",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        45, 49, 85, 18, hwnd, NULL, NULL, NULL);
    CreateWindowExW(0, L"STATIC", L"Minute",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        142, 49, 82, 18, hwnd, NULL, NULL, NULL);
    CreateWindowExW(0, L"STATIC", L"AM / PM",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        237, 49, 88, 18, hwnd, NULL, NULL, NULL);

    g_hourBox = CreateWindowExW(0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        45, 69, 85, 170, hwnd, (HMENU)(INT_PTR)ID_HOUR, NULL, NULL);
    g_minuteBox = CreateWindowExW(0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        142, 69, 82, 190, hwnd, (HMENU)(INT_PTR)ID_MINUTE, NULL, NULL);
    g_ampmBox = CreateWindowExW(0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
        237, 69, 88, 90, hwnd, (HMENU)(INT_PTR)ID_AMPM, NULL, NULL);

    wchar_t item[8];
    for (int hour = 1; hour <= 12; ++hour) {
        swprintf_s(item, (sizeof(item) / sizeof(item[0])), L"%d", hour);
        SendMessageW(g_hourBox, CB_ADDSTRING, 0, (LPARAM)item);
    }
    for (int minute = 0; minute < 60; ++minute) {
        swprintf_s(item, (sizeof(item) / sizeof(item[0])), L"%02d", minute);
        SendMessageW(g_minuteBox, CB_ADDSTRING, 0, (LPARAM)item);
    }

    SendMessageW(g_ampmBox, CB_ADDSTRING, 0, (LPARAM)L"AM");
    SendMessageW(g_ampmBox, CB_ADDSTRING, 0, (LPARAM)L"PM");
    SendMessageW(g_hourBox, CB_SETCURSEL, 8, 0);  /* 9 */
    SendMessageW(g_minuteBox, CB_SETCURSEL, 0, 0);
    SendMessageW(g_ampmBox, CB_SETCURSEL, 0, 0);

    g_setButton = CreateWindowExW(0, L"BUTTON", L"Set Alarm",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        61, 112, 112, 31, hwnd, (HMENU)(INT_PTR)ID_SET, NULL, NULL);
    g_cancelButton = CreateWindowExW(0, L"BUTTON", L"Cancel",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        194, 112, 112, 31, hwnd, (HMENU)(INT_PTR)ID_CANCEL, NULL, NULL);
    g_snoozeButton = CreateWindowExW(0, L"BUTTON", L"Snooze (5 min)",
        WS_CHILD | BS_PUSHBUTTON,
        61, 112, 112, 31, hwnd, (HMENU)(INT_PTR)ID_SNOOZE, NULL, NULL);
    g_dismissButton = CreateWindowExW(0, L"BUTTON", L"Dismiss",
        WS_CHILD | BS_PUSHBUTTON,
        194, 112, 112, 31, hwnd, (HMENU)(INT_PTR)ID_DISMISS, NULL, NULL);

    g_countdownText = CreateWindowExW(0, L"STATIC", L"No alarm set",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        20, 155, 350, 28, hwnd, (HMENU)(INT_PTR)ID_COUNTDOWN, NULL, NULL);
    g_statusText = CreateWindowExW(0, L"STATIC", L"Choose a time and press Set Alarm.",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        15, 188, 360, 22, hwnd, (HMENU)(INT_PTR)ID_STATUS, NULL, NULL);

    CreateWindowExW(0, L"STATIC", L"Closing this window keeps an active alarm in the tray.",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        10, 214, 370, 18, hwnd, NULL, NULL, NULL);

    SetNormalControls(FALSE);
}

static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_CREATE:
        CreateControls(hwnd);
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case ID_SET:
            SetAlarmFromControls(hwnd);
            return 0;
        case ID_CANCEL:
            CancelAlarm(hwnd, L"Alarm cancelled.");
            return 0;
        case ID_SNOOZE:
            SnoozeAlarm(hwnd);
            return 0;
        case ID_DISMISS:
            CancelAlarm(hwnd, L"Alarm dismissed.");
            return 0;
        case MENU_OPEN:
            ShowMainWindow(hwnd);
            if (g_alarmActive) UpdateCountdown(hwnd);
            return 0;
        case MENU_EXIT:
            DestroyWindow(hwnd);
            return 0;
        }
        break;

    case WM_TIMER:
        if (wParam == TIMER_ALARM) {
            UpdateCountdown(hwnd);
            return 0;
        }
        if (wParam == TIMER_BEEP && g_isRinging) {
            MessageBeep(MB_ICONEXCLAMATION);
            return 0;
        }
        break;

    case WM_TRAY:
        if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) {
            ShowMainWindow(hwnd);
            if (g_alarmActive) UpdateCountdown(hwnd);
            return 0;
        }
        if (lParam == WM_RBUTTONUP) {
            ShowTrayMenu(hwnd);
            return 0;
        }
        break;

    case WM_CLOSE:
        if (g_alarmActive || g_isRinging) {
            if (g_trayAdded) {
                ShowWindow(hwnd, SW_HIDE);
            } else {
                SetText(g_statusText, L"The tray icon failed. Keep this window open until the alarm finishes.");
                MessageBeep(MB_ICONWARNING);
            }
            return 0;
        }
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, TIMER_ALARM);
        KillTimer(hwnd, TIMER_BEEP);
        RemoveTrayIcon(hwnd);
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, message, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previousInstance,
                    PWSTR commandLine, int showCommand)
{
    (void)previousInstance;
    (void)commandLine;
    (void)showCommand;

    const wchar_t CLASS_NAME[] = L"ClaudeResetAlarmNativeWindow";
    WNDCLASSW windowClass = { 0 };
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = instance;
    windowClass.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    windowClass.hCursor = LoadCursorW(NULL, IDC_ARROW);
    windowClass.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    windowClass.lpszClassName = CLASS_NAME;

    if (!RegisterClassW(&windowClass)) return 1;

    HWND hwnd = CreateWindowExW(
        0, CLASS_NAME, L"Claude Reset Alarm",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 400, 285,
        NULL, NULL, instance, NULL);

    if (hwnd == NULL) return 1;

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG message;
    while (GetMessageW(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    return (int)message.wParam;
}
