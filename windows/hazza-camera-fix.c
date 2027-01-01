/* Hazza Camera Fix for Windows: takes the floaty feel out of Where Winds Meet's camera.
 *
 * Your mouse goes to the game untouched. This program watches it the normal Windows way (raw input) and adds the extra push, and takes it back again,
 * as movements of its own (SendInput). So there is no driver, and nothing in the game's files or memory is read or changed.
 * Windows marks those movements as coming from a program, and this doesn't hide that.
 *
 * It only acts while the game is the active window and the cursor is hidden, so never in menus. Settings: hazza-camera-fix.ini, next to the exe. */
#define _WIN32_WINNT 0x0A00
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <shellapi.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <tlhelp32.h>

#include "../filter.h"

#define APP L"Hazza Camera Fix"
#define OURS 0x484C4541    /* written on our own movements so we don't react to them */
#define SPRING 28          /* ms, the camera's time constant as used by the filter */
#define TUNED_AT_DPI 1800. /* the speeds below (counts per ms) were tuned at this DPI */
#define SPEED_LO .3
#define SPEED_HI 3.

enum { WM_TRAY = WM_APP + 1 };
enum { TIMER_LOOK = 1, TIMER_CHECK };
enum { ID_ON = 1, ID_SOUNDS, ID_SETTINGS, ID_QUIT, ID_STRENGTH = 10, ID_DPI = 20 };

/* fast lead, slow lead, spread (ms). Windows 11 hands background programs the mouse in lumps of 8 ms, and then a softer lead lands better. */
static const wchar_t *const strengths[] = {L"gentle", L"medium", L"strong"};
static const double steady[][3] = {{14, 20, 4}, {9, 16, 4}, {7, 12, 3}}, lumpy[][3] = {{15, 21, 3}, {12, 18, 3}, {10, 16, 3}};
static const int dpis[] = {400, 800, 1200, 1600, 2400, 3200};
static const struct { const wchar_t *name; UINT vk; } keys[] = {
    {L"PAUSE", VK_PAUSE}, {L"SCROLLLOCK", VK_SCROLL}, {L"INSERT", VK_INSERT}, {L"DELETE", VK_DELETE}, {L"HOME", VK_HOME}, {L"END", VK_END},
    {L"PAGEUP", VK_PRIOR}, {L"PAGEDOWN", VK_NEXT}, {L"NUMLOCK", VK_NUMLOCK}, {L"CAPSLOCK", VK_CAPITAL}};

static const wchar_t *game = L"wwm.exe";
static wchar_t ini[MAX_PATH + 32], toggle_name[32];
static int strength = 1, dpi = 1600;
static UINT toggle_key;
static bool enabled = true, sounds = true, no_icon, fake_lumps;

static HWND window;
static HANDLE timer;
static HICON icon_on, icon_off;
static UINT taskbar_created;
static FILE *logfile;
static bool in_front, cursor_shown, ticking, lumps, hotkey_ours;
static int lump_score;
static double last, last_report, sent_at, looked_at;
static int push[2];
static int lump[2]; /* --fake-lumps: what the mouse did since the last lump */
static int check_step, check_got[2]; /* the self-test at the start */
static unsigned long reports, pushes;

static double now_ms(void) {
    static double per_ms;
    LARGE_INTEGER t;
    if (!per_ms) { QueryPerformanceFrequency(&t); per_ms = t.QuadPart / 1e3; }
    QueryPerformanceCounter(&t);
    return t.QuadPart / per_ms;
}

static void note(const char *format, ...) {
    if (!logfile) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(logfile, "%02d:%02d:%02d  ", t.wHour, t.wMinute, t.wSecond);
    va_list a;
    va_start(a, format);
    vfprintf(logfile, format, a);
    va_end(a);
    fputc('\n', logfile);
    fflush(logfile);
}

/* ---- settings ---- */

