#include "Capture/Photo.h"

#include <cstring>

#include "Core/Files.h"
#include "Game/Game.h"
#include "UI/Panel.h"

using il2cpp::Class;
using il2cpp::Field;
using il2cpp::Function;
using il2cpp::Object;

namespace
{
    // Temporal filters need several frames until the image is stable at the new resolution.
    constexpr int kFramesPerPhoto = 8;
    constexpr int kDepthBits = 24;
    constexpr int kFormatRgb24 = 3, kFormatRgba32 = 4;   // UnityEngine.TextureFormat

    Class g_renderTexture, g_texture, g_cameraData;
    int g_allowDynamicResolution = -1;

    struct Capture
    {
        il2cpp::Handle camera, target, texture, previousTarget;
        PhotoSize size{};
        bool previousDynamicResolution = false;
        bool active = false;
    };
    Capture g_capture;

    Function<Object(Object, Object)> Component_find;
    Function<Object(Object)> Camera_targetTexture;
    Function<void(Object, Object)> Camera_setTargetTexture;
    Function<void(Object)> Camera_render;
    Function<void(Object, int, int, int)> RenderTexture_construct;
    Function<bool(Object)> RenderTexture_create;
    Function<void(Object)> RenderTexture_release;
    Function<Object()> RenderTexture_active;
    Function<void(Object)> RenderTexture_setActive;
    Function<void(Object, int, int, int, bool)> Texture_construct;
    Function<void(Object, const Rect*, int, int)> Texture_readPixels;
    Function<uint8_t*(Object, int)> Texture_writableData;
    Function<Object(Object)> ImageConversion_encodeToPng;
    Function<void(float)> Time_setCaptureDeltaTime;
    Function<void(Object)> Object_destroy;
    Function<int()> SystemInfo_graphicsMemorySize;
    Function<int()> SystemInfo_maxTextureSize;
    Function<Object()> RenderPipelineManager_currentPipeline;
    Function<void(Object, int, int)> HDRenderPipeline_resetReferenceSize;

    // Render targets grow with the largest image and would keep that size.
    void ReleaseLargeRenderTargets()
    {
        if (!HDRenderPipeline_resetReferenceSize)
            return;
        const Object pipeline = RenderPipelineManager_currentPipeline();
        const game::ScreenSize screen = game::ReadScreenSize();
        if (pipeline && strcmp(il2cpp::ClassName(pipeline), "HDRenderPipeline") == 0)
            HDRenderPipeline_resetReferenceSize(pipeline, screen.width, screen.height);
    }

    Object CameraData(Object camera)
    {
        const Object data = Component_find(camera, il2cpp::TypeObject(g_cameraData));
        return game::IsAlive(data) ? data : nullptr;
    }

    // Copies the image from the graphics card into the texture.
    void ReadImage()
    {
        const Object previousActive = RenderTexture_active();
        const Rect area{ 0, 0, static_cast<float>(g_capture.size.width), static_cast<float>(g_capture.size.height) };
        RenderTexture_setActive(g_capture.target.Get());
        Texture_readPixels(g_capture.texture.Get(), &area, 0, 0);
        RenderTexture_setActive(previousActive);
    }

    // Returns the encoded file, or null when the graphics card has no memory for the image.
    Object RenderPng(Object camera, PhotoSize size)
    {
        Object png = nullptr;
        __try
        {
            if (game::BeginCapture(camera, size, 0))
            {
                for (int i = 0; i < kFramesPerPhoto; ++i)
                    Camera_render(camera);
                ReadImage();
                png = ImageConversion_encodeToPng(g_capture.texture.Get());
            }
        }
        __finally
        {
            game::EndCapture();
        }
        return png;
    }
}

