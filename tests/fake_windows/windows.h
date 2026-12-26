/* What the Windows backend in src/cscratch.c needs of <windows.h>, so that console_test can
 * run it on any computer. The functions are in tests/console_test.cpp. */

#ifndef FAKE_WINDOWS_H
#define FAKE_WINDOWS_H

#include <stdio.h>
#include <stdlib.h>

/* They have names of their own, as on Windows the real ones exist too. */
#define CreateFileA fake_CreateFileA
#define GetConsoleMode fake_GetConsoleMode
#define SetConsoleMode fake_SetConsoleMode
#define GetNumberOfConsoleInputEvents fake_GetNumberOfConsoleInputEvents
#define ReadConsoleInputW fake_ReadConsoleInputW
#define GetConsoleCP fake_GetConsoleCP
#define IsDBCSLeadByteEx fake_IsDBCSLeadByteEx
#define WideCharToMultiByte fake_WideCharToMultiByte
#define Sleep fake_Sleep
#define GetTickCount fake_GetTickCount
#define atexit fake_atexit
#define fwrite fake_fwrite
#define system fake_system

typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned short WCHAR;
typedef unsigned int DWORD;
typedef unsigned int UINT;
typedef void *HANDLE;

typedef struct {
    BOOL bKeyDown;
    WORD wRepeatCount;
    WORD wVirtualKeyCode;
    WORD wVirtualScanCode;
    union {
        WCHAR UnicodeChar;
        char AsciiChar;
    } uChar;
    DWORD dwControlKeyState;
} KEY_EVENT_RECORD;

typedef struct {
    WORD EventType;
    union {
        KEY_EVENT_RECORD KeyEvent;
    } Event;
} INPUT_RECORD;

#define INVALID_HANDLE_VALUE ((HANDLE)(size_t)-1)
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define OPEN_EXISTING 3

#define KEY_EVENT 0x01
#define MOUSE_EVENT 0x02
#define WINDOW_BUFFER_SIZE_EVENT 0x04
#define FOCUS_EVENT 0x10

#define RIGHT_ALT_PRESSED 0x0001
#define LEFT_ALT_PRESSED 0x0002
#define LEFT_CTRL_PRESSED 0x0008
#define SHIFT_PRESSED 0x0010
#define ENHANCED_KEY 0x0100

#define ENABLE_PROCESSED_INPUT 0x0001
#define ENABLE_VIRTUAL_TERMINAL_INPUT 0x0200

#define CP_UTF8 65001

#define VK_BACK 0x08
#define VK_CLEAR 0x0C
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12 /* Alt */
#define VK_CAPITAL 0x14
#define VK_HANGUL 0x15
#define VK_ESCAPE 0x1B
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_INSERT 0x2D
#define VK_DELETE 0x2E
#define VK_NUMPAD0 0x60
#define VK_F1 0x70
#define VK_F10 0x79
#define VK_F11 0x7A
#define VK_F12 0x7B

#ifdef __cplusplus
extern "C" {
#endif

HANDLE CreateFileA(const char *name, DWORD access, DWORD share, void *security, DWORD disposition, DWORD flags, HANDLE model);
BOOL GetConsoleMode(HANDLE console, DWORD *mode);
BOOL SetConsoleMode(HANDLE console, DWORD mode);
BOOL GetNumberOfConsoleInputEvents(HANDLE console, DWORD *count);
BOOL ReadConsoleInputW(HANDLE console, INPUT_RECORD *events, DWORD size, DWORD *count);
UINT GetConsoleCP(void);
BOOL IsDBCSLeadByteEx(UINT code_page, BYTE byte);
int WideCharToMultiByte(UINT code_page, DWORD flags, const WCHAR *text, int units, char *bytes, int size, const char *instead, BOOL *used);
void Sleep(DWORD ms);
DWORD GetTickCount(void);
int atexit(void (*function)(void));
size_t fwrite(const void *bytes, size_t size, size_t count, FILE *file);
int system(const char *command);

#ifdef __cplusplus
}
#endif

#endif
