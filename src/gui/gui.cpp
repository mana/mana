/*
 *  The Mana Client
 *  Copyright (C) 2004-2009  The Mana World Development Team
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

#include "gui/gui.h"

#include "gui/focushandler.h"
#include "gui/palette.h"
#include "gui/sdlinput.h"
#include "gui/truetypefont.h"

#include "gui/widgets/textfield.h"
#include "gui/widgets/window.h"
#include "gui/widgets/windowcontainer.h"

#include "client.h"
#include "configuration.h"
#include "graphics.h"
#include "log.h"

#include "resources/resourcemanager.h"
#include "utils/filesystem.h"

#include <guichan/exception.hpp>

#include <algorithm>

#include <SDL_image.h>

// Guichan stuff
Gui *gui = nullptr;
SDLInput *guiInput = nullptr;

// Bolded font
gcn::Font *boldFont = nullptr;

// Mono font
gcn::Font *monoFont = nullptr;

bool Gui::debugDraw;

Gui::Gui(Graphics *graphics, std::vector<ThemeInfo> themes,
         const std::string &themePath)
    : mAvailableThemes(std::move(themes))
    , mCustomCursorScale(Client::getVideo().settings().scale())
{
    // Try to find the requested theme, using the first one as fallback
    auto themeIt = std::find_if(mAvailableThemes.begin(),
                                mAvailableThemes.end(),
                                [&themePath](const ThemeInfo &theme) {
                                    return theme.getPath() == themePath;
                                });

    setTheme(themeIt != mAvailableThemes.end() ? *themeIt : mAvailableThemes.front());

    Log::info("Initializing GUI...");
    // Set graphics
    setGraphics(graphics);

    // Set input
    guiInput = new SDLInput;
    setInput(guiInput);

    // Replace focus handler
    delete mFocusHandler;
    mFocusHandler = new FocusHandler;

    // Initialize top GUI widget
    auto *guiTop = new WindowContainer;
    guiTop->setFocusable(true);
    guiTop->setSize(graphics->getWidth(), graphics->getHeight());
    guiTop->setOpaque(false);
    Window::setWindowContainer(guiTop);
    setTop(guiTop);

    // Initialize the font scale before creating the fonts
    TrueTypeFont::updateFontScale(graphics->getScale());

    // Set global font
    try
    {
        mGuiFont = new TrueTypeFont(branding.font, config.fontSize);
        mInfoParticleFont = new TrueTypeFont(branding.font, config.fontSize,
                                             TTF_STYLE_BOLD);
    }
    catch (gcn::Exception e)
    {
        Log::critical(std::string("Unable to load '") + branding.font +
                      "': " + e.getMessage());
    }

    // Set bold font
    try
    {
        boldFont = new TrueTypeFont(branding.boldFont, config.fontSize);
    }
    catch (gcn::Exception e)
    {
        Log::critical(std::string("Unable to load '") + branding.boldFont +
                      "': " + e.getMessage());
    }

    // Set mono font
    try
    {
        monoFont = new TrueTypeFont(branding.monoFont, config.fontSize);
    }
    catch (gcn::Exception e)
    {
        Log::critical(std::string("Unable to load '") + branding.monoFont +
                      "': " + e.getMessage());
    }

    gcn::Widget::setGlobalFont(mGuiFont);
    addGlobalKeyListener(this);

    listen(Event::ConfigChannel);
}

Gui::~Gui()
{
    if (mDragSourceWidget)
        mDragSourceWidget->removeDeathListener(this);

    removeGlobalKeyListener(this);

    for (auto cursor : mSystemMouseCursors)
        SDL_FreeCursor(cursor);

    for (auto cursor : mCustomMouseCursors)
        SDL_FreeCursor(cursor);

    delete mGuiFont;
    delete boldFont;
    delete monoFont;
    delete mInfoParticleFont;
    delete getTop();

    delete guiInput;
}

void Gui::logic()
{
    // Hide mouse cursor after extended inactivity
    if (mMouseActivityTimer.passed())
        SDL_ShowCursor(SDL_DISABLE);

    Palette::advanceGradients();

    gcn::Gui::logic();

    while (!guiInput->isTextQueueEmpty())
    {
        TextInput textInput = guiInput->dequeueTextInput();
        handleTextInput(textInput);
    }
}

void Gui::draw()
{
    gcn::Gui::draw();

    if (!mActiveDrag)
        return;

    auto *graphics = static_cast<Graphics*>(mGraphics);
    if (!graphics)
        return;

    graphics->pushClipArea(gcn::Rectangle(0, 0,
                                          graphics->getWidth(),
                                          graphics->getHeight()));
    mActiveDrag->draw(graphics, mMouseX, mMouseY);
    graphics->popClipArea();
}

void Gui::event(Event::Channel channel, const Event &event)
{
    if (channel == Event::ConfigChannel)
    {
        if (event.getType() == Event::ConfigOptionChanged &&
            event.hasValue(&Config::customCursor))
        {
            setUseCustomCursor(config.customCursor);
        }
    }
}

bool Gui::videoResized(int width, int height)
{
    const float graphicsScale = static_cast<Graphics*>(mGraphics)->getScale();
    const float userScale = Client::getVideo().settings().scale();

    TrueTypeFont::updateFontScale(graphicsScale);

    if (!mSystemMouseCursors.empty() && mCustomCursorScale != userScale)
    {
        mCustomCursorScale = userScale;
        loadCustomCursors();
        updateCursor();
    }

    auto *top = static_cast<WindowContainer*>(getTop());

    int oldWidth = top->getWidth();
    int oldHeight = top->getHeight();
    if (oldWidth == width && oldHeight == height)
        return false;

    top->setSize(width, height);
    top->adjustAfterResize(oldWidth, oldHeight);
    return true;
}

void Gui::initCursors()
{
    loadCustomCursors();
    loadSystemCursors();
    setUseCustomCursor(config.customCursor);
}

void Gui::setUseCustomCursor(bool customCursor)
{
    if (mCustomCursor == customCursor)
        return;

    mCustomCursor = customCursor;
    updateCursor();
}

void Gui::setCursorType(Cursor cursor)
{
    if (mCursorType == cursor)
        return;

    mCursorType = cursor;
    updateCursor();
}

void Gui::setTheme(const ThemeInfo &theme)
{
    mTheme = std::make_unique<Theme>(theme);
}

void Gui::updateCursor()
{
    if (mCustomCursor && !mCustomMouseCursors.empty())
        SDL_SetCursor(mCustomMouseCursors[static_cast<int>(mCursorType)]);
    else if (!mSystemMouseCursors.empty())
        SDL_SetCursor(mSystemMouseCursors[static_cast<int>(mCursorType)]);
}

void Gui::keyPressed(gcn::KeyEvent &event)
{
    if (mActiveDrag && event.getKey().getValue() == Key::ESCAPE)
    {
        cancelActiveDrag();
        event.consume();
    }
}

void Gui::keyReleased(gcn::KeyEvent &/*event*/)
{
}

