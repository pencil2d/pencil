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

#ifndef COLLAPSIBLESECTION_H
#define COLLAPSIBLESECTION_H

#include <QWidget>

class QToolButton;

/// A titled block whose content opens and closes from its header button.
class CollapsibleSection : public QWidget
{
public:
    CollapsibleSection(const QString& title, QWidget* content, QWidget* parent = nullptr);

    bool isOpen() const;

private:
    QToolButton* mHeader = nullptr;
    QWidget* mContent = nullptr;
};

#endif // COLLAPSIBLESECTION_H
