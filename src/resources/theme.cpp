/*
 *  Gui Skinning
 *  Copyright (C) 2008  The Legend of Mazzeroth Development Team
 *  Copyright (C) 2009  Aethyra Development Team
 *  Copyright (C) 2009  The Mana World Development Team
 *  Copyright (C) 2009-2026  The Mana Developers
 *
 *  This file is part of The Mana Client.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "resources/theme.h"

#include "configuration.h"
#include "log.h"

#include "resources/dye.h"
#include "resources/image.h"
#include "resources/imageset.h"
#include "resources/resourcemanager.h"

#include "utils/filesystem.h"

#include <guichan/font.hpp>
#include <guichan/widget.hpp>

#include <algorithm>

/**
 * Returns the directory in which the client looks for GUI themes, which at
 * the same time functions as a fallback directory when looking up files
 * relevant for the GUI theme. Determined on first use.
 */
static const std::string &getDefaultThemePath()
{
    static const std::string defaultThemePath =
        !branding.guiThemePath.empty() && FS::isDirectory(branding.guiThemePath)
            ? branding.guiThemePath
            : "graphics/gui/";

    return defaultThemePath;
}

static bool isThemePath(const std::string &theme)
{
    return FS::exists(getDefaultThemePath() + theme + "/theme.xml");
}


ThemeInfo::ThemeInfo(const std::string &path)
    : path(path)
{
    auto themeFile = getFullPath() + "/theme.xml";
    if (!FS::exists(themeFile))
        return;

    auto doc = std::make_unique<XML::Document>(themeFile);
    XML::Node rootNode = doc->rootNode();
    if (!rootNode || rootNode.name() != "theme")
        return;

    if (rootNode.attribute("name", name) && !name.empty())
        this->doc = std::move(doc);
    else
        Log::error("Theme '{}' has no name!", path);
}

std::string ThemeInfo::getFullPath() const
{
    return getDefaultThemePath() + path;
}


WidgetState::WidgetState(const gcn::Widget *widget)
    : width(widget->getWidth())
    , height(widget->getHeight())
{
    // x and y are not set based on the widget because the rendering usually
    // happens in local coordinates.

    if (!widget->isEnabled())
        flags |= STATE_DISABLED;
    if (widget->isFocused())
        flags |= STATE_FOCUSED;
}

WidgetState::WidgetState(const gcn::Rectangle &dim, uint8_t flags)
    : x(dim.x)
    , y(dim.y)
    , width(dim.width)
    , height(dim.height)
    , flags(flags)
{}


Skin::~Skin()
{
    // Raw Image* need explicit deletion
    for (auto &state : mStates)
        for (auto &part : state.parts)
            if (auto image = std::get_if<Image *>(&part.data))
                delete *image;
}

void Skin::addState(SkinState state)
{
    mStates.emplace_back(std::move(state));
}

void Skin::draw(Graphics *graphics, const WidgetState &state) const
{
    // Only draw the first matching state
    auto skinState = getState(state.flags);
    if (!skinState)
        return;

    for (const auto &part : skinState->parts)
    {
        std::visit([&](const auto &data) {
            using T = std::decay_t<decltype(data)>;

            if constexpr (std::is_same_v<T, ImageRect>)
            {
                graphics->drawImageRect(data,
                                        state.x + part.offsetX,
                                        state.y + part.offsetY,
                                        state.width,
                                        state.height);
            }
            else if constexpr (std::is_same_v<T, Image*>)
            {
                graphics->drawImage(data, state.x + part.offsetX, state.y + part.offsetY);
            }
            else if constexpr (std::is_same_v<T, ColoredRectangle>)
            {
                const auto color = graphics->getColor();
                // TODO: Take GUI alpha into account
                if (!data.useCurrentColor)
                    graphics->setColor(data.color);

                const gcn::Rectangle rect(state.x + part.offsetX,
                                          state.y + part.offsetY,
                                          state.width,
                                          state.height);

                if (data.filled)
                    graphics->fillRectangle(rect);
                else
                    graphics->drawRectangle(rect);

                graphics->setColor(color);
            }
        }, part.data);
    }
}

