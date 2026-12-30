#pragma once

#include <cstdint>
#include <string>
#include <string_view>

// IL2CPP objects, classes and methods are opaque pointers. The first field of a method is its native address.
namespace il2cpp
{
    using Object = void*;
    using Class = void*;
    using Method = void*;

    bool Initialize();

    Class FindClass(const char* nameSpace, const char* name);

    // Matches the name and the comma-separated parameter types, for example "UnityEngine.Rect,System.String".
    Method FindMethod(Class type, const char* name, const char* parameters);

    // Returns -1 when the field does not exist.
    int FieldOffset(Class type, const char* name);
    bool FindField(int& offset, Class type, const char* name);
    void InitializeClass(Class type);

    // A static field that holds a reference. It may be declared in a base class.
    struct StaticField
    {
        Class owner = nullptr;
        void* field = nullptr;
    };
    bool FindStaticField(StaticField& field, Class type, const char* name);
    Object ReadStatic(const StaticField& field);

    // The System.Type object of a class.
    Object TypeObject(Class type);
    Object NewObject(Class type);
    Object NewString(const char* text);
    std::string ToUtf8(Object string);
    Class ClassOf(Object object);
    const char* ClassName(Object object);
    int ArrayLength(Object array);
    size_t ArrayHeaderSize();
    Object NewByteArray(std::string_view data);

    template <typename T>
    T& Field(Object object, int offset) { return *reinterpret_cast<T*>(static_cast<char*>(object) + offset); }

    template <typename T>
    T* ArrayData(Object array) { return reinterpret_cast<T*>(static_cast<char*>(array) + ArrayHeaderSize()); }

    template <typename Signature>
    class Function;

    // Calls the native code of a method directly. Structures larger than eight bytes are passed by pointer.
    template <typename Result, typename... Args>
    class Function<Result(Args...)>
    {
    public:
        bool Bind(Class type, const char* name, const char* parameters)
        {
            method_ = FindMethod(type, name, parameters);
            return method_ != nullptr;
        }
        Result operator()(Args... args) const
        {
            return (*reinterpret_cast<Result(**)(Args..., Method)>(method_))(args..., method_);
        }
        explicit operator bool() const { return method_ != nullptr; }

    private:
        Method method_ = nullptr;
    };

    // Keeps a managed object reachable while native code refers to it.
    class Handle
    {
    public:
        void Set(Object object);
        void Clear() { Set(nullptr); }
        Object Get() const { return object_; }

    private:
        Object object_ = nullptr;
        void* handle_ = nullptr;
    };
}
