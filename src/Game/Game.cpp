#include "Game/Game.h"

#include <algorithm>

#include "Core/Log.h"

using il2cpp::Class;
using il2cpp::Field;
using il2cpp::Function;
using il2cpp::Handle;
using il2cpp::Object;

namespace
{
    constexpr const char* kMainMenuScene = "Main_Menu";

    struct
    {
        int activeCamera, currentState, paused, uiShowing, canvases;
        int loading;
        int nativeObject;
        int versionText, softwareCursor;
    } g_field;

    Class g_eos, g_localization, g_gui, g_guiStyle;
    il2cpp::StaticField g_gameController, g_loadingScreen, g_commonUi;

    Function<Object(Object)> Component_transform;
    Function<void(Object)> Object_destroy;
    Function<bool(Object)> Behaviour_enabled;
    Function<void(Object, bool)> Behaviour_setEnabled;
    Function<bool(Object)> Behaviour_isActiveAndEnabled;
    Function<bool(Object)> GameObject_activeSelf;
    Function<void(Object, bool)> GameObject_setActive;

    Function<void(Object, Vec3*, Quat*)> Transform_pose;
    Function<void(Object, Vec3*, Quat*)> Transform_localPose;
    Function<void(Object, const Vec3*, const Quat*)> Transform_setPose;
    Function<void(Object, const Vec3*, const Quat*)> Transform_setLocalPose;

    Function<float(Object)> Camera_fieldOfView;
    Function<void(Object, float)> Camera_setFieldOfView;
    Function<float(Object)> Camera_focalLength;
    Function<void(Object, float)> Camera_setFocalLength;
    Function<bool(Object)> Camera_physical;
    Function<float(Object)> Camera_nearClipPlane;
    Function<void(Object, float)> Camera_setNearClipPlane;
    Function<bool(Object)> Camera_occlusionCulling;
    Function<void(Object, bool)> Camera_setOcclusionCulling;

    Function<float()> Time_unscaledDeltaTime;
    Function<float()> Time_timeScale;
    Function<void(float)> Time_setTimeScale;
    Function<int()> Cursor_lockState;
    Function<void(int)> Cursor_setLockState;
    Function<bool()> Cursor_visible;
    Function<void(bool)> Cursor_setVisible;
    Function<float(Object)> Input_axisRaw;
    Function<Vec2()> Input_scrollDelta;
    Function<void(Vec3*)> Input_mousePosition;
    Function<int()> Screen_height;
    Function<int()> Screen_width;
    Function<int()> SceneManager_activeScene;
    Function<Object(int)> Scene_name;
    Function<void(Object, bool)> GameController_setUiShowing;
    Function<bool()> Eos_overlayEnabled;
    Function<Object()> Localization_languageCode;

    Function<Object()> Gui_skin;
    Function<void(const Rect*, Object, Object)> Gui_label;
    Function<void(const Color*)> Gui_setColor;
    Function<void(Color*)> Gui_color;
    Function<void(const Rect*, Object)> Gui_drawTexture;
    Function<Object()> Texture_white;
    Function<Object()> Event_current;
    Function<int(Object)> Event_type;
    Function<Object(Object)> GuiSkin_label;
    Function<void(Object, Object)> GuiStyle_copy;
    Function<void(Object, Object)> GuiStyle_setFont;
    Function<void(Object, int)> GuiStyle_setFontSize;
    Function<void(Object, int)> GuiStyle_setAlignment;
    Function<void(Object, bool)> GuiStyle_setWordWrap;
    Function<Object(Object)> GuiStyle_normal;
    Function<void(Object, const Color*)> GuiStyleState_setTextColor;
    Function<Object(Object)> Text_font;
    bool g_guiAvailable = false;

    Handle g_mouseX, g_mouseY;
    Handle g_style;

    struct Label
    {
        std::string text;
        Handle string;
    };
    std::vector<Label> g_labels;

    Object CommonUi()
    {
        const Object instance = il2cpp::ReadStatic(g_commonUi);
        return game::IsAlive(instance) ? instance : nullptr;
    }

    // Appends the elements of a System.Collections.Generic.List of references.
    void ReadList(Object list, std::vector<Object>& elements)
    {
        const Class type = il2cpp::ClassOf(list);
        const int itemsOffset = il2cpp::FieldOffset(type, "_items");
        const int sizeOffset = il2cpp::FieldOffset(type, "_size");
        if (itemsOffset < 0 || sizeOffset < 0)
            return;
        const Object items = Field<Object>(list, itemsOffset);
        const int size = Field<int>(list, sizeOffset);
        for (int i = 0; items && i < size; ++i)
            elements.push_back(Field<Object>(items, static_cast<int>(il2cpp::ArrayHeaderSize() + i * sizeof(Object))));
    }

