#pragma once

#include <string>
#include <string_view>

// Folder that contains the addon DLL, with a trailing backslash.
std::wstring ModuleFolder();

// Data embedded in the module under a name. Empty if it does not exist.
std::string_view EmbeddedFile(const wchar_t* name);

enum class ReadResult { Ok, Missing, Failed };
ReadResult ReadTextFile(const std::wstring& path, std::string& text);

// Replaces the file in one step, so an interrupted write cannot damage an existing file.
bool WriteWholeFile(const std::wstring& path, std::string_view data);
