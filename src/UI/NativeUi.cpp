#include "UI/NativeUi.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>

#include "Core/Log.h"
#include "Core/Math.h"
#include "Game/Game.h"

using il2cpp::Class;
using il2cpp::Field;
using il2cpp::Function;
using il2cpp::Handle;
using il2cpp::Object;

namespace
{
    constexpr int kScreenSpaceOverlay = 0;   // UnityEngine.RenderMode
    constexpr int kSortingOrder = 30000;
    constexpr int kSimple = 0, kSliced = 1;  // UnityEngine.UI.Image.Type
    constexpr int kNoWrap = 0;               // TMPro.TextWrappingModes

    // The font of the template spreads its letters by this amount, in hundredths of the text size.
    constexpr float kFontSpacing = 5;

    struct Vec4 { float x, y, z, w; };

    // The round sprites of the game are too small for sharp edges in 4K, so the track uses its own one.
    constexpr int kDiscSize = 64;
    constexpr float kDiscBorder = 31;   // leaves two pixels for the middle of the image
    constexpr float kTrackRadius = 11;

    // Where the options menu uses the sprites. The scales reproduce its corners at half the size of its 4K layout.
    struct ShapeSource
    {
        const char* path;
        int type;
        float pixelsPerUnit;
    };
    constexpr ShapeSource kShapes[] = {
        { nullptr, kSimple, 1 },
        { "Container/AudioTab/OptionRow-Music/OptionRowBG", kSliced, 2 },
        { "Container/HeaderButtons/AudioButton", kSliced, 2 },
        { nullptr, kSliced, 2 },
        { nullptr, kSliced, kDiscBorder / kTrackRadius },
        { "Container/AudioTab/OptionRow-Music/ImageMinus", kSimple, 1 },
        { "Container/AudioTab/OptionRow-Music/MusicSlider/Handle Slide Area/Handle", kSimple, 1 },
    };
    static_assert(std::size(kShapes) == static_cast<size_t>(Shape::Count));
    constexpr const char* kImageTemplate = "Container/AudioTab/OptionRow-Music/OptionRowBG";
    constexpr const char* kTextTemplate = "Container/AudioTab/OptionRow-Music/MusicText";

    struct Element
    {
        Handle component, gameObject, transform;
        DrawItem shown;
        bool visible = false;
    };

    Class g_gameObject, g_canvasClass, g_imageClass, g_textClass, g_clipClass, g_textureClass;
    il2cpp::StaticField g_optionsMenu, g_exitPanel;
    int g_yesButton = -1;

    Handle g_canvas, g_canvasObject, g_canvasTransform;
    Handle g_imageTemplate, g_textTemplate, g_sprites[std::size(kShapes)];
    std::vector<Element> g_images, g_texts;
    // All clipped texts of a frame share one area.
    Handle g_clip;
    Rect g_clipArea{};
    std::vector<Element> g_clippedTexts;
    int g_screenHeight = 0;
    bool g_canvasVisible = false;
    bool g_unavailable = true;

    Function<Object(Object)> Component_gameObject;
    Function<Object(Object)> Component_transform;
    Function<Object(Object, Object)> Component_find;
    Function<void(Object, Object)> GameObject_construct;
    Function<Object(Object, Object)> GameObject_addComponent;
    Function<void(Object, bool)> GameObject_setActive;
    Function<Object(Object, Object)> Object_instantiate;
    Function<Object(Object, Object)> Transform_find;
    Function<void(Object, Object, bool)> Transform_setParent;
    Function<void(Object, int)> Transform_setSiblingIndex;
    Function<void(Object, const Quat*)> Transform_setRotation;
    Function<void(Object, Vec2)> RectTransform_setAnchorMin;
    Function<void(Object, Vec2)> RectTransform_setAnchorMax;
    Function<void(Object, Vec2)> RectTransform_setPivot;
    Function<void(Object, Vec2)> RectTransform_setPosition;
    Function<void(Object, Vec2)> RectTransform_setSize;
    Function<void(Object, int)> Canvas_setRenderMode;
    Function<void(Object, int)> Canvas_setSortingOrder;
    Function<void(Object, float)> Canvas_setScaleFactor;
    Function<void(Object, int)> Object_setHideFlags;
    Function<void(Object, int, int, int, bool)> Texture_construct;
    Function<uint8_t*(Object, int)> Texture_writableData;
    Function<void(Object, bool)> Texture_apply;
    Function<Object(Object, const Rect*, Vec2, float, uint32_t, int, const Vec4*)> Sprite_create;
    Function<Object(Object)> Image_sprite;
    Function<void(Object, Object)> Image_setSprite;
    Function<void(Object, int)> Image_setType;
    Function<void(Object, float)> Image_setPixelsPerUnit;
    Function<void(Object, const Color*)> Graphic_setColor;
    Function<void(Object, Object)> Text_setText;
    Function<void(Object, float)> Text_setSize;
    Function<void(Object, const Color*)> Text_setColor;
    Function<void(Object, int)> Text_setAlignment;
    Function<void(Object, bool)> Text_setAutoSizing;
    Function<void(Object, int)> Text_setWrapping;
    Function<void(Object, const Vec4*)> Text_setMargin;
    Function<void(Object, float)> Text_setCharacterSpacing;

