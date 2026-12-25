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

#include "gui/selldialog.h"

#include "client.h"
#include "playerinfo.h"
#include "shopitem.h"
#include "units.h"

#include "gui/confirmdialog.h"
#include "gui/setup.h"

#include "gui/widgets/button.h"
#include "gui/widgets/inttextfield.h"
#include "gui/widgets/label.h"
#include "gui/widgets/layout.h"
#include "gui/widgets/scrollarea.h"
#include "gui/widgets/shopitems.h"
#include "gui/widgets/shoplistbox.h"
#include "gui/widgets/slider.h"

#include "net/net.h"
#include "net/npchandler.h"

#include "resources/iteminfo.h"

#include "utils/format.h"
#include "utils/gettext.h"
#include "utils/stringutils.h"

#include <algorithm>

SellDialog::DialogList SellDialog::instances;

SellDialog::SellDialog(int npcId):
    Window(_("Sell")),
    mNpcId(npcId)
{
    setWindowName("Sell");
    //setupWindow->registerWindowForReset(this);
    setResizable(true);
    setCloseButton(true);
    setMinWidth(300);
    setMinHeight(230);
    setDefaultSize(300, 230, WindowAlignment::Center);

    // Create a ShopItems instance, that is aware of duplicate entries.
    mShopItems = new ShopItems(true);

    mShopItemList = new ShopListBox(mShopItems, mShopItems);
    mScrollArea = new ScrollArea(mShopItemList);
    mScrollArea->setHorizontalScrollPolicy(gcn::ScrollArea::SHOW_NEVER);

    mSlider = new Slider(1.0);

    mAmountTextField = new IntTextField(99999); // Determines the width
    mMaxLabel = new Label(fmt::format(" / {}", mMaxItems));
    mMoneyLabel = new Label(strformat(_("Price: {} / Total: {}"),
                                      "", ""));

    mIncreaseButton = new Button(_("+"), "inc", this);
    mDecreaseButton = new Button(_("-"), "dec", this);
    mSellButton = new Button(_("Sell"), "sell", this);
    mQuitButton = new Button(_("Quit"), "quit", this);
    mAddMaxButton = new Button(_("Max"), "max", this);

    mDecreaseButton->adjustSize();
    mDecreaseButton->setWidth(mIncreaseButton->getWidth());

    mIncreaseButton->setEnabled(false);
    mDecreaseButton->setEnabled(false);
    mSellButton->setEnabled(false);
    mSlider->setEnabled(false);
    mAmountTextField->setEnabled(false);

    mShopItemList->setPriceCheck(false);
    mShopItemList->addSelectionListener(this);
    mSlider->setActionEventId("slider");
    mSlider->addActionListener(this);

    mAmountTextField->setRange(0, 0);
    mAmountTextField->setValue(0);
    mAmountTextField->setHeight(mIncreaseButton->getHeight());
    mAmountTextField->setActionEventId("amount");
    mAmountTextField->addActionListener(this);

    ContainerPlacer place;
    place = getPlacer(0, 0);

    place(0, 0, mScrollArea, 8, 5).setPadding(3);
    place(0, 5, mDecreaseButton);
    place(1, 5, mSlider, 2);
    place(3, 5, mIncreaseButton);
    place(4, 5, mAmountTextField);
    place(5, 5, mMaxLabel, 2);
    place(7, 5, mAddMaxButton);
    place(0, 6, mMoneyLabel, 8);
    place(6, 7, mSellButton);
    place(7, 7, mQuitButton);

    Layout &layout = getLayout();
    layout.setRowHeight(0, Layout::AUTO_SET);

    center();
    loadWindowState();

    instances.push_back(this);
    setVisible(true);

    PlayerInfo::setBuySellState(BUYSELL_SELLING);
}

