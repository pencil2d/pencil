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

#ifndef HANDOPTIONSWIDGET_H
#define HANDOPTIONSWIDGET_H

#include "basewidget.h"

class Editor;

/// Options of the Hand tool: resets the canvas rotation.
class HandOptionsWidget : public BaseWidget
{
    Q_OBJECT
public:
    explicit HandOptionsWidget(Editor* editor, QWidget* parent = nullptr);

    void initUI() override;
    void updateUI() override;

private:
    Editor* mEditor = nullptr;
};

#endif // HANDOPTIONSWIDGET_H