const SkinState *Skin::getState(uint8_t flags) const
{
    for (const auto &skinState : mStates)
        if (skinState.stateFlags == (skinState.setFlags & flags))
            return &skinState;

    return nullptr;
}

int Skin::getMinWidth() const
{
    int minWidth = 0;

    for (const auto &state : mStates)
    {
        for (const auto &part : state.parts)
        {
            if (auto imageRect = std::get_if<ImageRect>(&part.data))
                minWidth = std::max(minWidth, imageRect->minWidth());
            else if (auto img = std::get_if<Image *>(&part.data))
                minWidth = std::max(minWidth, (*img)->getWidth());
        }
    }

    return minWidth;
}

int Skin::getMinHeight() const
{
    int minHeight = 0;

    for (const auto &state : mStates)
    {
        for (const auto &part : state.parts)
        {
            if (auto imageRect = std::get_if<ImageRect>(&part.data))
                minHeight = std::max(minHeight, imageRect->minHeight());
            else if (auto img = std::get_if<Image *>(&part.data))
                minHeight = std::max(minHeight, (*img)->getHeight());
        }
    }

    return minHeight;
}

void Skin::updateAlpha(float alpha)
{
    for (auto &state : mStates)
    {
        for (auto &part : state.parts)
        {
            if (auto rect = std::get_if<ImageRect>(&part.data))
                rect->image->setAlpha(alpha);
            else if (auto img = std::get_if<Image *>(&part.data))
                (*img)->setAlpha(alpha);
        }
    }
}


Theme::Theme(const ThemeInfo &themeInfo)
    : mThemePath(themeInfo.getFullPath())
{
    listen(Event::ConfigChannel);
    readTheme(themeInfo);

    if (mPalettes.empty())
    {
        Log::error("Error, theme did not define any palettes: {}",
                  themeInfo.getPath());

        // Avoid crashing
        mPalettes.emplace_back(THEME_COLORS_END);
    }
}

Theme::~Theme()
{
    for (auto &[_, image] : mIcons)
        delete image;
}

std::string Theme::prepareThemePath()
{
    // Try theme from settings
    if (isThemePath(config.theme))
        return config.theme;

    // Try theme from branding
    if (isThemePath(branding.theme))
        return branding.theme;

    return std::string();
}

std::vector<ThemeInfo> Theme::getAvailableThemes()
{
    std::vector<ThemeInfo> themes;

    // Only include the default theme when it could actually be loaded, so
    // that a missing data set results in an empty list.
    if (ThemeInfo defaultTheme{std::string()}; defaultTheme.isValid())
        themes.push_back(std::move(defaultTheme));

    for (const auto &entry : FS::enumerateFiles(getDefaultThemePath()))
    {
        ThemeInfo theme{entry};
        if (theme.isValid())
            themes.push_back(std::move(theme));
    }

    std::sort(themes.begin(), themes.end(), [](const ThemeInfo &a, const ThemeInfo &b) {
        return a.getName() < b.getName();
    });

    return themes;
}

std::string Theme::resolvePath(const std::string &path) const
{
    // Need to strip off any dye info for the existence tests
    int pos = path.find('|');
    std::string file;
    if (pos > 0)
        file = path.substr(0, pos);
    else
        file = path;

    // Try the theme
    file = mThemePath + "/" + file;
    if (FS::exists(file))
        return mThemePath + "/" + path;

    // Backup
    return getDefaultThemePath() + "/" + path;
}

ResourceRef<Image> Theme::getImage(const std::string &path) const
{
    return ResourceManager::getInstance()->getImage(resolvePath(path));
}

