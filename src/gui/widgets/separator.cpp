/*
 *  The Mana Client
 *  Copyright (C) 2008-2009  The Mana World Development Team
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

#include "gui/widgets/separator.h"

#include "graphics.h"
#include "gui/gui.h"

#include "resources/theme.h"

#include <algorithm>

Separator::Separator()
{
    const Skin &skin = gui->getTheme()->getSkin(SkinType::MenuSeparator);
    setHeight(std::max(skin.height, 1) + skin.padding * 2);
}

void Separator::draw(gcn::Graphics *graphics)
{
    auto g = static_cast<Graphics *>(graphics);
    const Skin &skin = gui->getTheme()->getSkin(SkinType::MenuSeparator);

    WidgetState state(this);
    state.y += skin.padding;
    state.height -= skin.padding * 2;
    skin.draw(g, state);
}