    Object FindComponent(Object component, Class type)
    {
        const Object found = game::IsAlive(component) ? Component_find(component, il2cpp::TypeObject(type)) : nullptr;
        return game::IsAlive(found) ? found : nullptr;
    }

    Object FindInMenu(Object menuTransform, const char* path, Class type)
    {
        const Object component = FindComponent(Transform_find(menuTransform, il2cpp::NewString(path)), type);
        if (!component)
            Log("Interface element not found: %s", path);
        return component;
    }

    // A white disc. Its quarters become the corners of a sliced image.
    Object CreateDisc()
    {
        constexpr int kFormatRgba32 = 4;             // UnityEngine.TextureFormat
        constexpr int kDontUnloadUnusedAsset = 32;   // UnityEngine.HideFlags
        constexpr int kFullRect = 0;                 // UnityEngine.SpriteMeshType
        constexpr float kRadius = kDiscSize / 2.0f;
        const Object texture = il2cpp::NewObject(g_textureClass);
        Texture_construct(texture, kDiscSize, kDiscSize, kFormatRgba32, true);
        uint8_t* pixel = Texture_writableData(texture, 0);
        if (!pixel)
            return nullptr;
        for (int y = 0; y < kDiscSize; ++y)
            for (int x = 0; x < kDiscSize; ++x)
            {
                const float distance = std::hypot(static_cast<float>(x) + 0.5f - kRadius, static_cast<float>(y) + 0.5f - kRadius);
                *pixel++ = 255;
                *pixel++ = 255;
                *pixel++ = 255;
                *pixel++ = static_cast<uint8_t>(std::clamp(kRadius - distance + 0.5f, 0.0f, 1.0f) * 255 + 0.5f);
            }
        Texture_apply(texture, true);
        constexpr Rect kArea{ 0, 0, kDiscSize, kDiscSize };
        constexpr Vec4 kBorder{ kDiscBorder, kDiscBorder, kDiscBorder, kDiscBorder };
        const Object sprite = Sprite_create(texture, &kArea, { 0.5f, 0.5f }, 100, 0, kFullRect, &kBorder);
        Object_setHideFlags(texture, kDontUnloadUnusedAsset);
        Object_setHideFlags(sprite, kDontUnloadUnusedAsset);
        return sprite;
    }

    bool FindTemplates(Object menu)
    {
        const Object transform = Component_transform(menu);
        g_imageTemplate.Set(FindInMenu(transform, kImageTemplate, g_imageClass));
        g_textTemplate.Set(FindInMenu(transform, kTextTemplate, g_textClass));
        bool ok = g_imageTemplate.Get() && g_textTemplate.Get();
        for (size_t i = 0; i < std::size(kShapes); ++i)
        {
            if (!kShapes[i].path)
                continue;
            const Object image = FindInMenu(transform, kShapes[i].path, g_imageClass);
            g_sprites[i].Set(image ? Image_sprite(image) : nullptr);
            ok &= g_sprites[i].Get() != nullptr;
        }

        const Object panel = il2cpp::ReadStatic(g_exitPanel);
        const Object button = game::IsAlive(panel) ? Field<Object>(panel, g_yesButton) : nullptr;
        const Object outline = FindComponent(button, g_imageClass);
        g_sprites[static_cast<size_t>(Shape::Outline)].Set(outline ? Image_sprite(outline) : nullptr);

        Handle& disc = g_sprites[static_cast<size_t>(Shape::Track)];
        if (!game::IsAlive(disc.Get()))
            disc.Set(CreateDisc());
        return ok && g_sprites[static_cast<size_t>(Shape::Outline)].Get() && disc.Get();
    }