ResourceRef<Image> Theme::getImageFromTheme(const std::string &path)
{
    return gui->getTheme()->getImage(path);
}

const gcn::Color &Theme::getThemeColor(int type)
{
    return gui->getTheme()->getColor(type);
}

gcn::Color Theme::getProgressColor(int type, float progress)
{
    SDL_Color color = {0, 0, 0, 255};

    if (const auto &dye = gui->getTheme()->mProgressColors[type])
        dye->getColor(progress, color);

    return gcn::Color(color.r, color.g, color.b);
}

const Palette &Theme::getPalette(size_t index) const
{
    return mPalettes.at(index < mPalettes.size() ? index : 0);
}

const gcn::Color &Theme::getColor(int type) const
{
    return getPalette(0).getColor(type);
}

std::optional<int> Theme::getColorIdForChar(char c)
{
    switch (c) {
        case '0': return BLACK;
        case '1': return RED;
        case '2': return GREEN;
        case '3': return BLUE;
        case '4': return ORANGE;
        case '5': return YELLOW;
        case '6': return PINK;
        case '7': return PURPLE;
        case '8': return GRAY;
        case '9': return BROWN;

        case 'H': return HIGHLIGHT;
        case 'C': return CHAT;
        case 'G': return GM;
        case 'g': return GLOBAL;
        case 'Y': return PLAYER;
        case 'W': return WHISPER;
        // case 'w': return WHISPER_TAB_OFFLINE;
        case 'I': return IS;
        case 'P': return PARTY;
        case 'U': return GUILD;
        case 'S': return SERVER;
        case 'L': return LOGGER;
        case '<': return HYPERLINK;
        // case 's': return SELFNICK;
        case 'o': return OLDCHAT;
        case 'a': return AWAYCHAT;
    }

    return {};
}

void Theme::drawSkin(Graphics *graphics, SkinType type, const WidgetState &state) const
{
    getSkin(type).draw(graphics, state);
}

void Theme::drawProgressBar(Graphics *graphics,
                            const gcn::Rectangle &area,
                            const gcn::Color &color,
                            float progress,
                            const std::string &text,
                            ProgressPalette progressType) const
{
    gcn::Font *oldFont = graphics->getFont();
    gcn::Color oldColor = graphics->getColor();

    WidgetState widgetState;
    widgetState.x = area.x;
    widgetState.y = area.y;
    widgetState.width = area.width;
    widgetState.height = area.height;

    auto &skin = getSkin(SkinType::ProgressBar);
    skin.draw(graphics, widgetState);

    // The bar
    if (progress > 0)
    {
        graphics->setColor(color);
        graphics->fillRectangle(gcn::Rectangle(area.x + 4,
                                               area.y + 4,
                                               (int) (progress * (area.width - 8)),
                                               area.height - 8));
    }

    // The label
    if (!text.empty())
    {
        if (auto skinState = skin.getState(widgetState.flags))
        {
            const TextFormat *textFormat = &skinState->textFormat;

            if (progressType < THEME_PROG_END && mProgressTextFormats[progressType])
                textFormat = &(*mProgressTextFormats[progressType]);

            auto font = textFormat->bold ? boldFont : gui->getFont();
            const int textX = area.x + area.width / 2;
            const int textY = area.y + (area.height - font->getHeight()) / 2;

            graphics->drawText(text,
                               textX,
                               textY,
                               gcn::Graphics::CENTER,
                               font,
                               *textFormat);
        }
    }

    graphics->setFont(oldFont);
    graphics->setColor(oldColor);
}

const Skin &Theme::getSkin(SkinType skinType) const
{
    static Skin emptySkin;
    const auto it = mSkins.find(skinType);
    return it != mSkins.end() ? it->second : emptySkin;
}

const Image *Theme::getIcon(const std::string &name) const
{
    auto it = mIcons.find(name);
    if (it == mIcons.end())
        return nullptr;

    return it->second;
}