static const char default_ini[] =
    "; Hazza Camera Fix settings. Save this file, then quit Hazza Camera Fix (right-click its icon by the clock) and start it again.\r\n"
    "[hazza-camera-fix]\r\n"
    "\r\n"
    "; How hard the camera smoothing is cancelled: gentle, medium or strong\r\n"
    "strength=medium\r\n"
    "\r\n"
    "; Your mouse's DPI\r\n"
    "dpi=1600\r\n"
    "\r\n"
    "; The key that switches it on and off in the game: PAUSE, SCROLLLOCK, INSERT, DELETE, HOME, END, PAGEUP, PAGEDOWN or F1 to F24\r\n"
    "toggle_key=PAUSE\r\n"
    "\r\n"
    "; Is it on when you start it? yes or no\r\n"
    "start_on=yes\r\n"
    "\r\n"
    "; A beep when you switch it: yes or no\r\n"
    "sounds=yes\r\n";

static bool yes(const wchar_t *name) {
    wchar_t v[16];
    GetPrivateProfileStringW(L"hazza-camera-fix", name, L"yes", v, 16, ini);
    return !_wcsicmp(v, L"yes") || !_wcsicmp(v, L"on") || !_wcsicmp(v, L"true") || !wcscmp(v, L"1");
}

static void load_settings(void) {
    if (GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES) {
        FILE *f = _wfopen(ini, L"wb");
        if (f) { fputs(default_ini, f); fclose(f); }
    }
    wchar_t v[32], bad[200] = L"";
    GetPrivateProfileStringW(L"hazza-camera-fix", L"strength", L"medium", v, 32, ini);
    strength = -1;
    for (int i = 0; i < 3; i++) if (!_wcsicmp(v, strengths[i])) strength = i;
    if (strength < 0) { strength = 1; swprintf(bad, 200, L"strength should be gentle, medium or strong, not \"%ls\". Using medium.", v); }
    dpi = GetPrivateProfileIntW(L"hazza-camera-fix", L"dpi", 1600, ini);
    if (dpi < 100 || dpi > 32000) { swprintf(bad, 200, L"dpi should be a number from 100 to 32000. Using 1600."); dpi = 1600; }
    GetPrivateProfileStringW(L"hazza-camera-fix", L"toggle_key", L"PAUSE", toggle_name, 32, ini);
    _wcsupr(toggle_name);
    for (size_t i = 0; i < ARRAYSIZE(keys); i++) if (!wcscmp(toggle_name, keys[i].name)) toggle_key = keys[i].vk;
    int f = toggle_name[0] == 'F' ? _wtoi(toggle_name + 1) : 0;
    if (f >= 1 && f <= 24) toggle_key = VK_F1 + f - 1;
    if (!toggle_key) {
        swprintf(bad, 200, L"There is no toggle key called \"%ls\". Using PAUSE.", toggle_name);
        toggle_key = VK_PAUSE;
        wcscpy(toggle_name, L"PAUSE");
    }
    enabled = yes(L"start_on");
    sounds = yes(L"sounds");
    if (bad[0]) MessageBoxW(NULL, bad, APP, MB_ICONWARNING);
}

static void save(const wchar_t *name, const wchar_t *value) { WritePrivateProfileStringW(L"hazza-camera-fix", name, value, ini); }

/* ---- the icon by the clock ---- */

static void tray(DWORD what, const wchar_t *balloon) {
    if (no_icon) return;
    NOTIFYICONDATAW n = {.cbSize = sizeof n, .hWnd = window, .uID = 1, .uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP, .uCallbackMessage = WM_TRAY};
    n.hIcon = enabled ? icon_on : icon_off;
    swprintf(n.szTip, ARRAYSIZE(n.szTip), L"Hazza Camera Fix: %ls", !enabled ? L"off" : in_front ? L"on" : L"on, waiting for the game");
    if (balloon) {
        n.uFlags |= NIF_INFO;
        wcscpy(n.szInfoTitle, APP);
        wcsncpy(n.szInfo, balloon, ARRAYSIZE(n.szInfo) - 1);
    }
    Shell_NotifyIconW(what, &n);
}