    void ResolveDrawing()
    {
        const Class text = il2cpp::FindClass("UnityEngine.UI", "Text");
        const Class skin = il2cpp::FindClass("UnityEngine", "GUISkin");
        const Class state = il2cpp::FindClass("UnityEngine", "GUIStyleState");
        const Class texture = il2cpp::FindClass("UnityEngine", "Texture2D");
        const Class event = il2cpp::FindClass("UnityEngine", "Event");
        g_gui = il2cpp::FindClass("UnityEngine", "GUI");
        g_guiStyle = il2cpp::FindClass("UnityEngine", "GUIStyle");
        g_field.versionText = il2cpp::FieldOffset(il2cpp::FindClass("", "CommonUI"), "VersionText");

        bool ok = g_field.versionText >= 0;
        ok &= Gui_skin.Bind(g_gui, "get_skin", "");
        ok &= Gui_color.Bind(g_gui, "get_color", "");
        ok &= Gui_setColor.Bind(g_gui, "set_color", "UnityEngine.Color");
        ok &= Gui_label.Bind(g_gui, "Label", "UnityEngine.Rect,System.String,UnityEngine.GUIStyle");
        ok &= GuiSkin_label.Bind(skin, "get_label", "");
        ok &= GuiStyle_copy.Bind(g_guiStyle, ".ctor", "UnityEngine.GUIStyle");
        ok &= GuiStyle_setFont.Bind(g_guiStyle, "set_font", "UnityEngine.Font");
        ok &= GuiStyle_setFontSize.Bind(g_guiStyle, "set_fontSize", "System.Int32");
        ok &= GuiStyle_setAlignment.Bind(g_guiStyle, "set_alignment", "UnityEngine.TextAnchor");
        ok &= GuiStyle_setWordWrap.Bind(g_guiStyle, "set_wordWrap", "System.Boolean");
        ok &= GuiStyle_normal.Bind(g_guiStyle, "get_normal", "");
        ok &= GuiStyleState_setTextColor.Bind(state, "set_textColor", "UnityEngine.Color");
        ok &= Gui_drawTexture.Bind(g_gui, "DrawTexture", "UnityEngine.Rect,UnityEngine.Texture");
        ok &= Texture_white.Bind(texture, "get_whiteTexture", "");
        ok &= Event_current.Bind(event, "get_current", "");
        ok &= Event_type.Bind(event, "get_type", "");
        ok &= Text_font.Bind(text, "get_font", "");
        g_guiAvailable = ok;
        if (!ok)
            Log("The panel and notifications are not available in this game version.");
    }

    Object TextStyle()
    {
        if (!g_style.Get())
        {
            const Object style = il2cpp::NewObject(g_guiStyle);
            GuiStyle_copy(style, GuiSkin_label(Gui_skin()));
            g_style.Set(style);

            const Object ui = CommonUi();
            const Object text = ui ? Field<Object>(ui, g_field.versionText) : nullptr;
            const Object font = game::IsAlive(text) ? Text_font(text) : nullptr;
            if (game::IsAlive(font))
                GuiStyle_setFont(style, font);
            GuiStyle_setWordWrap(style, false);
            const Color white{ 1, 1, 1, 1 };
            GuiStyleState_setTextColor(GuiStyle_normal(style), &white);
        }
        return g_style.Get();
    }
}

namespace game
{
    bool IsAlive(Object object) { return object && Field<void*>(object, g_field.nativeObject); }

    void Destroy(il2cpp::Handle& handle)
    {
        const Object object = handle.Get();
        handle.Clear();
        if (IsAlive(object))
            Object_destroy(object);
    }