SellDialog::~SellDialog()
{
    if (mConfirmDialog)
    {
        mConfirmDialog->removeActionListener(this);
        mConfirmDialog->close();
        mConfirmDialog->scheduleDelete();
    }

    delete mShopItems;

    instances.remove(this);

    if (PlayerInfo::getBuySellState() == BUYSELL_SELLING)
        PlayerInfo::setBuySellState(BUYSELL_NONE);
}

bool SellDialog::isAnyInputFocused()
{
    return std::any_of(instances.begin(), instances.end(),
                       [](SellDialog *dialog) {
                           return dialog->mAmountTextField->isFocused()
                               && dialog->mAmountTextField->isEnabled();
                       });
}

void SellDialog::reset()
{
    mShopItems->clear();
    mSlider->setValue(0);

    // Reset previous selected item to prevent failing asserts
    mShopItemList->setSelected(-1);

    updateButtonsAndLabels();
    mAmountTextField->setValue(mAmountItems);
}

void SellDialog::addItem(const Item *item, int price)
{
    if (!item)
        return;

    mShopItems->addItem(item->getInvIndex(), item->getId(),
                        item->getQuantity(), price);

    mShopItemList->adjustSize();
}

void SellDialog::action(const gcn::ActionEvent &event)
{
    if (event.getId() == "quit")
    {
        close();
        return;
    }

    if (event.getId() == "yes" || event.getId() == "no")
    {
        mConfirmDialog = nullptr;
        if (event.getId() == "yes")
            sellSelectedItems();
        return;
    }

    int selectedItem = mShopItemList->getSelected();

    // The following actions require a valid item selection
    if (selectedItem == -1 ||
            selectedItem >= (int) mShopItems->getNumberOfElements())
    {
        return;
    }

    if (event.getId() == "amount")
    {
        const int typedAmount = mAmountTextField->getValue();
        mAmountItems = typedAmount;
        updateButtonsAndLabels();
        mSlider->setValue(mAmountItems);

        // Don't touch the text while typing, unless the maximum went down
        if (mAmountItems != typedAmount)
            mAmountTextField->setValue(mAmountItems);
        return;
    }
    if (event.getId() == "slider")
    {
        mAmountItems = (int) mSlider->getValue();
        updateButtonsAndLabels();
        mAmountTextField->setValue(mAmountItems);
    }
    else if (event.getId() == "inc" && mAmountItems < mMaxItems)
    {
        mAmountItems++;
        mSlider->setValue(mAmountItems);
        updateButtonsAndLabels();
        mAmountTextField->setValue(mAmountItems);
    }
    else if (event.getId() == "dec" && mAmountItems > 0)
    {
        mAmountItems--;
        mSlider->setValue(mAmountItems);
        updateButtonsAndLabels();
        mAmountTextField->setValue(mAmountItems);
    }
    else if (event.getId() == "max")
    {
        mAmountItems = mMaxItems;
        mSlider->setValue(mAmountItems);
        updateButtonsAndLabels();
        mAmountTextField->setValue(mAmountItems);
    }
    else if (event.getId() == "sell" && mAmountItems > 0
            && mAmountItems <= mMaxItems)
    {
        const ItemInfo &info = mShopItems->at(selectedItem)->getInfo();
        if (info.sellProtected)
        {
            std::string msg = strformat(_("Do you really want to sell {}?"),
                                        info.name);
            mConfirmDialog = new ConfirmDialog(_("Sell Item?"), msg, this);
            mConfirmDialog->addActionListener(this);
        }
        else
        {
            sellSelectedItems();
        }
    }
}

