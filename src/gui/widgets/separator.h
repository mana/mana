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

#pragma once

#include <guichan/widget.hpp>

/**
 * A horizontal line separating groups of widgets. It is drawn with the
 * MenuSeparator theme skin, the same one used by menus.
 *
 * \ingroup GUI
 */
class Separator : public gcn::Widget
{
    public:
        /**
         * Constructor. The height is taken from the MenuSeparator skin.
         */
        Separator();

        void draw(gcn::Graphics *graphics) override;
};