static DWORD WINAPI beep(void *on) {
    Beep(on ? 988 : 440, 90);
    return 0;
}

static void menu(void) {
    HMENU m = CreatePopupMenu(), s = CreatePopupMenu(), d = CreatePopupMenu();
    wchar_t t[64];
    bool listed = false;
    for (int i = 0; i < 3; i++) AppendMenuW(s, MF_STRING | (i == strength ? MF_CHECKED : 0), ID_STRENGTH + i, strengths[i]);
    for (size_t i = 0; i < ARRAYSIZE(dpis); i++) {
        swprintf(t, 64, L"%d", dpis[i]);
        listed |= dpis[i] == dpi;
        AppendMenuW(d, MF_STRING | (dpis[i] == dpi ? MF_CHECKED : 0), ID_DPI + i, t);
    }
    if (!listed) { swprintf(t, 64, L"%d", dpi); AppendMenuW(d, MF_STRING | MF_CHECKED | MF_GRAYED, 0, t); }
    AppendMenuW(d, MF_STRING, ID_SETTINGS, L"Another number...");
    swprintf(t, 64, L"On\t%ls", toggle_name);
    AppendMenuW(m, MF_STRING | (enabled ? MF_CHECKED : 0), ID_ON, t);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)s, L"Strength");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)d, L"Mouse DPI");
    AppendMenuW(m, MF_STRING | (sounds ? MF_CHECKED : 0), ID_SOUNDS, L"Beep when switched");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, ID_SETTINGS, L"Open the settings file");
    AppendMenuW(m, MF_STRING, ID_QUIT, L"Quit");
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(window); /* or the menu won't close when you click beside it */
    TrackPopupMenu(m, TPM_RIGHTBUTTON, p.x, p.y, 0, window, NULL);
    DestroyMenu(m);
}

/* ---- the mouse ---- */