void Theme::setMinimumOpacity(float minimumOpacity)
{
    if (minimumOpacity > 1.0f)
        return;

    mMinimumOpacity = minimumOpacity;
    updateAlpha();
}

void Theme::updateAlpha()
{
    const float alpha = std::max(config.guiAlpha, mMinimumOpacity);
    if (mAlpha == alpha)
        return;

    mAlpha = alpha;

    for (auto &[_, skin] : mSkins)
        skin.updateAlpha(mAlpha);
}

void Theme::event(Event::Channel channel, const Event &event)
{
    if (channel == Event::ConfigChannel &&
        event.getType() == Event::ConfigOptionChanged &&
        event.hasValue(&Config::guiAlpha))
    {
        updateAlpha();
    }
}

template<typename... Args>
static bool check(bool value, fmt::format_string<Args...> msg, Args &&...args)
{
    if (!value)
        Log::info(msg, std::forward<Args>(args)...);
    return !value;
}

bool Theme::readTheme(const ThemeInfo &themeInfo)
{
    if (!themeInfo.isValid())
        return false;

    Log::info("Loading {} theme from '{}'...",
              themeInfo.getName(),
              themeInfo.getPath());

    XML::Node rootNode = themeInfo.getDocument().rootNode();

    if (!rootNode || rootNode.name() != "theme")
        return false;

    for (auto childNode : rootNode.children())
    {
        if (childNode.name() == "skin")
            readSkinNode(childNode);
        else if (childNode.name() == "palette")
            readPaletteNode(childNode);
        else if (childNode.name() == "progressbar")
            readProgressBarNode(childNode);
        else if (childNode.name() == "icon")
            readIconNode(childNode);
        else
            Log::info("Theme: Unknown node '{}'!", childNode.name());
    }

    Log::info("Finished loading theme.");

    for (auto &[_, skin] : mSkins)
        skin.updateAlpha(mAlpha);

    return true;
}

static std::optional<SkinType> readSkinType(std::string_view type)
{
    if (type == "Window")               return SkinType::Window;
    if (type == "ToolWindow")           return SkinType::ToolWindow;
    if (type == "Popup")                return SkinType::Popup;
    if (type == "SpeechBubble")         return SkinType::SpeechBubble;
    if (type == "Desktop")              return SkinType::Desktop;
    if (type == "Button")               return SkinType::Button;
    if (type == "ButtonUp")             return SkinType::ButtonUp;
    if (type == "ButtonDown")           return SkinType::ButtonDown;
    if (type == "ButtonLeft")           return SkinType::ButtonLeft;
    if (type == "ButtonRight")          return SkinType::ButtonRight;
    if (type == "ButtonClose")          return SkinType::ButtonClose;
    if (type == "ButtonSticky")         return SkinType::ButtonSticky;
    if (type == "CheckBox")             return SkinType::CheckBox;
    if (type == "RadioButton")          return SkinType::RadioButton;
    if (type == "TextField")            return SkinType::TextField;
    if (type == "Tab")                  return SkinType::Tab;
    if (type == "ScrollArea")           return SkinType::ScrollArea;
    if (type == "ScrollAreaHBar")       return SkinType::ScrollAreaHBar;
    if (type == "ScrollAreaHMarker")    return SkinType::ScrollAreaHMarker;
    if (type == "ScrollAreaVBar")       return SkinType::ScrollAreaVBar;
    if (type == "ScrollAreaVMarker")    return SkinType::ScrollAreaVMarker;
    if (type == "DropDownFrame")        return SkinType::DropDownFrame;
    if (type == "DropDownButton")       return SkinType::DropDownButton;
    if (type == "MenuItem")             return SkinType::MenuItem;
    if (type == "MenuSeparator")        return SkinType::MenuSeparator;
    if (type == "ProgressBar")          return SkinType::ProgressBar;
    if (type == "Slider")               return SkinType::Slider;
    if (type == "SliderHandle")         return SkinType::SliderHandle;
    if (type == "ResizeGrip")           return SkinType::ResizeGrip;
    if (type == "ShortcutBox")          return SkinType::ShortcutBox;
    if (type == "EquipmentBox")         return SkinType::EquipmentBox;
    if (type == "ItemSlot")             return SkinType::ItemSlot;
    if (type == "EmoteSlot")            return SkinType::EmoteSlot;
    if (type == "HealthBar")            return SkinType::HealthBar;
    if (type == "HealthBarBackground")  return SkinType::HealthBarBackground;
    return {};
}