    bool Resolve()
    {
        const Class unityObject = il2cpp::FindClass("UnityEngine", "Object");
        const Class component = il2cpp::FindClass("UnityEngine", "Component");
        const Class behaviour = il2cpp::FindClass("UnityEngine", "Behaviour");
        const Class gameObject = il2cpp::FindClass("UnityEngine", "GameObject");
        const Class transform = il2cpp::FindClass("UnityEngine", "Transform");
        const Class camera = il2cpp::FindClass("UnityEngine", "Camera");
        const Class time = il2cpp::FindClass("UnityEngine", "Time");
        const Class cursor = il2cpp::FindClass("UnityEngine", "Cursor");
        const Class input = il2cpp::FindClass("UnityEngine", "Input");
        const Class screen = il2cpp::FindClass("UnityEngine", "Screen");
        const Class sceneManager = il2cpp::FindClass("UnityEngine.SceneManagement", "SceneManager");
        const Class scene = il2cpp::FindClass("UnityEngine.SceneManagement", "Scene");
        const Class controller = il2cpp::FindClass("", "GameController");
        const Class loadingScreen = il2cpp::FindClass("", "NewLoadingScreen");
        const Class commonUi = il2cpp::FindClass("", "CommonUI");

        bool ok = il2cpp::FindStaticField(g_gameController, controller, "instance");
        ok &= il2cpp::FindStaticField(g_loadingScreen, loadingScreen, "_instance");
        ok &= il2cpp::FindStaticField(g_commonUi, commonUi, "s_instance");
        ok &= il2cpp::FindField(g_field.nativeObject, unityObject, "m_CachedPtr");
        ok &= il2cpp::FindField(g_field.activeCamera, controller, "m_activeCamera");
        ok &= il2cpp::FindField(g_field.currentState, controller, "m_currentState");
        ok &= il2cpp::FindField(g_field.paused, controller, "paused");
        ok &= il2cpp::FindField(g_field.uiShowing, controller, "isUIShowing");
        ok &= il2cpp::FindField(g_field.canvases, controller, "canvases");
        ok &= il2cpp::FindField(g_field.loading, loadingScreen, "m_loading");
        ok &= il2cpp::FindField(g_field.softwareCursor, commonUi, "softwareCursor");

        ok &= Component_transform.Bind(component, "get_transform", "");
        ok &= Object_destroy.Bind(unityObject, "Destroy", "UnityEngine.Object");
        ok &= Behaviour_enabled.Bind(behaviour, "get_enabled", "");
        ok &= Behaviour_setEnabled.Bind(behaviour, "set_enabled", "System.Boolean");
        ok &= Behaviour_isActiveAndEnabled.Bind(behaviour, "get_isActiveAndEnabled", "");
        ok &= GameObject_activeSelf.Bind(gameObject, "get_activeSelf", "");
        ok &= GameObject_setActive.Bind(gameObject, "SetActive", "System.Boolean");
        ok &= Transform_pose.Bind(transform, "GetPositionAndRotation", "UnityEngine.Vector3&,UnityEngine.Quaternion&");
        ok &= Transform_localPose.Bind(transform, "GetLocalPositionAndRotation", "UnityEngine.Vector3&,UnityEngine.Quaternion&");
        ok &= Transform_setPose.Bind(transform, "SetPositionAndRotation", "UnityEngine.Vector3,UnityEngine.Quaternion");
        ok &= Transform_setLocalPose.Bind(transform, "SetLocalPositionAndRotation", "UnityEngine.Vector3,UnityEngine.Quaternion");
        ok &= Camera_fieldOfView.Bind(camera, "get_fieldOfView", "");
        ok &= Camera_setFieldOfView.Bind(camera, "set_fieldOfView", "System.Single");
        ok &= Camera_focalLength.Bind(camera, "get_focalLength", "");
        ok &= Camera_setFocalLength.Bind(camera, "set_focalLength", "System.Single");
        ok &= Camera_physical.Bind(camera, "get_usePhysicalProperties", "");
        ok &= Camera_nearClipPlane.Bind(camera, "get_nearClipPlane", "");
        ok &= Camera_setNearClipPlane.Bind(camera, "set_nearClipPlane", "System.Single");
        ok &= Camera_occlusionCulling.Bind(camera, "get_useOcclusionCulling", "");
        ok &= Camera_setOcclusionCulling.Bind(camera, "set_useOcclusionCulling", "System.Boolean");
        ok &= Time_unscaledDeltaTime.Bind(time, "get_unscaledDeltaTime", "");
        ok &= Time_timeScale.Bind(time, "get_timeScale", "");
        ok &= Time_setTimeScale.Bind(time, "set_timeScale", "System.Single");
        ok &= Cursor_lockState.Bind(cursor, "get_lockState", "");
        ok &= Cursor_setLockState.Bind(cursor, "set_lockState", "UnityEngine.CursorLockMode");
        ok &= Cursor_visible.Bind(cursor, "get_visible", "");
        ok &= Cursor_setVisible.Bind(cursor, "set_visible", "System.Boolean");
        ok &= Input_axisRaw.Bind(input, "GetAxisRaw", "System.String");
        ok &= Input_scrollDelta.Bind(input, "get_mouseScrollDelta", "");
        ok &= Input_mousePosition.Bind(input, "get_mousePosition", "");
        ok &= Screen_height.Bind(screen, "get_height", "");
        ok &= Screen_width.Bind(screen, "get_width", "");
        ok &= SceneManager_activeScene.Bind(sceneManager, "GetActiveScene", "");
        ok &= Scene_name.Bind(scene, "GetNameInternal", "System.Int32");
        ok &= GameController_setUiShowing.Bind(controller, "SetUIShowing", "System.Boolean");

        g_eos = il2cpp::FindClass("", "EOSSDKComponent");
        Eos_overlayEnabled.Bind(g_eos, "OverlayEnabled", "");
        g_localization = il2cpp::FindClass("I2.Loc", "LocalizationManager");
        Localization_languageCode.Bind(g_localization, "get_CurrentLanguageCode", "");
        ResolveDrawing();
        return ok;
    }

