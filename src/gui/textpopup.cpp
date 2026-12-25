/*
 *  The Mana World
 *  Copyright (C) 2008  The Legend of Mazzeroth Development Team
 *  Copyright (C) 2008-2009  The Mana World Development Team
 *  Copyright (C) 2009-2026  The Mana Developers
 *
 *  This file is part of The Mana World.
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
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#include "gui/textpopup.h"

#include "gui/gui.h"

#include "gui/widgets/label.h"

#include "graphics.h"

#include <guichan/font.hpp>
#include <guichan/widgets/label.hpp>

TextPopup::TextPopup():
    Popup("TextPopup")
{
    setMinWidth(0);
    setMinHeight(0);

    const int fontHeight = getFont()->getHeight();

    mText1 = new Label;
    mText1->setPosition(0, 0);

    mText2 = new Label;
    mText2->setPosition(0, fontHeight);

    mText3 = new Label;
    mText3->setPosition(0, fontHeight * 2);

    add(mText1);
    add(mText2);
    add(mText3);
    addMouseListener(this);
}

void TextPopup::show(int x, int y,
                     const std::string &str1,
                     const std::string &str2,
                     const std::string &str3)
{
    mText1->setCaption(str1);
    mText1->adjustSize();
    mText2->setCaption(str2);
    mText2->adjustSize();
    mText3->setCaption(str3);
    mText3->adjustSize();

    int width = std::max(mText1->getWidth(),
                         std::max(mText2->getWidth(), mText3->getWidth()));
    int height = mText1->getHeight();
    if (!str2.empty())
        height += mText2->getHeight();
    if (!str3.empty())
        height += mText3->getHeight();

    setContentSize(width, height);

    const int distance = 20;

    int posX = std::max(0, x - getWidth() / 2);
    int posY = y + distance;

    if (posX + getWidth() > graphics->getWidth())
        posX = graphics->getWidth() - getWidth();
    if (posY + getHeight() > graphics->getHeight())
        posY = y - getHeight() - distance;

    setPosition(posX, posY);
    setVisible(true);
    requestMoveToTop();
}

void TextPopup::mouseMoved(gcn::MouseEvent &event)
{
    Popup::mouseMoved(event);

    // When the mouse moved on top of the popup, hide it
    setVisible(false);
}
