#pragma once

#include <string>

// Starts a new log file. Messages logged before this call are dropped.
void OpenLog(const std::wstring& path);
void Log(const char* format, ...);
