#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>

namespace {
LONG WINAPI recordCrash(EXCEPTION_POINTERS *info) {
    wchar_t file[MAX_PATH + 32]{};
    auto n = GetTempPathW(MAX_PATH, file);
    if (!n || n >= MAX_PATH)
        return EXCEPTION_CONTINUE_SEARCH;
    lstrcatW(file, L"Gaze-crash.log");
    auto log = CreateFileW(file, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (log != INVALID_HANDLE_VALUE) {
        SYSTEMTIME now;
        GetSystemTime(&now);
        char line[192];
        int size = std::snprintf(line, sizeof line, "%04d-%02d-%02d %02d:%02d:%02d UTC PID %lu code %08lx at %p\r\n",
            now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond, GetCurrentProcessId(),
            info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress);
        DWORD written;
        if(size > 0 && size < int(sizeof line)) WriteFile(log,line,DWORD(size),&written,nullptr);
        CloseHandle(log);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
const auto previous = SetUnhandledExceptionFilter(recordCrash);
}
