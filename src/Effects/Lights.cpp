#include "Effects/Lights.h"

#include "Game/Game.h"
#include "Game/Il2Cpp.h"

using il2cpp::Class;
using il2cpp::Function;
using il2cpp::Handle;
using il2cpp::Object;

namespace
{
    constexpr int kSpot = 0;                // UnityEngine.LightType
    constexpr int kCandela = 1;             // UnityEngine.Rendering.LightUnit
    constexpr float kMaximumCandela = 200;  // most lights of the game have 8 to 32
    constexpr float kRange = 20;
    constexpr float kInnerAnglePercent = 50;
    constexpr int kShadowResolution = 1024;

    Class g_gameObject;
    Function<void(Object, Object)> GameObject_construct;
    Function<Object(Object)> GameObject_transform;
    Function<void(Object, const Vec3*, const Quat*)> Transform_setPose;
    Function<Object(Object, int)> GameObject_addLight;
    Function<void(Object, float, int)> Light_setIntensity;
    Function<void(Object, const Color*, float)> Light_setColor;
    Function<void(Object, float, float)> Light_setSpotAngle;
    Function<void(Object, float)> Light_setRange;
    Function<void(Object, bool)> Light_enableShadows;
    Function<void(Object, int)> Light_setShadowResolution;

    struct
    {
        Handle object, data;
    } g_lights[kLightCount];
}

namespace game
{
    bool ResolveLights()
    {
        const Class transform = il2cpp::FindClass("UnityEngine", "Transform");
        const Class extension = il2cpp::FindClass("UnityEngine.Rendering.HighDefinition", "GameObjectExtension");
        const Class light = il2cpp::FindClass("UnityEngine.Rendering.HighDefinition", "HDAdditionalLightData");
        g_gameObject = il2cpp::FindClass("UnityEngine", "GameObject");

        bool ok = GameObject_construct.Bind(g_gameObject, ".ctor", "System.String");
        ok &= GameObject_transform.Bind(g_gameObject, "get_transform", "");
        ok &= Transform_setPose.Bind(transform, "SetPositionAndRotation", "UnityEngine.Vector3,UnityEngine.Quaternion");
        ok &= GameObject_addLight.Bind(extension, "AddHDLight", "UnityEngine.GameObject,UnityEngine.LightType");
        ok &= Light_setIntensity.Bind(light, "SetIntensity", "System.Single,UnityEngine.Rendering.LightUnit");
        ok &= Light_setColor.Bind(light, "SetColor", "UnityEngine.Color,System.Single");
        ok &= Light_setSpotAngle.Bind(light, "SetSpotAngle", "System.Single,System.Single");
        ok &= Light_setRange.Bind(light, "SetRange", "System.Single");
        ok &= Light_enableShadows.Bind(light, "EnableShadows", "System.Boolean");
        ok &= Light_setShadowResolution.Bind(light, "SetShadowResolution", "System.Int32");
        return ok;
    }

    void ApplyLights(const LightSettings (&lights)[kLightCount])
    {
        for (int i = 0; i < kLightCount; ++i)
        {
            const LightSettings& settings = lights[i];
            auto& [object, data] = g_lights[i];
            if (!settings.on)
            {
                Destroy(object);
                data.Clear();
                continue;
            }
            if (!IsAlive(object.Get()))
            {
                object.Set(il2cpp::NewObject(g_gameObject));
                GameObject_construct(object.Get(), il2cpp::NewString("PCBS2.PhotoStudio.Light"));
                data.Set(GameObject_addLight(object.Get(), kSpot));
                Light_setRange(data.Get(), kRange);
                Light_setShadowResolution(data.Get(), kShadowResolution);
            }

            // The eye notices differences between dark lights more easily.
            const float brightness = settings.brightness / 100;
            const Color color = ColorOfHue(settings.hue, settings.saturation);
            constexpr float kKeepTemperature = -1;
            Transform_setPose(GameObject_transform(object.Get()), &settings.pose.position, &settings.pose.rotation);
            Light_setIntensity(data.Get(), kMaximumCandela * brightness * brightness, kCandela);
            Light_setColor(data.Get(), &color, kKeepTemperature);
            Light_setSpotAngle(data.Get(), settings.beamAngle, kInnerAnglePercent);
            Light_enableShadows(data.Get(), settings.shadows);
        }
    }

    void RemoveLights()
    {
        for (auto& [object, data] : g_lights)
        {
            Destroy(object);
            data.Clear();
        }
    }
}