void Theme::readSkinNode(XML::Node node)
{
    const auto skinTypeStr = node.getProperty("type", std::string());
    const auto skinType = readSkinType(skinTypeStr);
    if (check(skinType.has_value(), "Theme: Unknown skin type '{}'", skinTypeStr))
        return;

    auto &skin = mSkins[*skinType];

    node.attribute("width", skin.width);
    node.attribute("height", skin.height);
    node.attribute("frameSize", skin.frameSize);
    node.attribute("padding", skin.padding);
    node.attribute("spacing", skin.spacing);
    node.attribute("titleBarHeight", skin.titleBarHeight);
    node.attribute("titleOffsetX", skin.titleOffsetX);
    node.attribute("titleOffsetY", skin.titleOffsetY);
    node.attribute("palette", skin.palette);
    node.attribute("showButtons", skin.showButtons);

    for (auto childNode : node.children())
        if (childNode.name() == "state")
            readSkinStateNode(childNode, skin);
}

static void readSkinStateRectNode(XML::Node node, SkinState &state)
{
    auto &part = state.parts.emplace_back();
    auto &rect = part.data.emplace<ColoredRectangle>();

    node.attribute("color", rect.color);
    node.attribute("alpha", rect.color.a);
    node.attribute("useCurrentColor", rect.useCurrentColor);
    node.attribute("fill", rect.filled);
}

static void readTextNode(XML::Node node, TextFormat &textFormat)
{
    node.attribute("bold", textFormat.bold);
    node.attribute("color", textFormat.color);
    node.attribute("outlineColor", textFormat.outlineColor);
    node.attribute("shadowColor", textFormat.shadowColor);
}

void Theme::readSkinStateNode(XML::Node node, Skin &skin) const
{
    SkinState state;

    auto readFlag = [&] (const char *name, int flag)
    {
        std::optional<bool> value;
        node.attribute(name, value);

        if (value.has_value())
        {
            state.setFlags |= flag;
            state.stateFlags |= *value ? flag : 0;
        }
    };

    readFlag("selected", STATE_SELECTED);
    readFlag("disabled", STATE_DISABLED);
    readFlag("hovered", STATE_HOVERED);
    readFlag("focused", STATE_FOCUSED);

    for (auto childNode : node.children())
    {
        if (childNode.name() == "img")
            readSkinStateImgNode(childNode, state);
        else if (childNode.name() == "rect")
            readSkinStateRectNode(childNode, state);
        else if (childNode.name() == "text")
            readTextNode(childNode, state.textFormat);
    }

    skin.addState(std::move(state));
}

template<>
inline bool fromString(const char *str, FillMode &value)
{
    if (strcmp(str, "repeat") == 0)
    {
        value = FillMode::Repeat;
        return true;
    }
    if (strcmp(str, "stretch") == 0)
    {
        value = FillMode::Stretch;
        return true;
    }
    return false;
}

