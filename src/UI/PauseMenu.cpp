#include "UI/PauseMenu.h"

#include "Core/Files.h"
#include "Core/Log.h"
#include "Core/Math.h"
#include "Game/Game.h"
#include "UI/Texts.h"

using il2cpp::Class;
using il2cpp::Field;
using il2cpp::Function;
using il2cpp::Object;

namespace
{
    constexpr int kResumeButton = 0;
    constexpr int kSettingsButton = 3;

    // Space for the buttons that keeps a clear distance to the lower edge and enough room for the save buttons.
    constexpr float kMenuHeight = 1590;
    constexpr float kButtonSpacing = 21;

    struct
    {
        int buttons, canvasGroups;
        int title, subtitle, canvasGroup;
    } g_field;

    il2cpp::StaticField g_menu;
    il2cpp::Handle g_entry;
    const char* g_entryTitle = nullptr;
    bool g_bannerAvailable = false;
    Class g_image, g_texture;

    Function<Object(Object)> Component_gameObject;
    Function<Object(Object)> Component_transform;
    Function<bool(Object)> GameObject_activeInHierarchy;
    Function<Object(Object)> Transform_parent;
    Function<Object(Object, Object)> Object_instantiate;
    Function<int(Object)> Transform_siblingIndex;
    Function<void(Object, int)> Transform_setSiblingIndex;
    Function<float(Object)> CanvasGroup_alpha;
    Function<void(Object, float)> CanvasGroup_setAlpha;
    Function<void(Object, Object)> Text_setText;
    Function<void(Object)> InGameMenu_close;
    Function<Vec2(Object)> RectTransform_size;
    Function<void(Object, Vec2)> RectTransform_setSize;
    Function<Object(Object, Object)> Transform_find;
    Function<Object(Object, Object)> Component_find;
    Function<void(Object, int, int, int, bool)> Texture_construct;
    Function<bool(Object, Object)> ImageConversion_load;
    Function<Object(Object, const Rect*, Vec2, float)> Sprite_create;
    Function<void(Object, Object)> Image_setSprite;

    Object Element(Object menu, int arrayOffset, int index)
    {
        const Object array = Field<Object>(menu, arrayOffset);
        return array && index < il2cpp::ArrayLength(array) ? il2cpp::ArrayData<Object>(array)[index] : nullptr;
    }

    void SetText(Object button, int offset, const char* text)
    {
        const Object label = Field<Object>(button, offset);
        if (game::IsAlive(label))
            Text_setText(label, il2cpp::NewString(Translate(text)));
    }

    void SetEntryTexts()
    {
        g_entryTitle = Translate("Photo Studio");
        SetText(g_entry.Get(), g_field.title, "Photo Studio");
        SetText(g_entry.Get(), g_field.subtitle, "Free camera and photos up to 8K");
    }

    // Lowers all buttons so that one more fits.
    void FitButtons(Object menu)
    {
        const Object buttons = Field<Object>(menu, g_field.buttons);
        const int count = il2cpp::ArrayLength(buttons);
        int gaps = 0;
        for (int i = 0; i < count; ++i)
        {
            const Object button = il2cpp::ArrayData<Object>(buttons)[i];
            gaps += game::IsAlive(button) && GameObject_activeInHierarchy(Component_gameObject(button));
        }
        const float height = (kMenuHeight - kButtonSpacing * static_cast<float>(gaps)) / static_cast<float>(gaps + 1);
        for (int i = 0; i <= count; ++i)
        {
            const Object button = i < count ? il2cpp::ArrayData<Object>(buttons)[i] : g_entry.Get();
            if (!game::IsAlive(button))
                continue;
            const Object transform = Component_transform(button);
            const Vec2 size = RectTransform_size(transform);
            if (size.y > height)
                RectTransform_setSize(transform, { size.x, height });
        }
    }

    void SetBanner()
    {
        const Object background = Transform_find(Component_transform(g_entry.Get()), il2cpp::NewString("BGImage"));
        const Object image = game::IsAlive(background) ? Component_find(background, il2cpp::TypeObject(g_image)) : nullptr;
        const std::string_view file = EmbeddedFile(L"BANNER");
        if (!game::IsAlive(image) || file.empty())
            return;

        constexpr int kWidth = 1060, kHeight = 246;   // size of Banner.png
        constexpr int kFormatRgba32 = 4;              // UnityEngine.TextureFormat
        const Object texture = il2cpp::NewObject(g_texture);
        Texture_construct(texture, kWidth, kHeight, kFormatRgba32, false);
        if (!ImageConversion_load(texture, il2cpp::NewByteArray(file)))
            return;
        constexpr Rect kArea{ 0, 0, kWidth, kHeight };
        Image_setSprite(image, Sprite_create(texture, &kArea, { 0.5f, 0.5f }, 100));
    }

    void CreateEntry(Object menu)
    {
        const Object settings = Element(menu, g_field.buttons, kSettingsButton);
        if (!game::IsAlive(settings))
            return;
        const Object list = Transform_parent(Component_transform(settings));

        // The copy keeps the look and hover effects. Its click handlers are not copied, because the game adds them at run time.
        const Object entry = Object_instantiate(settings, list);
        g_entry.Set(entry);
        SetEntryTexts();

        // The menu arranges its entries from the top, so only the settings and exit buttons move.
        Transform_setSiblingIndex(Component_transform(entry), Transform_siblingIndex(Component_transform(settings)));
        FitButtons(menu);
        if (g_bannerAvailable)
            SetBanner();
    }