namespace game
{
    bool ResolvePhoto()
    {
        const Class camera = il2cpp::FindClass("UnityEngine", "Camera");
        const Class unityObject = il2cpp::FindClass("UnityEngine", "Object");
        const Class imageConversion = il2cpp::FindClass("UnityEngine", "ImageConversion");
        const Class time = il2cpp::FindClass("UnityEngine", "Time");
        const Class systemInfo = il2cpp::FindClass("UnityEngine", "SystemInfo");
        const Class pipelineManager = il2cpp::FindClass("UnityEngine.Rendering", "RenderPipelineManager");
        const Class pipeline = il2cpp::FindClass("UnityEngine.Rendering.HighDefinition", "HDRenderPipeline");
        g_cameraData = il2cpp::FindClass("UnityEngine.Rendering.HighDefinition", "HDAdditionalCameraData");
        g_allowDynamicResolution = il2cpp::FieldOffset(g_cameraData, "allowDynamicResolution");
        g_renderTexture = il2cpp::FindClass("UnityEngine", "RenderTexture");
        g_texture = il2cpp::FindClass("UnityEngine", "Texture2D");

        bool ok = g_allowDynamicResolution >= 0;
        ok &= Component_find.Bind(il2cpp::FindClass("UnityEngine", "Component"), "GetComponent", "System.Type");
        ok &= Camera_targetTexture.Bind(camera, "get_targetTexture", "");
        ok &= Camera_setTargetTexture.Bind(camera, "set_targetTexture", "UnityEngine.RenderTexture");
        ok &= Camera_render.Bind(camera, "Render", "");
        ok &= RenderTexture_construct.Bind(g_renderTexture, ".ctor", "System.Int32,System.Int32,System.Int32");
        ok &= RenderTexture_create.Bind(g_renderTexture, "Create", "");
        ok &= RenderTexture_release.Bind(g_renderTexture, "Release", "");
        ok &= RenderTexture_active.Bind(g_renderTexture, "get_active", "");
        ok &= RenderTexture_setActive.Bind(g_renderTexture, "set_active", "UnityEngine.RenderTexture");
        ok &= Texture_construct.Bind(g_texture, ".ctor", "System.Int32,System.Int32,UnityEngine.TextureFormat,System.Boolean");
        ok &= Texture_readPixels.Bind(g_texture, "ReadPixels", "UnityEngine.Rect,System.Int32,System.Int32");
        Texture_writableData.Bind(g_texture, "GetWritableImageData", "System.Int32");
        Time_setCaptureDeltaTime.Bind(time, "set_captureDeltaTime", "System.Single");
        ok &= ImageConversion_encodeToPng.Bind(imageConversion, "EncodeToPNG", "UnityEngine.Texture2D");
        ok &= Object_destroy.Bind(unityObject, "Destroy", "UnityEngine.Object");
        ok &= SystemInfo_graphicsMemorySize.Bind(systemInfo, "get_graphicsMemorySize", "");
        ok &= SystemInfo_maxTextureSize.Bind(systemInfo, "get_maxTextureSize", "");
        ok &= RenderPipelineManager_currentPipeline.Bind(pipelineManager, "get_currentPipeline", "");
        HDRenderPipeline_resetReferenceSize.Bind(pipeline, "ResetRTHandleReferenceSize", "System.Int32,System.Int32");
        return ok;
    }

    bool CanRenderPhoto(PhotoSize size)
    {
        const int limit = SystemInfo_maxTextureSize();
        return size.width <= limit && size.height <= limit;
    }

    bool IsGraphicsMemoryLow(PhotoSize size) { return !FitsGraphicsMemory(size, SystemInfo_graphicsMemorySize()); }

    bool CanCaptureVideo() { return Texture_writableData && Time_setCaptureDeltaTime; }

    bool BeginCapture(Object camera, PhotoSize size, int framesPerSecond)
    {
        EndCapture();
        const Object target = il2cpp::NewObject(g_renderTexture);
        RenderTexture_construct(target, size.width, size.height, kDepthBits);
        const Object cameraData = CameraData(camera);
        g_capture.camera.Set(camera);
        g_capture.target.Set(target);
        g_capture.previousTarget.Set(Camera_targetTexture(camera));
        g_capture.size = size;
        g_capture.previousDynamicResolution = cameraData && Field<bool>(cameraData, g_allowDynamicResolution);
        g_capture.active = true;
        if (!RenderTexture_create(target))
        {
            EndCapture();
            return false;
        }
        const Object texture = il2cpp::NewObject(g_texture);
        Texture_construct(texture, size.width, size.height, framesPerSecond ? kFormatRgba32 : kFormatRgb24, false);
        g_capture.texture.Set(texture);
        Camera_setTargetTexture(camera, target);
        // DLSS would render fewer pixels and enlarge the image.
        if (cameraData)
            Field<bool>(cameraData, g_allowDynamicResolution) = false;
        if (framesPerSecond)
            Time_setCaptureDeltaTime(1.0f / static_cast<float>(framesPerSecond));
        return true;
    }

    const uint8_t* ReadFrame()
    {
        ReadImage();
        return Texture_writableData(g_capture.texture.Get(), 0);
    }

    void EndCapture()
    {
        if (!g_capture.active)
            return;
        g_capture.active = false;
        if (Time_setCaptureDeltaTime)
            Time_setCaptureDeltaTime(0);
        const Object camera = g_capture.camera.Get();
        if (IsAlive(camera))
        {
            Camera_setTargetTexture(camera, g_capture.previousTarget.Get());
            if (const Object cameraData = CameraData(camera))
                Field<bool>(cameraData, g_allowDynamicResolution) = g_capture.previousDynamicResolution;
        }
        RenderTexture_release(g_capture.target.Get());
        Object_destroy(g_capture.target.Get());
        if (g_capture.texture.Get())
            Object_destroy(g_capture.texture.Get());
        for (il2cpp::Handle* handle : { &g_capture.camera, &g_capture.target, &g_capture.texture, &g_capture.previousTarget })
            handle->Clear();
        ReleaseLargeRenderTargets();
    }

    bool SavePhoto(Object camera, PhotoSize size, const std::wstring& path)
    {
        il2cpp::Handle png;
        png.Set(RenderPng(camera, size));
        if (!png.Get())
            return false;
        const bool saved = WriteWholeFile(path, { il2cpp::ArrayData<char>(png.Get()), static_cast<size_t>(il2cpp::ArrayLength(png.Get())) });
        png.Clear();
        return saved;
    }
}