void Theme::readSkinStateImgNode(XML::Node node, SkinState &state) const
{
    const std::string src = node.getProperty("src", std::string());
    if (check(!src.empty(), "Theme: 'img' element has empty 'src' attribute!"))
        return;

    auto image = getImage(src);
    if (check(image, "Theme: Failed to load image '{}'!", src))
        return;

    int left = 0;
    int right = 0;
    int top = 0;
    int bottom = 0;
    int x = 0;
    int y = 0;
    int width = image->getWidth();
    int height = image->getHeight();

    node.attribute("left", left);
    node.attribute("right", right);
    node.attribute("top", top);
    node.attribute("bottom", bottom);
    node.attribute("x", x);
    node.attribute("y", y);
    node.attribute("width", width);
    node.attribute("height", height);

    if (check(left >= 0 || right >= 0 || top >= 0 || bottom >= 0, "Theme: Invalid border value!"))
        return;
    if (check(x >= 0 || y >= 0, "Theme: Invalid position value!"))
        return;
    if (check(width >= 0 || height >= 0, "Theme: Invalid size value!"))
        return;
    if (check(x + width <= image->getWidth() || y + height <= image->getHeight(), "Theme: Image size out of bounds!"))
        return;

    auto &part = state.parts.emplace_back();

    node.attribute("offsetX", part.offsetX);
    node.attribute("offsetY", part.offsetY);

    bool useCurrentColor = false;
    node.attribute("useCurrentColor", useCurrentColor);

    auto subImage = image->getSubImage(x, y, width, height);
    subImage->setUseColor(useCurrentColor);

    if (left + right + top + bottom > 0)
    {
        auto &border = part.data.emplace<ImageRect>();
        border.left = left;
        border.right = right;
        border.top = top;
        border.bottom = bottom;
        border.image.reset(subImage);

        node.attribute("fill", border.fillMode);
    }
    else
    {
        part.data = subImage;
    }
}

template<>
inline bool fromString(const char *str, gcn::Color &value)
{
    if (strlen(str) < 7 || str[0] != '#')
    {
    error:
        Log::error("Error, invalid theme color palette: {}", str);
        value = gcn::Color(0, 0, 0);
        return false;
    }

    int v = 0;
    for (int i = 1; i < 7; ++i)
    {
        char c = str[i];
        int n;

        if ('0' <= c && c <= '9')
            n = c - '0';
        else if ('A' <= c && c <= 'F')
            n = c - 'A' + 10;
        else if ('a' <= c && c <= 'f')
            n = c - 'a' + 10;
        else
            goto error;

        v = (v << 4) | n;
    }

    value = gcn::Color(v);
    return true;
}

void Theme::readIconNode(XML::Node node)
{
    std::string name;
    std::string src;
    node.attribute("name", name);
    node.attribute("src", src);

    if (check(!name.empty(), "Theme: 'icon' element has empty 'name' attribute!"))
        return;
    if (check(!src.empty(), "Theme: 'icon' element has empty 'src' attribute!"))
        return;

    auto image = getImage(src);
    if (check(image, "Theme: Failed to load image '{}'!", src))
        return;

    int x = 0;
    int y = 0;
    int width = image->getWidth();
    int height = image->getHeight();

    node.attribute("x", x);
    node.attribute("y", y);
    node.attribute("width", width);
    node.attribute("height", height);

    if (check(x >= 0 || y >= 0, "Theme: Invalid position value!"))
        return;
    if (check(width >= 0 || height >= 0, "Theme: Invalid size value!"))
        return;
    if (check(x + width <= image->getWidth() || y + height <= image->getHeight(), "Theme: Image size out of bounds!"))
        return;

    mIcons[name] = image->getSubImage(x, y, width, height);
}

