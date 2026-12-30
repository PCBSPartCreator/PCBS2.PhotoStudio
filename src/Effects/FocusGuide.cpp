#include "Effects/FocusGuide.h"

#include <iterator>

#include "Core/Log.h"
#include "Game/Game.h"
#include "Game/Il2Cpp.h"
#include "UI/Panel.h"

using il2cpp::Class;
using il2cpp::Function;
using il2cpp::Handle;
using il2cpp::Object;

namespace
{
    // Every line needs two planes in front of the camera. The rear one marks everything behind it in the stencil buffer. The front one
    // colors everything behind it that is not marked, which leaves the narrow slice between both. A white line lies on a wider dark one.
    constexpr float kSlice = 0.01f;     // thickness of the dark line relative to the distance
    constexpr int kPlanesPerLine = 4;   // rear and front of the dark line, rear and front of the white line
    constexpr Color kDark{ 0.03f, 0.08f, 0.25f, 0.8f };
    constexpr Color kWhite{ 1, 1, 1, 1 };
    constexpr int kQuad = 5;            // UnityEngine.PrimitiveType
    constexpr int kFirstUserBit = 64;   // UserStencilUsage.UserBit0, the render pipeline leaves it to the game
    constexpr int kKeep = 0, kReplace = 2;                     // UnityEngine.Rendering.StencilOp
    constexpr int kEqual = 3, kLessEqual = 4, kAlways = 8;     // UnityEngine.Rendering.CompareFunction
    constexpr int kAllChannels = 15;
    constexpr int kQueue = 3080;        // behind the other transparent objects of the render pipeline

    Class g_gameObject, g_material, g_collider, g_renderer;
    Function<Object(int)> GameObject_createPrimitive;
    Function<Object(Object, Object)> GameObject_find;
    Function<Object(Object)> GameObject_transform;
    Function<void(Object, bool)> GameObject_setActive;
    Function<void(Object, const Vec3*, const Quat*)> Transform_setPose;
    Function<void(Object, const Vec3*)> Transform_setScale;
    Function<void(Object, bool)> Collider_setEnabled;
    Function<void(Object, Object)> Renderer_setMaterial;
    Function<void(Object, int)> Renderer_setShadows;
    Function<Object(Object)> Shader_find;
    Function<void(Object, Object)> Material_construct;
    Function<void(Object, const Color*)> Material_setColor;
    Function<void(Object, Object, float)> Material_setFloat;
    Function<void(Object, int)> Material_setQueue;

    struct Plane
    {
        Handle object, material;
    };
    Plane g_planes[2 * kPlanesPerLine];   // first the near line, then the far one
    bool g_visible = false;

    void CreatePlane(Plane& plane, int index, Object shader)
    {
        const bool rear = index % 2 == 0;
        const int bit = kFirstUserBit << index / kPlanesPerLine;
        plane.material.Set(il2cpp::NewObject(g_material));
        const Object material = plane.material.Get();
        Material_construct(material, shader);
        Material_setColor(material, index % kPlanesPerLine < 2 ? &kDark : &kWhite);
        Material_setQueue(material, kQueue + index);
        const auto set = [material](const char* name, int value)
        {
            Material_setFloat(material, il2cpp::NewString(name), static_cast<float>(value));
        };
        set("unity_GUIZTestMode", kLessEqual);
        set("_Stencil", rear ? bit : 0);
        set("_StencilComp", rear ? kAlways : kEqual);
        set("_StencilOp", rear ? kReplace : kKeep);
        set("_StencilReadMask", bit);
        set("_StencilWriteMask", bit);
        set("_ColorMask", rear ? 0 : kAllChannels);

        plane.object.Set(GameObject_createPrimitive(kQuad));
        const Object collider = GameObject_find(plane.object.Get(), il2cpp::TypeObject(g_collider));
        if (game::IsAlive(collider))
            Collider_setEnabled(collider, false);
        const Object renderer = GameObject_find(plane.object.Get(), il2cpp::TypeObject(g_renderer));
        Renderer_setMaterial(renderer, material);
        Renderer_setShadows(renderer, 0);
    }

