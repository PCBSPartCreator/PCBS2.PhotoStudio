#include "Core/Files.h"

#include <windows.h>

namespace
{
    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }
}

std::string_view EmbeddedFile(const wchar_t* name)
{
    const HMODULE module = ThisModule();
    const HRSRC resource = FindResourceW(module, name, MAKEINTRESOURCEW(10));   // RT_RCDATA
    const HGLOBAL data = resource ? LoadResource(module, resource) : nullptr;
    return data ? std::string_view(static_cast<const char*>(LockResource(data)), SizeofResource(module, resource)) : std::string_view();
}

std::wstring ModuleFolder()
{
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(ThisModule(), path.data(), static_cast<DWORD>(path.size())));
    return path.substr(0, path.find_last_of(L'\\') + 1);
}

ReadResult ReadTextFile(const std::wstring& path, std::string& text)
{
    constexpr DWORD kMaximumSize = 1 << 20;

    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_FILE_NOT_FOUND ? ReadResult::Missing : ReadResult::Failed;

    LARGE_INTEGER size;
    DWORD read = 0;
    bool ok = GetFileSizeEx(file, &size) && size.QuadPart <= kMaximumSize;
    if (ok)
    {
        text.resize(static_cast<size_t>(size.QuadPart));
        ok = ReadFile(file, text.data(), static_cast<DWORD>(text.size()), &read, nullptr) != 0;
        text.resize(read);
    }
    CloseHandle(file);
    return ok ? ReadResult::Ok : ReadResult::Failed;
}

bool WriteWholeFile(const std::wstring& path, std::string_view data)
{
    const std::wstring temporary = path + L".tmp";
    const HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;

    DWORD written = 0;
    const bool ok = WriteFile(file, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) && written == data.size();
    CloseHandle(file);
    if (ok && MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
        return true;
    DeleteFileW(temporary.c_str());
    return false;
}