void Gui::handleMousePressed(const gcn::MouseInput &mouseInput)
{
    mMouseX = mouseInput.getX();
    mMouseY = mouseInput.getY();

    if (mActiveDrag && mouseInput.getButton() == gcn::MouseInput::RIGHT)
    {
        cancelActiveDrag();
        return;
    }

    gcn::Gui::handleMousePressed(mouseInput);
}

void Gui::handleMouseMoved(const gcn::MouseInput &mouseInput)
{
    mMouseX = mouseInput.getX();
    mMouseY = mouseInput.getY();

    gcn::Gui::handleMouseMoved(mouseInput);
    mMouseActivityTimer.set(15000);

    // Make sure the cursor is visible
    SDL_ShowCursor(SDL_ENABLE);
}

void Gui::handleMouseReleased(const gcn::MouseInput &mouseInput)
{
    if (mActiveDrag)
    {
        DragResult result = DragResult::Ignored;
        gcn::Widget *widget = getWidgetAt(mouseInput.getX(), mouseInput.getY());
        while (widget)
        {
            if (auto *dragTarget = dynamic_cast<DragTarget*>(widget))
            {
                if (dragTarget->handleDrop(*mActiveDrag,
                                            mouseInput.getX(),
                                            mouseInput.getY()))
                {
                    result = DragResult::Accepted;
                    break;
                }

                // A drop handler may have closed the source window.
                if (!mActiveDrag)
                    break;
            }

            widget = widget->getParent();
        }

        if (mActiveDrag)
            finishDrag(result);
    }

    gcn::Gui::handleMouseReleased(mouseInput);
}

