/*

Vibe2D - Traditional Animation Software
Copyright (C) 2005-2007 Patrick Corrieri & Pascal Naidon
Copyright (C) 2012-2020 Matthew Chiawen Chang

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/
#include "theme.h"

#include <QApplication>
#include <QColor>
#include <QPalette>
#include <QStyle>
#include <QStyleFactory>

namespace Theme
{

namespace
{
    bool gInitialized = false;
    bool gDarkMode = false;
    QString gOriginalStyleName;
    QPalette gOriginalPalette;

    QPalette createDarkPalette()
    {
        QPalette palette;
        palette.setColor(QPalette::Window, QColor(53, 53, 53));
        palette.setColor(QPalette::WindowText, QColor(230, 230, 230));
        palette.setColor(QPalette::Base, QColor(38, 38, 38));
        palette.setColor(QPalette::AlternateBase, QColor(60, 60, 60));
        palette.setColor(QPalette::ToolTipBase, QColor(53, 53, 53));
        palette.setColor(QPalette::ToolTipText, QColor(230, 230, 230));
        palette.setColor(QPalette::Text, QColor(230, 230, 230));
        palette.setColor(QPalette::Button, QColor(60, 60, 60));
        palette.setColor(QPalette::ButtonText, QColor(230, 230, 230));
        palette.setColor(QPalette::BrightText, Qt::red);
        palette.setColor(QPalette::Link, QColor(42, 130, 218));
        palette.setColor(QPalette::Highlight, QColor(42, 130, 218));
        palette.setColor(QPalette::HighlightedText, Qt::white);
        palette.setColor(QPalette::Light, QColor(90, 90, 90));
        palette.setColor(QPalette::Midlight, QColor(75, 75, 75));
        palette.setColor(QPalette::Mid, QColor(95, 95, 95));
        palette.setColor(QPalette::Dark, QColor(30, 30, 30));
        palette.setColor(QPalette::Shadow, QColor(20, 20, 20));

        palette.setColor(QPalette::Disabled, QPalette::Text, QColor(127, 127, 127));
        palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor(127, 127, 127));
        palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(127, 127, 127));
#if QT_VERSION >= QT_VERSION_CHECK(5, 12, 0)
        palette.setColor(QPalette::PlaceholderText, QColor(150, 150, 150));
#endif
        return palette;
    }
}

void apply(bool darkMode)
{
    if (!gInitialized)
    {
        if (QStyle* style = qApp->style())
        {
            gOriginalStyleName = style->objectName();
        }
        gOriginalPalette = qApp->palette();
        gInitialized = true;
    }

    if (darkMode == gDarkMode)
    {
        return;
    }

    if (darkMode)
    {
        if (QStyle* fusion = QStyleFactory::create("Fusion"))
        {
            qApp->setStyle(fusion);
        }
        qApp->setPalette(createDarkPalette());
    }
    else
    {
        if (QStyle* original = QStyleFactory::create(gOriginalStyleName))
        {
            qApp->setStyle(original);
        }
        qApp->setPalette(gOriginalPalette);
    }

    gDarkMode = darkMode;
}

bool isDarkMode()
{
    return gDarkMode;
}

} // namespace Theme
