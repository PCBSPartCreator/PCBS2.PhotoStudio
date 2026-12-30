#include "Effects/Effects.h"

#include "Game/Game.h"

using il2cpp::Class;
using il2cpp::Field;
using il2cpp::Function;
using il2cpp::Handle;
using il2cpp::Object;

namespace
{
    constexpr int kManualFocus = 2;     // DepthOfFieldMode.Manual
    constexpr int kCustomQuality = 3;   // uses the values of the volume instead of the graphics settings
    constexpr float kPriority = 1000;   // above all volumes of the game

    enum Component { kDepthOfField, kColors, kWhiteBalance, kTones, kVignette, kGrain, kAberration, kComponentCount };
    constexpr const char* kComponentNames[kComponentCount] = { "DepthOfField", "ColorAdjustments", "WhiteBalance", "ShadowsMidtonesHighlights",
        "Vignette", "FilmGrain", "ChromaticAberration" };

    struct Parameter
    {
        Component component;
        const char* name;
    };
    constexpr Parameter kParameters[] = {
        { kDepthOfField, "quality" }, { kDepthOfField, "focusMode" },
        { kDepthOfField, "nearFocusStart" }, { kDepthOfField, "nearFocusEnd" },
        { kDepthOfField, "farFocusStart" }, { kDepthOfField, "farFocusEnd" },
        { kDepthOfField, "m_NearMaxBlur" }, { kDepthOfField, "m_FarMaxBlur" }, { kDepthOfField, "m_PhysicallyBased" },
        { kDepthOfField, "m_FarSampleCount" },
        { kColors, "postExposure" }, { kColors, "contrast" }, { kColors, "saturation" },
        { kWhiteBalance, "temperature" }, { kWhiteBalance, "tint" },
        { kTones, "shadows" }, { kTones, "highlights" },
        { kVignette, "intensity" }, { kVignette, "smoothness" }, { kGrain, "intensity" }, { kAberration, "intensity" },
    };

    Class g_componentClasses[kComponentCount];
    Class g_gameObject, g_volumeClass, g_profileClass, g_cameraDataClass;

    struct
    {
        int active, priority, layerMask;
    } g_field;

    Function<void(Object, Object)> GameObject_construct;
    Function<Object(Object, Object)> GameObject_addComponent;
    Function<void(Object, int)> GameObject_setLayer;
    Function<Object(Object, Object)> Component_find;
    Function<Object(Object)> ScriptableObject_create;
    Function<Object(Object, Object, bool)> VolumeProfile_add;
    Function<void(Object, Object)> Volume_setProfile;
    Function<void(Object, bool)> Volume_setGlobal;

    Handle g_volumeObject, g_profile;
    Handle g_components[kComponentCount];
    EffectSettings g_applied;

    // The other cameras of the game, such as those of the monitors, evaluate fewer layers than its main camera.
    int VolumeLayer(Object camera)
    {
        const Object data = Component_find(camera, il2cpp::TypeObject(g_cameraDataClass));
        const unsigned mask = game::IsAlive(data) ? Field<unsigned>(data, g_field.layerMask) : 1;
        int layer = 31;
        while (layer > 0 && !(mask >> layer & 1))
            --layer;
        return layer;
    }

    void CreateVolume(Object camera)
    {
        game::RemoveEffects();
        g_profile.Set(ScriptableObject_create(il2cpp::TypeObject(g_profileClass)));
        for (int i = 0; i < kComponentCount; ++i)
            g_components[i].Set(VolumeProfile_add(g_profile.Get(), il2cpp::TypeObject(g_componentClasses[i]), true));

        g_volumeObject.Set(il2cpp::NewObject(g_gameObject));
        GameObject_construct(g_volumeObject.Get(), il2cpp::NewString("PCBS2.PhotoStudio.Effects"));
        GameObject_setLayer(g_volumeObject.Get(), VolumeLayer(camera));
        const Object volume = GameObject_addComponent(g_volumeObject.Get(), il2cpp::TypeObject(g_volumeClass));
        Volume_setGlobal(volume, true);
        Field<float>(volume, g_field.priority) = kPriority;
        Volume_setProfile(volume, g_profile.Get());
    }

    struct Tone
    {
        float r, g, b, offset;
    };

    // The render pipeline adds a negative offset to the brightness 1 and four times a positive one.
    Tone ToTone(float percent) { return { 1, 1, 1, percent / 100 * (percent > 0 ? 0.25f : 0.8f) }; }

    void SetActive(Component component, bool active) { Field<bool>(g_components[component].Get(), g_field.active) = active; }

    template <typename T>
    void SetParameter(Component component, const char* name, T value)
    {
        const Object parameter = Field<Object>(g_components[component].Get(), il2cpp::FieldOffset(g_componentClasses[component], name));
        Field<T>(parameter, il2cpp::FieldOffset(il2cpp::ClassOf(parameter), "m_Value")) = value;
    }
}