void SellDialog::sellSelectedItems()
{
    const int selectedItem = mShopItemList->getSelected();
    if (selectedItem == -1 ||
            selectedItem >= (int) mShopItems->getNumberOfElements() ||
            mAmountItems <= 0 || mAmountItems > mMaxItems)
    {
        return;
    }

    ShopItem *item = mShopItems->at(selectedItem);
    mPlayerMoney += mAmountItems * item->getPrice();
    mMaxItems -= mAmountItems;

    // Unstackable items occupy an inventory slot each, so the sale may
    // span several of them. They are sold in a single request.
    std::vector<Net::SellItem> items;
    while (mAmountItems > 0)
    {
        // This order is important, item->getCurrentInvIndex() would return
        // the inventory index of the next Duplicate otherwise.
        int itemIndex = item->getCurrentInvIndex();
        int sellCount = item->sellCurrentDuplicate(mAmountItems);

        // For Manaserv, the Item id is to be given as index.
        if ((Net::getNetworkType() == ServerType::ManaServ))
            itemIndex = item->getId();

        items.push_back({itemIndex, sellCount});
        mAmountItems -= sellCount;
    }

    Net::getNpcHandler()->sellItems(mNpcId, items);

    mAmountItems = 1;

    if (!mMaxItems)
    {
        // All were sold
        mShopItemList->setSelected(-1);
        delete mShopItems->at(selectedItem);
        mShopItems->erase(selectedItem);

        gcn::Rectangle scroll;
        scroll.y = mShopItemList->getRowHeight() * (selectedItem + 1);
        scroll.height = mShopItemList->getRowHeight();
        mShopItemList->showPart(scroll);
    }
    else
    {
        mSlider->gcn::Slider::setScale(0, mMaxItems);
        mSlider->setValue(mAmountItems);
        // Update only when there are items left, the entry doesn't exist
        // otherwise and can't be updated
        updateButtonsAndLabels();
    }

    mAmountTextField->setValue(mAmountItems);
}

void SellDialog::valueChanged(const gcn::SelectionEvent &event)
{
    // Reset amount of items and update labels
    mAmountItems = 1;

    updateButtonsAndLabels();
    mSlider->gcn::Slider::setScale(0, mMaxItems);
    mSlider->setValue(mAmountItems);
    mAmountTextField->setValue(mAmountItems);
}

void SellDialog::mouseClicked(gcn::MouseEvent &mouseEvent)
{
    if (mouseEvent.getSource() == mShopItemList &&
        isDoubleClick(mShopItemList->getSelected()))
    {
        action(gcn::ActionEvent(mSellButton, mSellButton->getActionEventId()));
    }
}

void SellDialog::setMoney(int amount)
{
    mPlayerMoney = amount;
    mShopItemList->setPlayersMoney(amount);

    updateButtonsAndLabels();
    mAmountTextField->setValue(mAmountItems);
}

void SellDialog::updateButtonsAndLabels()
{
    int selectedItem = mShopItemList->getSelected();
    int income = 0;

    if (selectedItem > -1)
    {
        mMaxItems = mShopItems->at(selectedItem)->getQuantity();
        if (mAmountItems > mMaxItems)
        {
            mAmountItems = mMaxItems;
        }

        income = mAmountItems * mShopItems->at(selectedItem)->getPrice();
    }
    else
    {
        mMaxItems = 0;
        mAmountItems = 0;
    }

    // Update buttons, slider and amount text field
    mSellButton->setEnabled(mAmountItems > 0);
    mDecreaseButton->setEnabled(mAmountItems > 0);
    mIncreaseButton->setEnabled(mAmountItems < mMaxItems);
    mSlider->setEnabled(mMaxItems > 1);
    mAmountTextField->setEnabled(mMaxItems > 0);

    // Update the range of the amount text field and the max label
    mAmountTextField->setRange(0, mMaxItems);
    mMaxLabel->setCaption(fmt::format(" / {}", mMaxItems));

    // Update the money label
    mMoneyLabel->setCaption(strformat(_("Price: {} / Total: {}"),
                    Units::formatCurrency(income),
                    Units::formatCurrency(mPlayerMoney + income)));
}

void SellDialog::setVisible(bool visible)
{
    Window::setVisible(visible);

    if (visible)
    {
        mShopItemList->requestFocus();
    }
    else
    {
        scheduleDelete();
    }
}

void SellDialog::closeAll()
{
    for (auto &instance : instances)
        instance->close();
}