    const char* ReadContext(Context& context)
    {
        context = {};
        const Object controller = il2cpp::ReadStatic(g_gameController);
        if (!IsAlive(controller))
            return "no game is running";

        const Object loadingScreen = il2cpp::ReadStatic(g_loadingScreen);
        if (IsAlive(loadingScreen) && Field<bool>(loadingScreen, g_field.loading))
            return "the game is loading";
        if (Field<bool>(controller, g_field.paused))
            return "the game is paused";

        const Object camera = Field<Object>(controller, g_field.activeCamera);
        if (!IsAlive(camera) || !Behaviour_isActiveAndEnabled(camera))
            return "the game camera is not active";
        const Object state = Field<Object>(controller, g_field.currentState);
        if (!state)
            return "the game has not started yet";

        context = { controller, camera, state, SceneManager_activeScene() };
        return nullptr;
    }

    std::string LanguageCode()
    {
        if (!Localization_languageCode)
            return {};
        il2cpp::InitializeClass(g_localization);
        return il2cpp::ToUtf8(Localization_languageCode());
    }

    std::string SceneName() { return il2cpp::ToUtf8(Scene_name(SceneManager_activeScene())); }

    bool InMainMenu() { return SceneName() == kMainMenuScene; }

    bool OverlayOpen()
    {
        if (!Eos_overlayEnabled)
            return false;
        il2cpp::InitializeClass(g_eos);
        return Eos_overlayEnabled();
    }

    Pose ReadPose(Object camera)
    {
        Pose pose{};
        Transform_pose(Component_transform(camera), &pose.position, &pose.rotation);
        pose.fov = Camera_fieldOfView(camera);
        return pose;
    }

    float UnscaledDeltaTime() { return Time_unscaledDeltaTime(); }
    float TimeScale() { return Time_timeScale(); }
    void SetTimeScale(float scale) { Time_setTimeScale(scale); }

    CursorState ReadCursor() { return { Cursor_lockState(), Cursor_visible() }; }

    void SetCursor(CursorState state)
    {
        const CursorState current = ReadCursor();
        if (current.lockState != state.lockState)
            Cursor_setLockState(state.lockState);
        if (current.visible != state.visible)
            Cursor_setVisible(state.visible);
    }

    MouseInput ReadMouse()
    {
        if (!g_mouseX.Get())
        {
            g_mouseX.Set(il2cpp::NewString("Mouse X"));
            g_mouseY.Set(il2cpp::NewString("Mouse Y"));
        }
        return { Input_axisRaw(g_mouseX.Get()), Input_axisRaw(g_mouseY.Get()), Input_scrollDelta().y };
    }

    ScreenSize ReadScreenSize() { return { Screen_width(), Screen_height() }; }

    void ReadMousePosition(float& x, float& y)
    {
        Vec3 position{};
        Input_mousePosition(&position);
        x = position.x;
        y = static_cast<float>(Screen_height()) - position.y;
    }

    bool CameraOverride::Apply(Object camera, const Pose& pose, bool overrideFov, const Config& config)
    {
        if (!IsAlive(camera))
            return false;

        camera_ = camera;
        transform_ = Component_transform(camera);
        Transform_localPose(transform_, &position_, &rotation_);

        lensChanged_ = overrideFov;
        if (lensChanged_)
        {
            // On a physical camera the field of view follows from the focal length.
            physical_ = Camera_physical(camera);
            fieldOfView_ = Camera_fieldOfView(camera);
            focalLength_ = Camera_focalLength(camera);
            Camera_setFieldOfView(camera, pose.fov);
        }
        nearClipPlane_ = Camera_nearClipPlane(camera);
        nearClipChanged_ = config.overrideNearClipPlane && nearClipPlane_ != config.nearClipPlane;
        if (nearClipChanged_)
            Camera_setNearClipPlane(camera, config.nearClipPlane);
        occlusionChanged_ = config.disableOcclusionCulling && Camera_occlusionCulling(camera);
        if (occlusionChanged_)
            Camera_setOcclusionCulling(camera, false);
        Transform_setPose(transform_, &pose.position, &pose.rotation);
        return true;
    }