    void ClearElements(std::vector<Element>& elements)
    {
        for (Element& element : elements)
        {
            element.component.Clear();
            element.gameObject.Clear();
            element.transform.Clear();
        }
        elements.clear();
    }

    // The canvas belongs to the scene and disappears together with it.
    bool CreateCanvas()
    {
        const Object menu = il2cpp::ReadStatic(g_optionsMenu);
        if (!game::IsAlive(menu))
            return false;
        ClearElements(g_images);
        ClearElements(g_texts);
        ClearElements(g_clippedTexts);
        g_clip.Clear();
        if (!FindTemplates(menu))
        {
            Log("The design of the game is not available. The panel uses a simple look.");
            g_unavailable = true;
            return false;
        }

        const Object object = il2cpp::NewObject(g_gameObject);
        GameObject_construct(object, il2cpp::NewString("PCBS2.PhotoStudio"));
        g_canvasObject.Set(object);
        const Object canvas = GameObject_addComponent(object, il2cpp::TypeObject(g_canvasClass));
        Canvas_setRenderMode(canvas, kScreenSpaceOverlay);
        Canvas_setSortingOrder(canvas, kSortingOrder);
        g_canvasTransform.Set(Component_transform(canvas));
        g_canvas.Set(canvas);
        g_canvasVisible = true;
        g_screenHeight = 0;
        return true;
    }

    void AnchorUpperLeft(Object transform)
    {
        constexpr Vec2 kUpperLeft{ 0, 1 };
        RectTransform_setAnchorMin(transform, kUpperLeft);
        RectTransform_setAnchorMax(transform, kUpperLeft);
        RectTransform_setPivot(transform, kUpperLeft);
    }

    // Images come first in the hierarchy, so all texts are in front of them.
    Element& AddElement(std::vector<Element>& elements, const Handle& source, const Handle& parent)
    {
        Element& element = elements.emplace_back();
        const Object component = Object_instantiate(source.Get(), parent.Get());
        const Object transform = Component_transform(component);
        element.component.Set(component);
        element.gameObject.Set(Component_gameObject(component));
        element.transform.Set(transform);
        element.visible = true;
        AnchorUpperLeft(transform);
        // An impossible size marks the element as never drawn.
        element.shown.size = -1;
        return element;
    }

    void Place(Element& element, const DrawItem& item)
    {
        if (!element.visible)
        {
            GameObject_setActive(element.gameObject.Get(), true);
            element.visible = true;
        }
        if (element.shown.size == -1 || element.shown.area != item.area)
        {
            RectTransform_setPosition(element.transform.Get(), { item.area.x, -item.area.y });
            RectTransform_setSize(element.transform.Get(), { item.area.width, item.area.height });
        }
        if (element.shown.angle != item.angle)
        {
            const Quat rotation = ToQuat({ 0, 0, -item.angle });
            Transform_setRotation(element.transform.Get(), &rotation);
        }
    }

    void ShowImage(Element& element, const DrawItem& item)
    {
        Place(element, item);
        const Object image = element.component.Get();
        const bool created = element.shown.size == -1;
        if (created || element.shown.shape != item.shape)
        {
            const size_t shape = static_cast<size_t>(item.shape);
            Image_setSprite(image, g_sprites[shape].Get());
            Image_setType(image, kShapes[shape].type);
            Image_setPixelsPerUnit(image, kShapes[shape].pixelsPerUnit);
        }
        if (created || element.shown.color != item.color)
            Graphic_setColor(image, &item.color);
        element.shown = item;
    }

    void ShowText(Element& element, const DrawItem& item)
    {
        Place(element, item);
        const Object text = element.component.Get();
        const bool created = element.shown.size == -1;
        if (created)
        {
            Text_setAutoSizing(text, false);
            Text_setWrapping(text, kNoWrap);
            // The template has uneven margins that would move the text out of the center.
            constexpr Vec4 kNoMargin{};
            Text_setMargin(text, &kNoMargin);
            Text_setCharacterSpacing(text, -kFontSpacing);
        }
        if (created || element.shown.size != item.size)
            Text_setSize(text, static_cast<float>(item.size));
        if (created || element.shown.align != item.align)
        {
            // TMPro.TextAlignmentOptions with vertical centering.
            constexpr int kLeft = 513, kCenter = 514, kRight = 516;
            Text_setAlignment(text, item.align == TextAlign::Left ? kLeft : item.align == TextAlign::Center ? kCenter : kRight);
        }
        if (created || element.shown.color != item.color)
            Text_setColor(text, &item.color);
        if (created || element.shown.text != item.text)
            Text_setText(text, il2cpp::NewString(item.text.c_str()));
        element.shown = item;
    }

