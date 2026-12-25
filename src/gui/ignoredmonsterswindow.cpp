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

#include "gui/ignoredmonsterswindow.h"

#include "configuration.h"

#include "gui/setup.h"

#include "gui/widgets/button.h"
#include "gui/widgets/dropdown.h"
#include "gui/widgets/label.h"
#include "gui/widgets/layout.h"
#include "gui/widgets/listbox.h"
#include "gui/widgets/scrollarea.h"

#include "utils/gettext.h"

#include <guichan/listmodel.hpp>

#include <iterator>

class IgnoredMonstersModel : public gcn::ListModel
{
public:
    int getNumberOfElements() override
    {
        return config.ignoredMonsters.size();
    }

    std::string getElementAt(int i) override
    {
        if (i < 0 || i >= getNumberOfElements())
            return std::string();
        return *std::next(config.ignoredMonsters.begin(), i);
    }
};

class IgnoredLookModel : public gcn::ListModel
{
public:
    int getNumberOfElements() override
    {
        return 3;
    }

    std::string getElementAt(int i) override
    {
        switch (static_cast<SpriteLook>(i))
        {
            case SpriteLook::Normal:        return _("Normal");
            case SpriteLook::SeeThrough:    return _("Gray and see-through");
            case SpriteLook::Dithered:      return _("Gray and dithered");
        }
        return std::string();
    }
};

void setMonsterNameIgnored(const std::string &name, bool ignored)
{
    auto names = config.ignoredMonsters;
    if (ignored)
        names.insert(name);
    else
        names.erase(name);

    setConfigValue(&Config::ignoredMonsters, names);
}

IgnoredMonstersWindow::IgnoredMonstersWindow()
    : Window(_("Ignored Monsters"))
    , mModel(std::make_unique<IgnoredMonstersModel>())
    , mLookModel(std::make_unique<IgnoredLookModel>())
    , mLookDropDown(new DropDown(mLookModel.get()))
    , mListBox(new ListBox(mModel.get()))
{
    setWindowName("IgnoredMonsters");
    setupWindow->registerWindowForReset(this);
    setResizable(true);
    setCloseButton(true);
    setSaveVisible(true);

    setDefaultSize(260, 240, WindowAlignment::Center);
    setMinWidth(230);
    setMinHeight(150);

    mListBox->addSelectionListener(this);
    mLookDropDown->setSelected(static_cast<int>(config.ignoredMonstersLook));
    mLookDropDown->setActionEventId("look");
    mLookDropDown->addActionListener(this);

    auto scrollArea = new ScrollArea(mListBox);
    scrollArea->setHorizontalScrollPolicy(gcn::ScrollArea::SHOW_NEVER);

    // The drop down goes on top so that it has space to open
    auto topRow = getPlacer(0, 0);
    topRow(0, 0, new Label(_("Show as:")));
    topRow(1, 0, mLookDropDown).setPadding(2);
    topRow.getCell().setColWidth(1, Layout::AUTO_SET);

    place(0, 1, scrollArea).setPadding(2);
    place(0, 2, new Button(_("Stop ignoring"), "remove", this))
        .setHAlign(LayoutCell::LEFT);

    getLayout().setRowHeight(0, 0); // Don't stretch the top row
    getLayout().setRowHeight(1, Layout::AUTO_SET);
    getLayout().setColWidth(0, Layout::AUTO_SET);

    listen(Event::ConfigChannel);

    loadWindowState();
}

IgnoredMonstersWindow::~IgnoredMonstersWindow() = default;

void IgnoredMonstersWindow::action(const gcn::ActionEvent &event)
{
    if (event.getId() == "look")
    {
        setConfigValue(&Config::ignoredMonstersLook,
                       static_cast<SpriteLook>(mLookDropDown->getSelected()));
    }
    else if (event.getId() == "remove" && !mSelectedName.empty())
    {
        setMonsterNameIgnored(mSelectedName, false);
    }
}

void IgnoredMonstersWindow::valueChanged(const gcn::SelectionEvent &event)
{
    mSelectedName = mModel->getElementAt(mListBox->getSelected());
}

void IgnoredMonstersWindow::event(Event::Channel channel, const Event &event)
{
    if (channel == Event::ConfigChannel &&
        event.getType() == Event::ConfigOptionChanged &&
        event.hasValue(&Config::ignoredMonsters))
    {
        // Keep the same name selected. If it was removed, this selects the one
        // that took its place, or the last one.
        const auto &names = config.ignoredMonsters;
        const int index = std::distance(names.begin(),
                                        names.lower_bound(mSelectedName));
        if (mListBox->getSelected() >= 0)
            mListBox->setSelected(index);
    }
}
