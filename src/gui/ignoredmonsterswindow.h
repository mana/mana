/*
 *  The Mana Client
 *  Copyright (C) 2026  The Mana Developers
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

#include "eventlistener.h"

#include "gui/widgets/window.h"

#include <guichan/actionlistener.hpp>
#include <guichan/selectionlistener.hpp>

#include <memory>
#include <string>

class DropDown;
class IgnoredLookModel;
class IgnoredMonstersModel;
class ListBox;

/**
 * Sets whether to ignore all monsters with the given name.
 */
void setMonsterNameIgnored(const std::string &name, bool ignored);

/**
 * Lists the names of the monsters that are ignored. Names are added using the
 * context menu of a monster.
 *
 * \ingroup Interface
 */
class IgnoredMonstersWindow : public Window, public gcn::ActionListener,
                              public gcn::SelectionListener,
                              public EventListener
{
    public:
        IgnoredMonstersWindow();
        ~IgnoredMonstersWindow() override;

        void action(const gcn::ActionEvent &event) override;

        void valueChanged(const gcn::SelectionEvent &event) override;

        void event(Event::Channel channel, const Event &event) override;

    private:
        std::unique_ptr<IgnoredMonstersModel> mModel;
        std::unique_ptr<IgnoredLookModel> mLookModel;
        DropDown *mLookDropDown;
        ListBox *mListBox;
        std::string mSelectedName;  /**< The name selected in the list */
};

extern IgnoredMonstersWindow *ignoredMonstersWindow;