static int readColorId(const std::string &id)
{
    static constexpr const char *colors[Theme::THEME_COLORS_END] = {
        "TEXT",
        "TEXT_DIMMED",
        "BLACK",
        "RED",
        "GREEN",
        "BLUE",
        "ORANGE",
        "YELLOW",
        "PINK",
        "PURPLE",
        "GRAY",
        "BROWN",
        "CARET",
        "SHADOW",
        "OUTLINE",
        "PARTY_TAB",
        "WHISPER_TAB",
        "BACKGROUND",
        "HIGHLIGHT",
        "HIGHLIGHT_TEXT",
        "TAB_FLASH",
        "SHOP_WARNING",
        "ITEM_EQUIPPED",
        "CHAT",
        "OLDCHAT",
        "AWAYCHAT",
        "BUBBLE_TEXT",
        "GM",
        "GLOBAL",
        "PLAYER",
        "WHISPER",
        "IS",
        "PARTY",
        "GUILD",
        "SERVER",
        "LOGGER",
        "HYPERLINK",
        "UNKNOWN_ITEM",
        "GENERIC",
        "HEAD",
        "USABLE",
        "TORSO",
        "ONEHAND",
        "LEGS",
        "FEET",
        "TWOHAND",
        "SHIELD",
        "RING",
        "NECKLACE",
        "ARMS",
        "AMMO",
        "SERVER_VERSION_NOT_SUPPORTED"
    };

    if (id.empty())
        return -1;

    for (int i = 0; i < Theme::THEME_COLORS_END; i++)
        if (id == colors[i])
            return i;

    return -1;
}

static Palette::GradientType readGradientType(const std::string &grad)
{
    static constexpr const char *grads[] = {
        "STATIC",
        "PULSE",
        "SPECTRUM",
        "RAINBOW"
    };

    if (grad.empty())
        return Palette::STATIC;

    for (int i = 0; i < 4; i++)
        if (grad == grads[i])
            return static_cast<Palette::GradientType>(i);

    return Palette::STATIC;
}

static void readColorNode(XML::Node node, Palette &palette)
{
    const auto idStr = node.getProperty("id", std::string());
    const int id = readColorId(idStr);
    if (check(id >= 0, "Theme: 'color' element has unknown 'id' attribute: '{}'!", idStr))
        return;

    gcn::Color color;
    if (check(node.attribute("color", color), "Theme: 'color' element missing 'color' attribute!"))
        return;

    std::optional<gcn::Color> outlineColor;
    node.attribute("outlineColor", outlineColor);

    const auto grad = readGradientType(node.getProperty("effect", std::string()));
    palette.setColor(id, color, outlineColor, grad, 10);
}

void Theme::readPaletteNode(XML::Node node)
{
    int paletteId;
    if (node.attribute("id", paletteId) && static_cast<size_t>(paletteId) != mPalettes.size())
        Log::warn("Theme: Non-consecutive palette 'id' attribute with value {}!", paletteId);

    Palette &palette = mPalettes.emplace_back(THEME_COLORS_END);

    for (auto childNode : node.children())
    {
        if (childNode.name() == "color")
            readColorNode(childNode, palette);
        else
            Log::info("Theme: Unknown node '{}'!", childNode.name());
    }
}

static int readProgressId(const std::string &id)
{
    static constexpr const char *colors[Theme::THEME_PROG_END] = {
        "DEFAULT",
        "HP",
        "HP_SMALL",
        "MP",
        "NO_MP",
        "EXP",
        "INVY_SLOTS",
        "WEIGHT",
        "JOB"
    };

    if (id.empty())
        return -1;

    for (int i = 0; i < Theme::THEME_PROG_END; i++)
        if (id == colors[i])
            return i;

    return -1;
}

void Theme::readProgressBarNode(XML::Node node)
{
    const auto idStr = node.getProperty("id", std::string());
    const int id = readProgressId(idStr);
    if (check(id >= 0, "Theme: 'progress' element has unknown 'id' attribute: '{}'!", idStr))
        return;

    std::string color;
    if (node.attribute("color", color))
        mProgressColors[id] = std::make_unique<DyePalette>(color);

    for (auto childNode : node.children())
    {
        if (childNode.name() == "text")
            readTextNode(childNode, mProgressTextFormats[id].emplace());
        else
            Log::info("Theme: Unknown node '{}' in progressbar!", childNode.name());
    }
}