    void CameraOverride::Restore()
    {
        if (!IsAlive(camera_))
            return;
        Transform_setLocalPose(transform_, &position_, &rotation_);
        if (occlusionChanged_)
            Camera_setOcclusionCulling(camera_, true);
        if (nearClipChanged_)
            Camera_setNearClipPlane(camera_, nearClipPlane_);
        if (lensChanged_)
        {
            if (physical_)
                Camera_setFocalLength(camera_, focalLength_);
            else
                Camera_setFieldOfView(camera_, fieldOfView_);
        }
    }

    void Hud::Begin(Object controller)
    {
        controller_.Set(controller);
        initiallyVisible_ = visible_ = Field<bool>(controller, g_field.uiShowing);
    }

    void Hud::SetVisible(bool visible)
    {
        const Object controller = controller_.Get();
        if (visible == visible_ || !IsAlive(controller))
            return;

        if (visible)
        {
            // The game enables every canvas, including those that were disabled before.
            GameController_setUiShowing(controller, true);
            for (Handle& canvas : disabledCanvases_)
            {
                if (IsAlive(canvas.Get()))
                    Behaviour_setEnabled(canvas.Get(), false);
                canvas.Clear();
            }
            disabledCanvases_.clear();
            if (IsAlive(hiddenCursor_.Get()))
                GameObject_setActive(hiddenCursor_.Get(), true);
            hiddenCursor_.Clear();
        }
        else
        {
            std::vector<Object> canvases;
            if (const Object list = Field<Object>(controller, g_field.canvases))
                ReadList(list, canvases);
            for (const Object canvas : canvases)
                if (IsAlive(canvas) && !Behaviour_enabled(canvas))
                    disabledCanvases_.emplace_back().Set(canvas);

            const Object ui = CommonUi();
            const Object cursor = ui ? Field<Object>(ui, g_field.softwareCursor) : nullptr;
            if (IsAlive(cursor) && GameObject_activeSelf(cursor))
            {
                hiddenCursor_.Set(cursor);
                GameObject_setActive(cursor, false);
            }
            GameController_setUiShowing(controller, false);
        }
        visible_ = visible;
    }

    void Hud::End()
    {
        SetVisible(initiallyVisible_);
        for (Handle& canvas : disabledCanvases_)
            canvas.Clear();
        disabledCanvases_.clear();
        hiddenCursor_.Clear();
        controller_.Clear();
        visible_ = true;
    }

    bool CanDraw() { return g_guiAvailable; }

    void Draw(const std::vector<DrawItem>& items)
    {
        constexpr int kRepaint = 7;   // UnityEngine.EventType
        const Object event = g_guiAvailable ? Event_current() : nullptr;
        if (!event || Event_type(event) != kRepaint)
            return;
        il2cpp::InitializeClass(g_gui);
        il2cpp::InitializeClass(g_guiStyle);

        const Object style = TextStyle();
        const Object white = Texture_white();
        const float scale = static_cast<float>(Screen_height()) / kScreenLines;
        Color previous;
        Gui_color(&previous);
        if (g_labels.size() < items.size())
            g_labels.resize(items.size());
        for (size_t i = 0; i < items.size(); ++i)
        {
            const DrawItem& item = items[i];
            const Rect area{ item.area.x * scale, item.area.y * scale, item.area.width * scale, item.area.height * scale };
            // The simple look has no outlines, their texts are readable without them. It cannot turn lines either.
            if (item.angle != 0 || (item.text.empty() && item.shape == Shape::Outline))
                continue;
            Gui_setColor(&item.color);
            if (item.text.empty())
            {
                Gui_drawTexture(&area, white);
                continue;
            }
            // Managed strings are only created when a text changes.
            Label& label = g_labels[i];
            if (!label.string.Get() || label.text != item.text)
            {
                label.text = item.text;
                label.string.Set(il2cpp::NewString(item.text.c_str()));
            }
            GuiStyle_setFontSize(style, std::max(8, static_cast<int>(static_cast<float>(item.size) * scale + 0.5f)));
            GuiStyle_setAlignment(style, static_cast<int>(item.align));
            Gui_label(&area, label.string.Get(), style);
        }
        Gui_setColor(&previous);
    }
}