void Gui::startDrag(Drag drag)
{
    if (mActiveDrag)
        return;

    mDragSourceWidget = dynamic_cast<gcn::Widget *>(drag.source);
    if (mDragSourceWidget)
        mDragSourceWidget->addDeathListener(this);

    mActiveDrag = std::move(drag);
}

bool Gui::cancelActiveDrag()
{
    if (!mActiveDrag)
        return false;

    finishDrag(DragResult::Canceled);
    return true;
}

void Gui::finishDrag(DragResult result)
{
    if (mDragSourceWidget)
        mDragSourceWidget->removeDeathListener(this);
    mDragSourceWidget = nullptr;

    Drag drag = std::move(*mActiveDrag);
    mActiveDrag.reset();

    if (drag.source)
        drag.source->dragFinished(drag, result);
}

void Gui::death(const gcn::Event &event)
{
    if (event.getSource() == mDragSourceWidget)
    {
        // The DragSource has already been destroyed. Don't call dragFinished.
        mDragSourceWidget = nullptr;
        mActiveDrag.reset();
    }
}

gcn::Widget *Gui::getDragTargetUnderMouse()
{
    if (!mActiveDrag)
        return nullptr;

    for (auto *widget = getWidgetAt(mMouseX, mMouseY); widget;
         widget = widget->getParent())
    {
        if (dynamic_cast<DragTarget *>(widget))
            return widget;
    }
    return nullptr;
}

void Gui::handleTextInput(const TextInput &textInput)
{
    if (auto focused = mFocusHandler->getFocused())
    {
        if (auto textField = dynamic_cast<TextField*>(focused))
        {
            textField->textInput(textInput);
        }
    }
}

static SDL_Surface *loadSurface(const std::string &path)
{
    if (SDL_RWops *file = FS::openRWops(path))
        return IMG_Load_RW(file, 1);
    return nullptr;
}

static void premultiplyAlpha(SDL_Surface *surface)
{
    for (int y = 0; y < surface->h; ++y)
    {
        auto *row = static_cast<Uint8*>(surface->pixels) + y * surface->pitch;
        for (int x = 0; x < surface->w; ++x, row += 4)
        {
            const Uint8 a = row[3];
            row[0] = row[0] * a / 255;
            row[1] = row[1] * a / 255;
            row[2] = row[2] * a / 255;
        }
    }
}

