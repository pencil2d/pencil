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

#include "handoptionswidget.h"

#include <QPushButton>
#include <QVBoxLayout>

#include "editor.h"
#include "viewmanager.h"

HandOptionsWidget::HandOptionsWidget(Editor* editor, QWidget* parent) :
    BaseWidget(parent),
    mEditor(editor)
{
    QPushButton* resetRotationButton = new QPushButton(tr("Reset rotation"), this);
    resetRotationButton->setToolTip(tr("Turn the canvas back to 0 degrees"));

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(resetRotationButton);

    connect(resetRotationButton, &QPushButton::clicked, this, [this] {
        mEditor->view()->resetRotation();
    });
}

void HandOptionsWidget::initUI()
{
}

void HandOptionsWidget::updateUI()
{
}