    bool CreatePlanes()
    {
        game::RemoveFocusGuide();
        const Object shader = Shader_find(il2cpp::NewString("UI/Default"));
        if (!game::IsAlive(shader))
            return false;
        for (int i = 0; i < static_cast<int>(std::size(g_planes)); ++i)
            CreatePlane(g_planes[i], i, shader);
        g_visible = true;
        return true;
    }
}

namespace game
{
    bool ResolveFocusGuide()
    {
        const Class shader = il2cpp::FindClass("UnityEngine", "Shader");
        const Class transform = il2cpp::FindClass("UnityEngine", "Transform");
        g_gameObject = il2cpp::FindClass("UnityEngine", "GameObject");
        g_material = il2cpp::FindClass("UnityEngine", "Material");
        g_collider = il2cpp::FindClass("UnityEngine", "Collider");
        g_renderer = il2cpp::FindClass("UnityEngine", "Renderer");
        bool ok = GameObject_createPrimitive.Bind(g_gameObject, "CreatePrimitive", "UnityEngine.PrimitiveType");
        ok &= GameObject_find.Bind(g_gameObject, "GetComponent", "System.Type");
        ok &= GameObject_transform.Bind(g_gameObject, "get_transform", "");
        ok &= GameObject_setActive.Bind(g_gameObject, "SetActive", "System.Boolean");
        ok &= Transform_setPose.Bind(transform, "SetPositionAndRotation", "UnityEngine.Vector3,UnityEngine.Quaternion");
        ok &= Transform_setScale.Bind(transform, "set_localScale", "UnityEngine.Vector3");
        ok &= Collider_setEnabled.Bind(g_collider, "set_enabled", "System.Boolean");
        ok &= Renderer_setMaterial.Bind(g_renderer, "set_sharedMaterial", "UnityEngine.Material");
        ok &= Renderer_setShadows.Bind(g_renderer, "set_shadowCastingMode", "UnityEngine.Rendering.ShadowCastingMode");
        ok &= Shader_find.Bind(shader, "Find", "System.String");
        ok &= Material_construct.Bind(g_material, ".ctor", "UnityEngine.Shader");
        ok &= Material_setColor.Bind(g_material, "set_color", "UnityEngine.Color");
        ok &= Material_setFloat.Bind(g_material, "SetFloat", "System.String,System.Single");
        ok &= Material_setQueue.Bind(g_material, "set_renderQueue", "System.Int32");
        return ok;
    }

    bool UpdateFocusGuide(bool visible, const Pose& camera, const FocusRange& range, float aspect)
    {
        const bool exists = IsAlive(g_planes[0].object.Get());
        if (!visible && !(exists && g_visible))
            return true;
        if (!exists && !CreatePlanes())
        {
            Log("The shader of the focus guide was not found.");
            return false;
        }
        const float extent = std::tan(camera.fov * kDegToRad / 2);
        for (int i = 0; i < static_cast<int>(std::size(g_planes)); ++i)
        {
            const Object object = g_planes[i].object.Get();
            if (visible)
            {
                const float center = i < kPlanesPerLine ? range.nearEnd : range.farStart;
                // Keeps the line about equally wide on the screen, far away and with every lens.
                const float slice = std::min(kSlice * std::max(1.0f, center / 4) * extent / 0.577f, 0.2f);
                const float half = slice / (i % kPlanesPerLine < 2 ? 2 : 4);
                const float distance = center * (i % 2 == 0 ? 1 + half : 1 - half);
                const Vec3 position = camera.position + Rotate(camera.rotation, { 0, 0, distance });
                // Slightly larger than the view.
                const float height = 2.2f * distance * extent;
                const Vec3 scale{ height * aspect, height, 1 };
                const Object transform = GameObject_transform(object);
                Transform_setPose(transform, &position, &camera.rotation);
                Transform_setScale(transform, &scale);
            }
            if (visible != g_visible)
                GameObject_setActive(object, visible);
        }
        g_visible = visible;
        return true;
    }

    void RemoveFocusGuide()
    {
        for (Plane& plane : g_planes)
        {
            Destroy(plane.object);
            Destroy(plane.material);
        }
    }
}
