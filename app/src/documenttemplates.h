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

#ifndef DOCUMENTTEMPLATES_H
#define DOCUMENTTEMPLATES_H

#include <QColor>
#include <QList>
#include <QString>

/// One layer of a template. type is a Layer::LAYER_TYPE value.
struct TemplateLayer
{
    int type = 0;
    QString name;
    /// Index in the same list of the group this layer belongs to, or -1 for none.
    int parent = -1;
};

/// A saved set of new-document settings: size, canvas color and layers.
struct DocumentTemplate
{
    QString name;
    int width = 1920;
    int height = 1080;
    QColor background = Qt::white;
    QList<TemplateLayer> layers;
};

namespace DocumentTemplates
{
/// Templates saved by the user, in the order they were saved.
QList<DocumentTemplate> load();
void save(const QList<DocumentTemplate>& templates);

/// Renames a saved template. Returns false when the name is empty or already used
/// by another template, or when oldName does not exist.
bool rename(const QString& oldName, const QString& newName);

/// Removes the saved template with this name, if it exists.
void remove(const QString& name);
}

#endif // DOCUMENTTEMPLATES_H
