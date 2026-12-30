#include "Core/Log.h"

#include <share.h>

#include <cstdarg>
#include <cstdio>

namespace
{
    FILE* g_file = nullptr;
}

void OpenLog(const std::wstring& path)
{
    g_file = _wfsopen(path.c_str(), L"w", _SH_DENYWR);
}

void Log(const char* format, ...)
{
    if (!g_file)
        return;
    fputs("[PCBS2.PhotoStudio] ", g_file);
    va_list args;
    va_start(args, format);
    vfprintf(g_file, format, args);
    va_end(args);
    fputc('\n', g_file);
    fflush(g_file);
}