    void ShowClippedText(size_t index, DrawItem item)
    {
        if (!g_clip.Get())
        {
            const Object object = il2cpp::NewObject(g_gameObject);
            GameObject_construct(object, il2cpp::NewString("PCBS2.PhotoStudio.Clip"));
            // The transform of the object is replaced together with this call.
            const Object transform = Component_transform(GameObject_addComponent(object, il2cpp::TypeObject(g_clipClass)));
            Transform_setParent(transform, g_canvasTransform.Get(), false);
            AnchorUpperLeft(transform);
            g_clip.Set(transform);
            g_clipArea = {};
        }
        if (g_clipArea != item.clip)
        {
            RectTransform_setPosition(g_clip.Get(), { item.clip.x, -item.clip.y });
            RectTransform_setSize(g_clip.Get(), { item.clip.width, item.clip.height });
            g_clipArea = item.clip;
        }
        item.area.x -= item.clip.x;
        item.area.y -= item.clip.y;
        ShowText(index < g_clippedTexts.size() ? g_clippedTexts[index] : AddElement(g_clippedTexts, g_textTemplate, g_clip), item);
    }

    void HideFrom(std::vector<Element>& elements, size_t first)
    {
        for (size_t i = first; i < elements.size(); ++i)
            if (elements[i].visible)
            {
                GameObject_setActive(elements[i].gameObject.Get(), false);
                elements[i].visible = false;
            }
    }
}

namespace game
{
    bool ResolveNativeUi()
    {
        const Class component = il2cpp::FindClass("UnityEngine", "Component");
        const Class unityObject = il2cpp::FindClass("UnityEngine", "Object");
        const Class transform = il2cpp::FindClass("UnityEngine", "Transform");
        const Class rectTransform = il2cpp::FindClass("UnityEngine", "RectTransform");
        const Class graphic = il2cpp::FindClass("UnityEngine.UI", "Graphic");
        const Class commonUi = il2cpp::FindClass("", "CommonUI");
        const Class exitPanel = il2cpp::FindClass("", "ExitPanel");
        g_gameObject = il2cpp::FindClass("UnityEngine", "GameObject");
        g_canvasClass = il2cpp::FindClass("UnityEngine", "Canvas");
        g_imageClass = il2cpp::FindClass("UnityEngine.UI", "Image");
        g_textClass = il2cpp::FindClass("TMPro", "TMP_Text");
        g_clipClass = il2cpp::FindClass("UnityEngine.UI", "RectMask2D");
        g_textureClass = il2cpp::FindClass("UnityEngine", "Texture2D");
        const Class sprite = il2cpp::FindClass("UnityEngine", "Sprite");
        g_yesButton = il2cpp::FieldOffset(exitPanel, "yesButton");

        bool ok = g_yesButton >= 0 && g_clipClass;
        ok &= il2cpp::FindStaticField(g_optionsMenu, commonUi, "optionsMenu");
        ok &= il2cpp::FindStaticField(g_exitPanel, commonUi, "exitPanel");
        ok &= Component_gameObject.Bind(component, "get_gameObject", "");
        ok &= Component_transform.Bind(component, "get_transform", "");
        ok &= Component_find.Bind(component, "GetComponent", "System.Type");
        ok &= GameObject_construct.Bind(g_gameObject, ".ctor", "System.String");
        ok &= GameObject_addComponent.Bind(g_gameObject, "AddComponent", "System.Type");
        ok &= GameObject_setActive.Bind(g_gameObject, "SetActive", "System.Boolean");
        ok &= Object_instantiate.Bind(unityObject, "Instantiate", "UnityEngine.Object,UnityEngine.Transform");
        ok &= Transform_find.Bind(transform, "Find", "System.String");
        ok &= Transform_setRotation.Bind(transform, "set_localRotation", "UnityEngine.Quaternion");
        ok &= Transform_setParent.Bind(transform, "SetParent", "UnityEngine.Transform,System.Boolean");
        ok &= Transform_setSiblingIndex.Bind(transform, "SetSiblingIndex", "System.Int32");
        ok &= RectTransform_setAnchorMin.Bind(rectTransform, "set_anchorMin", "UnityEngine.Vector2");
        ok &= RectTransform_setAnchorMax.Bind(rectTransform, "set_anchorMax", "UnityEngine.Vector2");
        ok &= RectTransform_setPivot.Bind(rectTransform, "set_pivot", "UnityEngine.Vector2");
        ok &= RectTransform_setPosition.Bind(rectTransform, "set_anchoredPosition", "UnityEngine.Vector2");
        ok &= RectTransform_setSize.Bind(rectTransform, "set_sizeDelta", "UnityEngine.Vector2");
        ok &= Canvas_setRenderMode.Bind(g_canvasClass, "set_renderMode", "UnityEngine.RenderMode");
        ok &= Canvas_setSortingOrder.Bind(g_canvasClass, "set_sortingOrder", "System.Int32");
        ok &= Canvas_setScaleFactor.Bind(g_canvasClass, "set_scaleFactor", "System.Single");
        ok &= Object_setHideFlags.Bind(unityObject, "set_hideFlags", "UnityEngine.HideFlags");
        ok &= Texture_construct.Bind(g_textureClass, ".ctor", "System.Int32,System.Int32,UnityEngine.TextureFormat,System.Boolean");
        ok &= Texture_writableData.Bind(g_textureClass, "GetWritableImageData", "System.Int32");
        ok &= Texture_apply.Bind(g_textureClass, "Apply", "System.Boolean");
        ok &= Sprite_create.Bind(sprite, "Create", "UnityEngine.Texture2D,UnityEngine.Rect,UnityEngine.Vector2,System.Single,System.UInt32,"
            "UnityEngine.SpriteMeshType,UnityEngine.Vector4");
        ok &= Image_sprite.Bind(g_imageClass, "get_sprite", "");
        ok &= Image_setSprite.Bind(g_imageClass, "set_sprite", "UnityEngine.Sprite");
        ok &= Image_setType.Bind(g_imageClass, "set_type", "UnityEngine.UI.Image.Type");
        ok &= Image_setPixelsPerUnit.Bind(g_imageClass, "set_pixelsPerUnitMultiplier", "System.Single");
        ok &= Graphic_setColor.Bind(graphic, "set_color", "UnityEngine.Color");
        ok &= Text_setText.Bind(g_textClass, "set_text", "System.String");
        ok &= Text_setSize.Bind(g_textClass, "set_fontSize", "System.Single");
        ok &= Text_setColor.Bind(g_textClass, "set_color", "UnityEngine.Color");
        ok &= Text_setAlignment.Bind(g_textClass, "set_alignment", "TMPro.TextAlignmentOptions");
        ok &= Text_setAutoSizing.Bind(g_textClass, "set_enableAutoSizing", "System.Boolean");
        ok &= Text_setWrapping.Bind(g_textClass, "set_textWrappingMode", "TMPro.TextWrappingModes");
        ok &= Text_setMargin.Bind(g_textClass, "set_margin", "UnityEngine.Vector4");
        ok &= Text_setCharacterSpacing.Bind(g_textClass, "set_characterSpacing", "System.Single");
        g_unavailable = !ok;
        return ok;
    }

