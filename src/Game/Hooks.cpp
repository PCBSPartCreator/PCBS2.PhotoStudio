#include "Game/Hooks.h"

#include "Core/Log.h"
#include "External/xpl_api.h"

using il2cpp::Class;
using il2cpp::Method;
using il2cpp::Object;

namespace
{
    HookClient g_client;
    XplApi g_xpl;

    template <typename Original>
    bool Hook(Class type, const char* name, const char* parameters, Original detour, Original& original)
    {
        const Method method = il2cpp::FindMethod(type, name, parameters);
        if (!method)
            return false;
        if (g_xpl.CreateHook(*static_cast<void**>(method), reinterpret_cast<void*>(detour), reinterpret_cast<void**>(&original)))
            return true;
        Log("Hook failed: %s(%s). Another addon may use the same method.", name, parameters);
        return false;
    }

    // IL2CPP exceptions unwind through these frames, so the camera is restored in a termination handler.
    template <typename Call>
    void WithFreeCamera(Call call)
    {
        const bool active = g_client.beginCamera();
        __try
        {
            call();
        }
        __finally
        {
            if (active)
                g_client.endCamera();
        }
    }

    void (*o_renderLoop)(Object, void*, Object, Method);
    void RenderLoop(Object asset, void* context, Object request, Method method)
    {
        WithFreeCamera([=] { o_renderLoop(asset, context, request, method); });
    }

    // Distinct instantiations give every hooked update its own original pointer.
    template <int Id>
    struct Update
    {
        static inline void (*original)(Object, Method);

        static void WithCamera(Object self, Method method)
        {
            WithFreeCamera([=] { original(self, method); });
        }
        static void Pausable(Object self, Method method)
        {
            if (!g_client.isBlocked())
                original(self, method);
        }
    };

    template <int Id, typename Result, typename... Args>
    struct Input
    {
        static inline Result (*original)(Args..., Method);

        static Result Detour(Args... args, Method method)
        {
            return g_client.isBlocked() ? Result{} : original(args..., method);
        }
    };

    void (*o_lateUpdate)(Object, Method);
    void LateUpdate(Object self, Method method)
    {
        if (!g_client.isBlocked())
            o_lateUpdate(self, method);
        g_client.lateUpdate();
    }

    void (*o_onGui)(Object, Method);
    void OnGui(Object self, Method method)
    {
        o_onGui(self, method);
        g_client.drawGui();
    }

    void (*o_buttonClick)(Object, Method);
    void ButtonClick(Object self, Method method)
    {
        o_buttonClick(self, method);
        g_client.menuButtonClicked(self);
    }

    template <int Id>
    bool HookPausable(Class type, const char* name)
    {
        return Hook(type, name, "", &Update<Id>::Pausable, Update<Id>::original);
    }

    template <int Id>
    bool HookWithCamera(const char* className)
    {
        return Hook(il2cpp::FindClass("", className), "Update", "", &Update<Id>::WithCamera, Update<Id>::original);
    }

    template <int Id, typename Result, typename... Args>
    bool HookInput(Class type, const char* name, const char* parameters)
    {
        using Target = Input<Id, Result, Args...>;
        return Hook(type, name, parameters, &Target::Detour, Target::original);
    }
}

bool InstallHooks(const HookClient& client)
{
    g_client = client;
    if (!XPL_ResolveApi(&g_xpl))
    {
        Log("PCBS2.XPL hook service not found.");
        return false;
    }

    const Class controller = il2cpp::FindClass("", "GameController");
    const Class button = il2cpp::FindClass("", "InputButton");
    const Class axis = il2cpp::FindClass("", "InputAxis");
    const Class input = il2cpp::FindClass("UnityEngine", "Input");

    bool ok = Hook(il2cpp::FindClass("UnityEngine.Rendering", "RenderPipelineManager"), "DoRenderLoop_Internal",
        "UnityEngine.Rendering.RenderPipelineAsset,System.IntPtr,UnityEngine.Object", &RenderLoop, o_renderLoop);

    ok &= HookPausable<0>(controller, "Update");
    ok &= Hook(controller, "LateUpdate", "", &LateUpdate, o_lateUpdate);
    ok &= HookPausable<2>(il2cpp::FindClass("", "Walk"), "Update");
    ok &= HookPausable<3>(il2cpp::FindClass("UnityEngine.EventSystems", "EventSystem"), "Update");

    ok &= HookInput<0, float, Object>(button, "Get", "");
    ok &= HookInput<1, bool, Object>(button, "IsHeld", "");
    ok &= HookInput<2, bool, Object, bool>(button, "IsDown", "System.Boolean");
    ok &= HookInput<3, bool, Object>(button, "QuickPress", "");
    ok &= HookInput<4, bool, Object>(button, "IsDownOnJoystick", "");
    ok &= HookInput<5, bool, Object>(button, "IsUp", "");
    ok &= HookInput<6, bool, Object>(button, "ConsumeDown", "");
    ok &= HookInput<7, float, Object>(axis, "Get", "");
    ok &= HookInput<8, bool, int>(input, "GetKeyInt", "UnityEngine.KeyCode");
    ok &= HookInput<9, bool, int>(input, "GetKeyDownInt", "UnityEngine.KeyCode");
    ok &= HookInput<10, bool, int>(input, "GetKeyUpInt", "UnityEngine.KeyCode");
    ok &= HookInput<11, bool, int>(input, "GetMouseButton", "System.Int32");
    ok &= HookInput<12, bool, int>(input, "GetMouseButtonDown", "System.Int32");
    ok &= HookInput<13, bool, int>(input, "GetMouseButtonUp", "System.Int32");
    if (!ok)
        return false;

    // These systems adapt lights, LEDs and room visibility to the camera position. The photo studio works without them.
    if (!HookWithCamera<4>("LightManager") || !HookWithCamera<5>("LEDDriver") || !HookWithCamera<6>("CullVolumeManager"))
        Log("Some lights or rooms may not follow the camera of the Photo Studio in this game version.");
    if (!Hook(controller, "OnGUI", "", &OnGui, o_onGui))
        Log("The panel and notifications are not available in this game version.");
    if (!Hook(il2cpp::FindClass("", "IndividualMenuButton"), "ButtonClick", "", &ButtonClick, o_buttonClick))
        Log("The pause menu entry is not available in this game version.");
    return true;
}