/* the program's name from Windows' own list, so the game itself is never opened */
static bool is_game(HWND w) {
    static DWORD known;
    static bool known_is;
    DWORD pid = 0;
    if (!w || !GetWindowThreadProcessId(w, &pid) || !pid) return false;
    if (pid == known) return known_is;
    known = pid;
    known_is = false;
    HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (list == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W p = {.dwSize = sizeof p};
    for (BOOL ok = Process32FirstW(list, &p); ok; ok = Process32NextW(list, &p))
        if (p.th32ProcessID == pid) { known_is = !_wcsicmp(p.szExeFile, game); break; }
    CloseHandle(list);
    return known_is;
}

static void tick(bool on) {
    on |= fake_lumps;
    if (on == ticking) return;
    ticking = on;
    LARGE_INTEGER due = {.QuadPart = -10000};
    if (on) SetWaitableTimer(timer, &due, 1, NULL, NULL, FALSE);
    else CancelWaitableTimer(timer);
}

/* sends what has to be added, at most about once per ms so an 8 kHz mouse doesn't cost the game more */
static void send_push(bool now) {
    if (!push[0] && !push[1]) return;
    double t = now_ms();
    if (!now && t - sent_at < .9) return;
    sent_at = t;
    INPUT i = {.type = INPUT_MOUSE, .mi = {.dx = push[0], .dy = push[1], .dwFlags = MOUSEEVENTF_MOVE, .dwExtraInfo = OURS}};
    if (SendInput(1, &i, sizeof i)) { push[0] = push[1] = 0; pushes++; }
}

static void apply(void) {
    bool act = enabled && in_front && !cursor_shown && !check_step;
    const double *s = (lumps ? lumpy : steady)[strength];
    tau = act ? SPRING : 0;
    back[0] = s[0]; back[1] = s[1]; spread_ms = s[2];
    speed_lo = SPEED_LO * dpi / TUNED_AT_DPI; speed_hi = SPEED_HI * dpi / TUNED_AT_DPI;
}

static void look_at_cursor(double t) {
    CURSORINFO c = {.cbSize = sizeof c};
    looked_at = t;
    bool shown = GetCursorInfo(&c) && c.flags == CURSOR_SHOWING;
    if (shown == cursor_shown) return;
    cursor_shown = shown;
    note("cursor %s (mouse reports so far %lu, pushes %lu)", shown ? "showing: resting" : "hidden: working", reports, pushes);
    apply();
}

static void look(void) {
    bool front = is_game(GetForegroundWindow());
    if (front != in_front) {
        in_front = front;
        if (front) { hotkey_ours = RegisterHotKey(window, 1, MOD_NOREPEAT, toggle_key); if (!hotkey_ours) note("another program already uses the toggle key"); }
        else if (hotkey_ours) { UnregisterHotKey(window, 1); hotkey_ours = false; }
        note("the game is %s (mouse reports so far %lu, pushes %lu, mouse data %s)", front ? "in front" : "not in front", reports, pushes, lumps ? "in lumps" : "at full speed");
        apply();
        tray(NIM_MODIFY, NULL);
    }
    if (front) look_at_cursor(now_ms());
}

/* does the mouse arrive in Windows 11's 8 ms lumps, or at full speed? */
static void watch_rhythm(double gap, int counts) {
    if (gap < 4) lump_score = max(lump_score - 1, -20);
    else if (gap < 40 && counts >= 6) lump_score = min(lump_score + 1, 20);
    if (busy() || (lumps ? lump_score > -10 : lump_score < 10)) return;
    lumps = !lumps;
    note("mouse data now %s", lumps ? "in lumps" : "at full speed");
    apply();
}

static void mouse_moved(int dx, int dy) {
    double t = now_ms(), in[2] = {dx, dy};
    reports++;
    watch_rhythm(t - last_report, abs(dx) + abs(dy));
    last_report = t;
    if (in_front && t - looked_at > 8) look_at_cursor(t);
    if (!tau && !busy()) { last = t; return; }
    int out[2];
    hand_moved(in, t - last, out);
    last = t;
    push[0] += out[0] - dx;
    push[1] += out[1] - dy;
    send_push(false);
    tick(busy());
}

static void mouse_still(void) {
    if (!ticking) return;
    double t = now_ms();
    int out[2];
    hand_still(t - last, out);
    last = t;
    push[0] += out[0];
    push[1] += out[1];
    if (!busy()) { settle(); tick(false); }
    send_push(!ticking);
}

static void raw_input(HRAWINPUT h) {
    RAWINPUT r;
    UINT size = sizeof r;
    if (GetRawInputData(h, RID_INPUT, &r, &size, sizeof(RAWINPUTHEADER)) == (UINT)-1 || r.header.dwType != RIM_TYPEMOUSE) return;
    const RAWMOUSE *m = &r.data.mouse;
    if (!r.header.hDevice || m->ulExtraInformation == OURS) { /* a program's movement: ours, most likely */
        if (check_step && m->lLastX) {
            if (check_step == 1 && !check_got[0]) note("self-test: our movement arrived, device %s, mark %s", r.header.hDevice ? "set" : "empty", m->ulExtraInformation == OURS ? "kept" : "lost");
            check_got[check_step - 1] += m->lLastX;
        }
        return;
    }
    if (m->usFlags & MOUSE_MOVE_ABSOLUTE || (!m->lLastX && !m->lLastY)) return; /* drawing tablets, clicks */
    if (fake_lumps) { lump[0] += m->lLastX; lump[1] += m->lLastY; }
    else mouse_moved(m->lLastX, m->lLastY);
}

/* Moves the cursor 12 to the right and back, and checks that exactly that arrives. */
static void self_test(void) {
    if (check_step < 2) {
        if (!check_step) check_got[0] = check_got[1] = 0;
        INPUT i = {.type = INPUT_MOUSE, .mi = {.dx = check_step ? -12 : 12, .dwFlags = MOUSEEVENTF_MOVE, .dwExtraInfo = OURS}};
        check_step++;
        if (!SendInput(1, &i, sizeof i)) note("self-test: Windows refused the movement (error %lu)", GetLastError());
        SetTimer(window, TIMER_CHECK, 150, NULL);
        return;
    }
    static int tries;
    check_step = 0;
    if (!check_got[0] && ++tries < 8) { SetTimer(window, TIMER_CHECK, 1000, NULL); return; } /* Windows may still be busy starting us */
    KillTimer(window, TIMER_CHECK);
    bool good = check_got[0] == 12 && check_got[1] == -12;
    note("self-test: sent 12 and -12, got %d and %d: %s", check_got[0], check_got[1], good ? "good" : "NOT GOOD");
    apply();
    wchar_t t[200];
    if (good) swprintf(t, 200, L"Ready. Start the game, and press %ls in it to switch the camera fix on or off.", toggle_name);
    else if (check_got[0]) swprintf(t, 200, L"Windows changes the movements this sends, so the camera will feel wrong. Turn off \"Enhance pointer precision\" in your mouse settings.");
    else swprintf(t, 200, L"Windows doesn't pass on the movements this sends, so it can't work here. Details are in hazza-camera-fix.log.");
    tray(NIM_MODIFY, t);
}

static void toggle(void) {
    enabled = !enabled;
    note("switched %s", enabled ? "on" : "off");
    apply();
    tray(NIM_MODIFY, NULL);
    if (sounds) CloseHandle(CreateThread(NULL, 0, beep, enabled ? (void *)1 : NULL, 0, NULL));
}

static void command(int id) {
    wchar_t v[16];
    if (id == ID_ON) toggle();
    else if (id == ID_SOUNDS) { sounds = !sounds; save(L"sounds", sounds ? L"yes" : L"no"); }
    else if (id == ID_SETTINGS) ShellExecuteW(NULL, L"open", L"notepad.exe", ini, NULL, SW_SHOWNORMAL);
    else if (id == ID_QUIT) DestroyWindow(window);
    else if (id >= ID_STRENGTH && id < ID_STRENGTH + 3) { strength = id - ID_STRENGTH; save(L"strength", strengths[strength]); apply(); }
    else if (id >= ID_DPI && id < ID_DPI + (int)ARRAYSIZE(dpis)) { dpi = dpis[id - ID_DPI]; swprintf(v, 16, L"%d", dpi); save(L"dpi", v); apply(); }
}

static LRESULT CALLBACK on_message(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_INPUT) raw_input((HRAWINPUT)lp); /* and on to DefWindowProc, which cleans up */
    else if (m == WM_TIMER && wp == TIMER_LOOK) { look(); return 0; }
    else if (m == WM_TIMER && wp == TIMER_CHECK) { self_test(); return 0; }
    else if (m == WM_HOTKEY) { toggle(); return 0; }
    else if (m == WM_TRAY) { if (LOWORD(lp) == WM_RBUTTONUP || LOWORD(lp) == WM_LBUTTONUP) menu(); return 0; }
    else if (m == WM_COMMAND) { command(LOWORD(wp)); return 0; }
    else if (m == WM_DESTROY) { tray(NIM_DELETE, NULL); PostQuitMessage(0); return 0; }
    else if (m == taskbar_created && m) { tray(NIM_ADD, NULL); return 0; } /* Explorer restarted */
    return DefWindowProcW(w, m, wp, lp);
}