void Gui::loadCustomCursors()
{
    for (auto cursor : mCustomMouseCursors)
        SDL_FreeCursor(cursor);

    mCustomMouseCursors.clear();

    const std::string cursorPath = mTheme->resolvePath("mouse.png");
    SDL_Surface *mouseSurface = loadSurface(cursorPath);
    if (!mouseSurface)
    {
        Log::warn("Unable to load mouse cursor file ({}): {}",
                  cursorPath, SDL_GetError());
        return;
    }

    SDL_SetSurfaceBlendMode(mouseSurface, SDL_BLENDMODE_NONE);

    constexpr int cursorSize = 40;
    const int targetCursorSize = cursorSize * mCustomCursorScale;
    const int columns = mouseSurface->w / cursorSize;

    SDL_Surface *cursorSurface = SDL_CreateRGBSurfaceWithFormat(
                0, targetCursorSize, targetCursorSize, 32,
                SDL_PIXELFORMAT_RGBA32);

    // SDL's X11 backend uploads the surface to Xcursor verbatim, but Xcursor
    // expects premultiplied alpha (fixed in SDL 3.6.0). sdl2-compat exposes
    // the backing SDL3 version via SDL3_VERSION, allowing the workaround to
    // be limited to unfixed releases.
    bool premultiply =
        SDL_GetCurrentVideoDriver() &&
        SDL_strcmp(SDL_GetCurrentVideoDriver(), "x11") == 0;

    if (premultiply && SDL_getenv("SDL2_COMPAT"))
    {
        const char *sdl3Version = SDL_getenv("SDL3_VERSION");
        int major = 0, minor = 0, micro = 0;
        if (sdl3Version &&
            SDL_sscanf(sdl3Version, "%d.%d.%d", &major, &minor, &micro) == 3 &&
            SDL_VERSIONNUM(major, minor, micro) >= SDL_VERSIONNUM(3, 6, 0))
        {
            premultiply = false;
        }
    }

    for (int i = 0; i < static_cast<int>(Cursor::Count); ++i)
    {
        int x = i % columns * cursorSize;
        int y = i / columns * cursorSize;

        SDL_Rect srcrect = { x, y, cursorSize, cursorSize };
        SDL_Rect dstrect = { 0, 0, targetCursorSize, targetCursorSize };
        SDL_BlitScaled(mouseSurface, &srcrect, cursorSurface, &dstrect);

        if (premultiply)
            premultiplyAlpha(cursorSurface);

        SDL_Cursor *cursor = SDL_CreateColorCursor(cursorSurface,
                                                   15 * mCustomCursorScale,
                                                   17 * mCustomCursorScale);
        if (!cursor)
        {
            Log::warn("Unable to create cursor: {}", SDL_GetError());
        }

        mCustomMouseCursors.push_back(cursor);
    }

    SDL_FreeSurface(cursorSurface);
    SDL_FreeSurface(mouseSurface);
}

void Gui::loadSystemCursors()
{
    constexpr struct {
        Cursor cursor;
        SDL_SystemCursor systemCursor;
    } cursors[static_cast<int>(Cursor::Count)] = {
        { Cursor::Pointer,           SDL_SYSTEM_CURSOR_ARROW },
        { Cursor::ResizeAcross,      SDL_SYSTEM_CURSOR_SIZEWE },
        { Cursor::ResizeDown,        SDL_SYSTEM_CURSOR_SIZENS },
        { Cursor::ResizeDownLeft,    SDL_SYSTEM_CURSOR_SIZENESW },
        { Cursor::ResizeDownRight,   SDL_SYSTEM_CURSOR_SIZENWSE },
        { Cursor::Fight,             SDL_SYSTEM_CURSOR_HAND },
        { Cursor::PickUp,            SDL_SYSTEM_CURSOR_HAND },
        { Cursor::Talk,              SDL_SYSTEM_CURSOR_HAND },
        { Cursor::Action,            SDL_SYSTEM_CURSOR_HAND },
        { Cursor::Left,              SDL_SYSTEM_CURSOR_ARROW },
        { Cursor::Up,                SDL_SYSTEM_CURSOR_ARROW },
        { Cursor::Right,             SDL_SYSTEM_CURSOR_ARROW },
        { Cursor::Down,              SDL_SYSTEM_CURSOR_ARROW },
        { Cursor::Drag,              SDL_SYSTEM_CURSOR_SIZEALL },
        { Cursor::Hand,              SDL_SYSTEM_CURSOR_HAND },
    };

    for (auto cursor : cursors)
        mSystemMouseCursors.push_back(SDL_CreateSystemCursor(cursor.systemCursor));
}
