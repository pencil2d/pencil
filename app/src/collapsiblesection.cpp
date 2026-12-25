/*

Vibe2D - Traditional Animation Software

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/

#include "collapsiblesection.h"

#include <QFont>
#include <QToolButton>
#include <QVBoxLayout>

CollapsibleSection::CollapsibleSection(const QString& title, QWidget* content, QWidget* parent) :
    QWidget(parent),
    mContent(content)
{
    mHeader = new QToolButton(this);
    mHeader->setText(title);
    mHeader->setCheckable(true);
    mHeader->setChecked(true);
    mHeader->setArrowType(Qt::DownArrow);
    mHeader->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    mHeader->setAutoRaise(true);
    mHeader->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    QFont font = mHeader->font();
    font.setBold(true);
    mHeader->setFont(font);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    layout->addWidget(mHeader);
    layout->addWidget(mContent);

    connect(mHeader, &QToolButton::toggled, this, [this](bool open) {
        mHeader->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
        mContent->setVisible(open);
    });
}

bool CollapsibleSection::isOpen() const
{
    return mHeader->isChecked();
}
