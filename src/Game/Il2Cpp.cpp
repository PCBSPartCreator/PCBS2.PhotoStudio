#include "Game/Il2Cpp.h"

#include <windows.h>

#include <cstring>

#include "Core/Log.h"

// Unity 2023 and later use pointer-sized GC handles.
#define IL2CPP_EXPORTS(X) \
    X(void*, domain_get, ()) \
    X(void**, domain_get_assemblies, (void*, size_t*)) \
    X(void*, assembly_get_image, (void*)) \
    X(void*, class_from_name, (void*, const char*, const char*)) \
    X(void*, class_get_methods, (void*, void**)) \
    X(void*, class_get_field_from_name, (void*, const char*)) \
    X(const char*, class_get_name, (void*)) \
    X(const char*, method_get_name, (void*)) \
    X(uint32_t, method_get_param_count, (void*)) \
    X(void*, method_get_param, (void*, uint32_t)) \
    X(char*, type_get_name, (void*)) \
    X(void, free, (void*)) \
    X(size_t, field_get_offset, (void*)) \
    X(void*, field_get_parent, (void*)) \
    X(void, field_static_get_value, (void*, void*)) \
    X(void, runtime_class_init, (void*)) \
    X(void*, class_get_type, (void*)) \
    X(void*, type_get_object, (void*)) \
    X(void*, object_new, (void*)) \
    X(void*, object_get_class, (void*)) \
    X(void*, string_new, (const char*)) \
    X(const wchar_t*, string_chars, (void*)) \
    X(int, string_length, (void*)) \
    X(void*, array_new, (void*, uintptr_t)) \
    X(uint32_t, array_length, (void*)) \
    X(uint32_t, array_object_header_size, ()) \
    X(void*, gchandle_new, (void*, bool)) \
    X(void, gchandle_free, (void*))

namespace
{
#define X(result, name, parameters) result (*api_##name) parameters = nullptr;
    IL2CPP_EXPORTS(X)
#undef X
}

namespace il2cpp
{
    bool Initialize()
    {
        const HMODULE module = GetModuleHandleW(L"GameAssembly.dll");
        if (!module)
        {
            Log("GameAssembly.dll is not loaded.");
            return false;
        }
        bool complete = true;
#define X(result, name, parameters) \
        api_##name = reinterpret_cast<decltype(api_##name)>(GetProcAddress(module, "il2cpp_" #name)); \
        if (!api_##name) \
        { \
            Log("Export not found: il2cpp_" #name); \
            complete = false; \
        }
        IL2CPP_EXPORTS(X)
#undef X
        return complete;
    }

    Class FindClass(const char* nameSpace, const char* name)
    {
        size_t count = 0;
        void** assemblies = api_domain_get_assemblies(api_domain_get(), &count);
        for (size_t i = 0; i < count; ++i)
            if (Class type = api_class_from_name(api_assembly_get_image(assemblies[i]), nameSpace, name))
                return type;
        Log("Class not found: %s.%s", nameSpace, name);
        return nullptr;
    }

    Method FindMethod(Class type, const char* name, const char* parameters)
    {
        void* iterator = nullptr;
        while (Method method = type ? api_class_get_methods(type, &iterator) : nullptr)
        {
            if (strcmp(api_method_get_name(method), name) != 0)
                continue;
            std::string found;
            for (uint32_t i = 0; i < api_method_get_param_count(method); ++i)
            {
                char* parameter = api_type_get_name(api_method_get_param(method, i));
                if (i)
                    found += ',';
                if (parameter)
                    found += parameter;
                api_free(parameter);
            }
            if (found == parameters && *static_cast<void**>(method))
                return method;
        }
        Log("Method not found: %s.%s(%s)", type ? api_class_get_name(type) : "?", name, parameters);
        return nullptr;
    }

    int FieldOffset(Class type, const char* name)
    {
        if (void* field = type ? api_class_get_field_from_name(type, name) : nullptr)
            return static_cast<int>(api_field_get_offset(field));
        Log("Field not found: %s.%s", type ? api_class_get_name(type) : "?", name);
        return -1;
    }

    bool FindField(int& offset, Class type, const char* name)
    {
        offset = FieldOffset(type, name);
        return offset >= 0;
    }

    void InitializeClass(Class type) { api_runtime_class_init(type); }

    bool FindStaticField(StaticField& field, Class type, const char* name)
    {
        field.field = type ? api_class_get_field_from_name(type, name) : nullptr;
        if (!field.field)
        {
            Log("Field not found: %s.%s", type ? api_class_get_name(type) : "?", name);
            return false;
        }
        field.owner = api_field_get_parent(field.field);
        return true;
    }

    Object ReadStatic(const StaticField& field)
    {
        api_runtime_class_init(field.owner);
        Object value = nullptr;
        api_field_static_get_value(field.field, &value);
        return value;
    }

    Object TypeObject(Class type) { return api_type_get_object(api_class_get_type(type)); }
    Object NewObject(Class type) { return api_object_new(type); }
    Object NewString(const char* text) { return api_string_new(text); }
    Class ClassOf(Object object) { return api_object_get_class(object); }
    const char* ClassName(Object object) { return object ? api_class_get_name(api_object_get_class(object)) : "none"; }
    int ArrayLength(Object array) { return static_cast<int>(api_array_length(array)); }
    size_t ArrayHeaderSize() { return api_array_object_header_size(); }

    Object NewByteArray(std::string_view data)
    {
        const Object array = api_array_new(FindClass("System", "Byte"), data.size());
        std::memcpy(ArrayData<char>(array), data.data(), data.size());
        return array;
    }

    std::string ToUtf8(Object string)
    {
        const int length = string ? api_string_length(string) : 0;
        if (length <= 0)
            return {};
        const wchar_t* chars = api_string_chars(string);
        std::string text(WideCharToMultiByte(CP_UTF8, 0, chars, length, nullptr, 0, nullptr, nullptr), '\0');
        WideCharToMultiByte(CP_UTF8, 0, chars, length, text.data(), static_cast<int>(text.size()), nullptr, nullptr);
        return text;
    }

    void Handle::Set(Object object)
    {
        if (handle_)
            api_gchandle_free(handle_);
        handle_ = object ? api_gchandle_new(object, false) : nullptr;
        object_ = object;
    }
}
