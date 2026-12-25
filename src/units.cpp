/*
 *  Support for custom units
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

#include "units.h"

#include "log.h"

#include "utils/format.h"
#include "utils/stringutils.h"
#include "utils/xml.h"

#include <algorithm>
#include <climits>
#include <vector>

struct UnitLevel {
    std::string symbol;
    int count = 0;
    int round = 0;
};

struct UnitDescription {
    std::vector<UnitLevel> levels;
    double conversion;
    bool mix;
    std::string separator = " ";    /**< Between groups of three digits */
};

enum UnitType {
    UNIT_WEIGHT = 0,
    UNIT_CURRENCY = 1,
    UNIT_END
};

UnitDescription units[UNIT_END];


void Units::init()
{
    { // Setup default weight
        UnitDescription ud;

        ud.conversion = 1.0;
        ud.mix = false;

        UnitLevel bu;
        bu.symbol = "g";
        bu.count = 1;
        bu.round = 0;

        ud.levels.push_back(bu);

        UnitLevel ul;
        ul.symbol = "kg";
        ul.count = 1000;
        ul.round = 2;

        ud.levels.push_back(ul);

        units[UNIT_WEIGHT] = ud;
    }

    { // Setup default currency
        UnitDescription ud;

        ud.conversion = 1.0;
        ud.mix = false;

        UnitLevel bu;
        bu.symbol = "¤";
        bu.count = 1;
        bu.round = 0;

        ud.levels.push_back(bu);

        units[UNIT_CURRENCY] = ud;
    }
}

void Units::readUnitNode(XML::Node node, const std::string &filename)
{
    UnitDescription ud;
    int level = 1;
    const std::string type = node.getProperty("type", "");
    ud.conversion = node.getProperty("conversion", 1);
    ud.mix = node.getProperty("mix", "no") == "yes";
    ud.separator = node.getProperty("separator", ud.separator);

    UnitLevel bu;
    bu.symbol = node.getProperty("base", "¤");
    bu.count = 1;
    bu.round = std::max(0, node.getProperty("round", 2));

    ud.levels.push_back(bu);

    for (auto uLevel : node.children())
    {
        if (uLevel.name() == "level")
        {
            UnitLevel ul;
            ul.symbol = uLevel.getProperty("symbol", fmt::format("¤{}", level));
            ul.count = uLevel.getProperty("count", -1);
            ul.round = std::max(0, uLevel.getProperty("round", bu.round));

            if (ul.count > 0)
            {
                ud.levels.push_back(ul);
                level++;
            }
            else
            {
                Log::info("Error bad unit count: {} for {} in {}",
                          ul.count, ul.symbol, bu.symbol);
            }
        }
    }

    // Add one more level for saftey
    UnitLevel &ll = ud.levels.emplace_back();
    ll.count = INT_MAX;
    ll.round = 0;

    if (type == "weight")
        units[UNIT_WEIGHT] = ud;
    else if (type == "currency")
        units[UNIT_CURRENCY] = ud;
    else
        Log::info("Error unknown unit type: {} in {}", type, filename);

}

void Units::checkStatus()
{
}

/**
 * Inserts \a separator between groups of three digits in the integer part of
 * the formatted \a number, for example "1234567.89" becomes "1 234 567.89".
 */
static std::string groupDigits(std::string number,
                               const std::string &separator)
{
    if (separator.empty())
        return number;

    size_t end = number.find('.');
    if (end == std::string::npos)
        end = number.size();

    for (size_t i = end; i > 3; i -= 3)
        number.insert(i - 3, separator);

    return number;
}

std::string formatUnit(int value, int type)
{
    UnitDescription ud = units[type];
    UnitLevel ul;

    // Shortcut for 0; do the same for values less than 0  (for now)
    if (value <= 0)
    {
        ul = ud.levels[0];
        return fmt::format("0{}", ul.symbol);
    }

    double amount = ud.conversion * value;

    // If only the first level is needed, act like mix if false
    if (ud.mix && !ud.levels.empty() && ud.levels[1].count < amount)
    {
        std::string output;
        UnitLevel pl = ud.levels[0];
        ul = ud.levels[1];
        int levelAmount = (int) amount;
        int nextAmount;

        levelAmount /= ul.count;

        amount -= levelAmount * ul.count;

        if (amount > 0)
        {
            output = groupDigits(fmt::format("{:.{}f}", amount, pl.round),
                                 ud.separator) + pl.symbol;
        }

        for (unsigned int i = 2; i < ud.levels.size(); i++)
        {
            pl = ul;
            ul = ud.levels[i];

            nextAmount = levelAmount / ul.count;
            levelAmount %= ul.count;

            if (levelAmount > 0)
                output = groupDigits(std::to_string(levelAmount),
                                     ud.separator) + pl.symbol + output;

            if (!nextAmount)
                break;
            levelAmount = nextAmount;
        }

        return output;
    }

    for (unsigned int i = 0; i < ud.levels.size(); i++)
    {
        ul = ud.levels[i];
        if (amount < ul.count && ul.count > 0)
        {
            ul = ud.levels[i - 1];
            break;
        }
        amount /= ul.count;
    }

    return groupDigits(fmt::format("{:.{}f}", amount, ul.round),
                       ud.separator) + ul.symbol;
}

std::string Units::formatCurrency(int value)
{
    return formatUnit(value, UNIT_CURRENCY);
}

std::string Units::formatWeight(int value)
{
    return formatUnit(value, UNIT_WEIGHT);
}