namespace game
{
    bool ResolveEffects()
    {
        const Class component = il2cpp::FindClass("UnityEngine", "Component");
        const Class scriptableObject = il2cpp::FindClass("UnityEngine", "ScriptableObject");
        const Class volumeComponent = il2cpp::FindClass("UnityEngine.Rendering", "VolumeComponent");
        g_gameObject = il2cpp::FindClass("UnityEngine", "GameObject");
        g_volumeClass = il2cpp::FindClass("UnityEngine.Rendering", "Volume");
        g_profileClass = il2cpp::FindClass("UnityEngine.Rendering", "VolumeProfile");
        g_cameraDataClass = il2cpp::FindClass("UnityEngine.Rendering.HighDefinition", "HDAdditionalCameraData");

        bool ok = GameObject_construct.Bind(g_gameObject, ".ctor", "System.String");
        ok &= GameObject_addComponent.Bind(g_gameObject, "AddComponent", "System.Type");
        ok &= GameObject_setLayer.Bind(g_gameObject, "set_layer", "System.Int32");
        ok &= Component_find.Bind(component, "GetComponent", "System.Type");
        ok &= ScriptableObject_create.Bind(scriptableObject, "CreateInstance", "System.Type");
        ok &= VolumeProfile_add.Bind(g_profileClass, "Add", "System.Type,System.Boolean");
        ok &= Volume_setProfile.Bind(g_volumeClass, "set_profile", "UnityEngine.Rendering.VolumeProfile");
        ok &= Volume_setGlobal.Bind(g_volumeClass, "set_isGlobal", "System.Boolean");

        ok &= il2cpp::FindField(g_field.active, volumeComponent, "active");
        ok &= il2cpp::FindField(g_field.priority, g_volumeClass, "priority");
        ok &= il2cpp::FindField(g_field.layerMask, g_cameraDataClass, "volumeLayerMask");

        ok &= il2cpp::FieldOffset(il2cpp::FindClass("UnityEngine.Rendering", "FloatParameter"), "m_Value") >= 0;
        for (int i = 0; i < kComponentCount; ++i)
            g_componentClasses[i] = il2cpp::FindClass("UnityEngine.Rendering.HighDefinition", kComponentNames[i]);
        for (const Parameter& parameter : kParameters)
            ok &= il2cpp::FieldOffset(g_componentClasses[parameter.component], parameter.name) >= 0;
        return ok;
    }

    void ApplyEffects(Object camera, const EffectSettings& settings)
    {
        const bool exists = IsAlive(g_volumeObject.Get());
        if (exists ? settings == g_applied : settings == EffectSettings{})
            return;
        if (!exists)
        {
            CreateVolume(camera);
            SetParameter(kDepthOfField, "quality", kCustomQuality);
            SetParameter(kDepthOfField, "focusMode", kManualFocus);
            // The default method blurs everything in front of the sharp area as much as the closest object nearby.
            SetParameter(kDepthOfField, "m_PhysicallyBased", true);
            SetBlurSamples(BlurSamples(ReadScreenSize().height, kLiveRings));
        }

        const FocusRange focus = CalculateFocusRange(settings.focusDistance, settings.aperture);
        SetActive(kDepthOfField, settings.depthOfField);
        SetParameter(kDepthOfField, "nearFocusStart", focus.nearStart);
        SetParameter(kDepthOfField, "nearFocusEnd", focus.nearEnd);
        SetParameter(kDepthOfField, "farFocusStart", focus.farStart);
        SetParameter(kDepthOfField, "farFocusEnd", focus.farEnd);
        // Radii on a screen with 1080 lines. The limits of the pipeline are 8 and 16.
        SetParameter(kDepthOfField, "m_NearMaxBlur", BlurStrength(settings.aperture) * 8);
        SetParameter(kDepthOfField, "m_FarMaxBlur", BlurStrength(settings.aperture) * 16);

        SetParameter(kColors, "postExposure", settings.exposure);
        SetParameter(kColors, "contrast", settings.contrast);
        SetParameter(kColors, "saturation", settings.saturation);
        SetParameter(kWhiteBalance, "temperature", settings.temperature);
        SetParameter(kWhiteBalance, "tint", settings.tint);

        SetActive(kTones, settings.shadows != 0 || settings.highlights != 0);
        SetParameter(kTones, "shadows", ToTone(settings.shadows));
        SetParameter(kTones, "highlights", ToTone(settings.highlights));
        SetActive(kVignette, settings.vignette > 0);
        SetParameter(kVignette, "intensity", settings.vignette * 0.006f);
        SetParameter(kVignette, "smoothness", 0.5f);
        SetActive(kGrain, settings.grain > 0);
        SetParameter(kGrain, "intensity", settings.grain / 100);
        SetActive(kAberration, settings.aberration > 0);
        SetParameter(kAberration, "intensity", settings.aberration / 100);
        g_applied = settings;
    }

    void SetBlurSamples(int count)
    {
        // This method uses the higher one of the near and the far count for everything.
        if (IsAlive(g_volumeObject.Get()))
            SetParameter(kDepthOfField, "m_FarSampleCount", count);
    }

    void RemoveEffects()
    {
        Destroy(g_volumeObject);
        for (Handle& component : g_components)
            Destroy(component);
        Destroy(g_profile);
    }
}