    Object Menu()
    {
        const Object menu = il2cpp::ReadStatic(g_menu);
        return game::IsAlive(menu) ? menu : nullptr;
    }
}

namespace game
{
    bool ResolvePauseMenu()
    {
        const Class component = il2cpp::FindClass("UnityEngine", "Component");
        const Class gameObject = il2cpp::FindClass("UnityEngine", "GameObject");
        const Class transform = il2cpp::FindClass("UnityEngine", "Transform");
        const Class unityObject = il2cpp::FindClass("UnityEngine", "Object");
        const Class canvasGroup = il2cpp::FindClass("UnityEngine", "CanvasGroup");
        const Class text = il2cpp::FindClass("TMPro", "TMP_Text");
        const Class commonUi = il2cpp::FindClass("", "CommonUI");
        const Class menu = il2cpp::FindClass("", "InGameMenu");
        const Class button = il2cpp::FindClass("", "IndividualMenuButton");
        const Class rectTransform = il2cpp::FindClass("UnityEngine", "RectTransform");
        const Class conversion = il2cpp::FindClass("UnityEngine", "ImageConversion");
        const Class sprite = il2cpp::FindClass("UnityEngine", "Sprite");
        g_image = il2cpp::FindClass("UnityEngine.UI", "Image");
        g_texture = il2cpp::FindClass("UnityEngine", "Texture2D");

        bool ok = il2cpp::FindStaticField(g_menu, commonUi, "inGameMenu");
        ok &= il2cpp::FindField(g_field.buttons, menu, "newButtons");
        ok &= il2cpp::FindField(g_field.canvasGroups, menu, "buttonCanvasGroups");
        ok &= il2cpp::FindField(g_field.title, button, "headerTmp");
        ok &= il2cpp::FindField(g_field.subtitle, button, "secondaryTmp");
        ok &= il2cpp::FindField(g_field.canvasGroup, button, "canvasGroup");

        ok &= Component_gameObject.Bind(component, "get_gameObject", "");
        ok &= Component_transform.Bind(component, "get_transform", "");
        ok &= GameObject_activeInHierarchy.Bind(gameObject, "get_activeInHierarchy", "");
        ok &= Transform_parent.Bind(transform, "get_parent", "");
        ok &= Object_instantiate.Bind(unityObject, "Instantiate", "UnityEngine.Object,UnityEngine.Transform");
        ok &= Transform_siblingIndex.Bind(transform, "GetSiblingIndex", "");
        ok &= Transform_setSiblingIndex.Bind(transform, "SetSiblingIndex", "System.Int32");
        ok &= CanvasGroup_alpha.Bind(canvasGroup, "get_alpha", "");
        ok &= CanvasGroup_setAlpha.Bind(canvasGroup, "set_alpha", "System.Single");
        ok &= Text_setText.Bind(text, "set_text", "System.String");
        ok &= InGameMenu_close.Bind(menu, "CloseIngameMenu", "");
        ok &= RectTransform_size.Bind(rectTransform, "get_sizeDelta", "");
        ok &= RectTransform_setSize.Bind(rectTransform, "set_sizeDelta", "UnityEngine.Vector2");

        // Without its own picture, the entry keeps the one of the settings.
        g_bannerAvailable = Transform_find.Bind(transform, "Find", "System.String");
        g_bannerAvailable &= Component_find.Bind(component, "GetComponent", "System.Type");
        g_bannerAvailable &= Texture_construct.Bind(g_texture, ".ctor", "System.Int32,System.Int32,UnityEngine.TextureFormat,System.Boolean");
        g_bannerAvailable &= ImageConversion_load.Bind(conversion, "LoadImage", "UnityEngine.Texture2D,System.Byte[]");
        g_bannerAvailable &= Sprite_create.Bind(sprite, "Create", "UnityEngine.Texture2D,UnityEngine.Rect,UnityEngine.Vector2,System.Single");
        g_bannerAvailable &= Image_setSprite.Bind(g_image, "set_sprite", "UnityEngine.Sprite");
        if (ok && !g_bannerAvailable)
            Log("The picture of the pause menu entry is not available in this game version.");
        return ok;
    }

    void UpdatePauseMenu()
    {
        const Object menu = Menu();
        if (!menu || !GameObject_activeInHierarchy(Component_gameObject(menu)))
            return;
        // The language can change in the options while the menu is open.
        SelectLanguage(LanguageCode());
        if (!IsAlive(g_entry.Get()))
        {
            g_entry.Clear();
            if (!InMainMenu())
                CreateEntry(menu);
            return;
        }

        if (Translate("Photo Studio") != g_entryTitle)
            SetEntryTexts();

        // The game dims its own buttons while a submenu is open.
        const Object source = Element(menu, g_field.canvasGroups, kResumeButton);
        const Object target = Field<Object>(g_entry.Get(), g_field.canvasGroup);
        if (IsAlive(source) && IsAlive(target))
            CanvasGroup_setAlpha(target, CanvasGroup_alpha(source));
    }

    bool IsPauseMenuEntry(Object button) { return button && button == g_entry.Get(); }

    void ClosePauseMenu()
    {
        if (const Object menu = Menu())
            InGameMenu_close(menu);
    }
}
