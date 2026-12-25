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

#include "documenttemplates.h"

#include <QSettings>

namespace
{
const char* const kTemplatesKey = "NewDocumentTemplates";
const char* const kLayersKey = "layers";
}

QList<DocumentTemplate> DocumentTemplates::load()
{
    QSettings settings;
    QList<DocumentTemplate> templates;

    const int count = settings.beginReadArray(kTemplatesKey);
    for (int i = 0; i < count; ++i)
    {
        settings.setArrayIndex(i);

        DocumentTemplate t;
        t.name = settings.value("name").toString();
        t.width = settings.value("width", 1920).toInt();
        t.height = settings.value("height", 1080).toInt();
        t.background = QColor(settings.value("background", "#ffffff").toString());

        const int layerCount = settings.beginReadArray(kLayersKey);
        for (int j = 0; j < layerCount; ++j)
        {
            settings.setArrayIndex(j);
            TemplateLayer layer;
            layer.type = settings.value("type").toInt();
            layer.name = settings.value("name").toString();
            layer.parent = settings.value("parent", -1).toInt();
            t.layers << layer;
        }
        settings.endArray();

        if (!t.name.isEmpty())
        {
            templates << t;
        }
    }
    settings.endArray();

    return templates;
}

bool DocumentTemplates::rename(const QString& oldName, const QString& newName)
{
    if (newName.isEmpty())
    {
        return false;
    }

    QList<DocumentTemplate> templates = load();
    int target = -1;
    for (int i = 0; i < templates.size(); ++i)
    {
        if (templates.at(i).name == newName)
        {
            return false;
        }
        if (templates.at(i).name == oldName)
        {
            target = i;
        }
    }
    if (target < 0)
    {
        return false;
    }

    templates[target].name = newName;
    save(templates);
    return true;
}

void DocumentTemplates::remove(const QString& name)
{
    QList<DocumentTemplate> templates = load();
    for (int i = 0; i < templates.size(); ++i)
    {
        if (templates.at(i).name == name)
        {
            templates.removeAt(i);
            save(templates);
            return;
        }
    }
}

void DocumentTemplates::save(const QList<DocumentTemplate>& templates)
{
    QSettings settings;
    settings.remove(kTemplatesKey);

    settings.beginWriteArray(kTemplatesKey, templates.size());
    for (int i = 0; i < templates.size(); ++i)
    {
        const DocumentTemplate& t = templates.at(i);
        settings.setArrayIndex(i);
        settings.setValue("name", t.name);
        settings.setValue("width", t.width);
        settings.setValue("height", t.height);
        settings.setValue("background", t.background.name(QColor::HexArgb));

        settings.beginWriteArray(kLayersKey, t.layers.size());
        for (int j = 0; j < t.layers.size(); ++j)
        {
            settings.setArrayIndex(j);
            settings.setValue("type", t.layers.at(j).type);
            settings.setValue("name", t.layers.at(j).name);
            settings.setValue("parent", t.layers.at(j).parent);
        }
        settings.endArray();
    }
    settings.endArray();
}