static void log_windows_version(void) {
    wchar_t build[16] = L"?";
    DWORD size = sizeof build;
    RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"CurrentBuildNumber", RRF_RT_REG_SZ, NULL, build, &size);
    lumps = _wtoi(build) >= 22000; /* Windows 11: expect lumps until the mouse shows otherwise */
    lump_score = lumps ? 20 : -20;
    note("Hazza Camera Fix 1.0, Windows build %ls, %ls, %d DPI, toggle key %ls", build, strengths[strength], dpi, toggle_name);
}

int WINAPI wWinMain(HINSTANCE me, HINSTANCE, PWSTR, int) {
    for (int i = 1; i < __argc; i++) { /* for tests */
        if (!wcscmp(__wargv[i], L"--no-icon")) no_icon = true;
        else if (!wcscmp(__wargv[i], L"--fake-lumps")) fake_lumps = true; /* behave as if on Windows 11 */
        else if (!wcscmp(__wargv[i], L"--no-acceleration")) SystemParametersInfoW(SPI_SETMOUSE, 0, (int[3]){0}, 0);
        else if (!wcscmp(__wargv[i], L"--game") && i + 1 < __argc) game = __wargv[++i];
    }
    CreateMutexW(NULL, FALSE, L"Local\\HazzaCameraFix");
    if (GetLastError() == ERROR_ALREADY_EXISTS) { MessageBoxW(NULL, L"Hazza Camera Fix is already running. Look for its icon by the clock.", APP, MB_ICONINFORMATION); return 0; }

    wchar_t path[MAX_PATH + 32];
    GetModuleFileNameW(NULL, path, MAX_PATH - 8);
    wcscpy(wcsrchr(path, '\\') + 1, L"");
    swprintf(ini, ARRAYSIZE(ini), L"%lshazza-camera-fix.ini", path);
    wcscat(path, L"hazza-camera-fix.log");
    logfile = _wfopen(path, L"w");
    load_settings();
    log_windows_version();

    /* don't let Windows slow this down for having no window */
    PROCESS_POWER_THROTTLING_STATE full = {PROCESS_POWER_THROTTLING_CURRENT_VERSION, PROCESS_POWER_THROTTLING_EXECUTION_SPEED | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION, 0};
    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &full, sizeof full);
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer) { timer = CreateWaitableTimerW(NULL, FALSE, NULL); timeBeginPeriod(1); }

    icon_on = LoadIconW(me, MAKEINTRESOURCEW(1));
    icon_off = LoadIconW(me, MAKEINTRESOURCEW(2));
    WNDCLASSW c = {.lpfnWndProc = on_message, .hInstance = me, .lpszClassName = L"HazzaCameraFix", .hIcon = icon_on};
    RegisterClassW(&c);
    taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    window = CreateWindowW(L"HazzaCameraFix", APP, WS_OVERLAPPED, 0, 0, 0, 0, NULL, NULL, me, NULL); /* never shown */
    ChangeWindowMessageFilterEx(window, WM_TRAY, MSGFLT_ALLOW, NULL); /* we run as administrator, Explorer doesn't */
    ChangeWindowMessageFilterEx(window, taskbar_created, MSGFLT_ALLOW, NULL);
    RAWINPUTDEVICE mouse = {1, 2, RIDEV_INPUTSINK, window};
    if (!window || !RegisterRawInputDevices(&mouse, 1, sizeof mouse)) {
        note("can't read the mouse (error %lu)", GetLastError());
        MessageBoxW(NULL, L"Hazza Camera Fix can't read your mouse.", APP, MB_ICONERROR);
        return 1;
    }
    tray(NIM_ADD, NULL);
    SetTimer(window, TIMER_LOOK, 100, NULL);
    self_test();
    tick(false);

    for (bool quit = false; !quit;) {
        MsgWaitForMultipleObjectsEx(ticking ? 1 : 0, &timer, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        for (MSG m; PeekMessageW(&m, NULL, 0, 0, PM_REMOVE);) {
            if (m.message == WM_QUIT) { quit = true; break; }
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        if (fake_lumps && (lump[0] || lump[1]) && now_ms() - last_report >= 7.9) { mouse_moved(lump[0], lump[1]); lump[0] = lump[1] = 0; }
        mouse_still();
    }
    note("closed (mouse reports %lu, pushes %lu)", reports, pushes);
    return 0;
}