    bool RenderNativeUi(const std::vector<DrawItem>& items)
    {
        if (g_unavailable)
            return false;
        const bool alive = IsAlive(g_canvas.Get());
        if (items.empty())
        {
            if (alive && g_canvasVisible)
                GameObject_setActive(g_canvasObject.Get(), false);
            g_canvasVisible = false;
            return true;
        }
        if (!alive && !CreateCanvas())
            return false;
        if (!g_canvasVisible)
        {
            GameObject_setActive(g_canvasObject.Get(), true);
            g_canvasVisible = true;
        }
        if (const int height = ReadScreenSize().height; height != g_screenHeight)
        {
            g_screenHeight = height;
            Canvas_setScaleFactor(g_canvas.Get(), static_cast<float>(height) / kScreenLines);
        }

        size_t images = 0, texts = 0, clippedTexts = 0;
        for (const DrawItem& item : items)
        {
            if (item.clip.width > 0)
            {
                ShowClippedText(clippedTexts++, item);
                continue;
            }
            if (!item.text.empty())
            {
                ShowText(texts < g_texts.size() ? g_texts[texts] : AddElement(g_texts, g_textTemplate, g_canvasTransform), item);
                ++texts;
                continue;
            }
            if (images == g_images.size())
                Transform_setSiblingIndex(AddElement(g_images, g_imageTemplate, g_canvasTransform).transform.Get(), static_cast<int>(images));
            ShowImage(g_images[images++], item);
        }
        HideFrom(g_images, images);
        HideFrom(g_texts, texts);
        HideFrom(g_clippedTexts, clippedTexts);
        return true;
    }
}
