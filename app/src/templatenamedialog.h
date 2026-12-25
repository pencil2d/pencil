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

#ifndef TEMPLATENAMEDIALOG_H
#define TEMPLATENAMEDIALOG_H

#include <QDialog>

class QLineEdit;

/// Asks for the name of a template. OK is disabled while the name is empty.
class TemplateNameDialog : public QDialog
{
    Q_OBJECT
public:
    explicit TemplateNameDialog(const QString& initialName, QWidget* parent = nullptr);

    QString name() const;

private:
    QLineEdit* mNameEdit = nullptr;
};

#endif // TEMPLATENAMEDIALOG_H
