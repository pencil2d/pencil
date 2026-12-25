/*

Vibe2D - Traditional Animation Software
Copyright (C) 2012-2020 Matthew Chiawen Chang

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/
#include "catch.hpp"

#include <QDomDocument>
#include <algorithm>
#include <initializer_list>
#include <tuple>

#include "layer.h"
#include "layergroup.h"
#include "layerbitmap.h"
#include "object.h"
#include "editor.h"
#include "layermanager.h"
#include "pencilerror.h"

#include <QImage>
#include <QPainter>
#include <memory>

namespace
{
// Builds a list where each layer is given as (id, parentId, type).
QList<Layer*> makeList(std::initializer_list<std::tuple<int, int, Layer::LAYER_TYPE>> spec)
{
    QList<Layer*> layers;
    for (const auto& entry : spec)
    {
        int id = std::get<0>(entry);
        int parent = std::get<1>(entry);
        Layer::LAYER_TYPE type = std::get<2>(entry);

        Layer* layer = nullptr;
        if (type == Layer::GROUP)
        {
            layer = new LayerGroup(id);
        }
        else
        {
            layer = new LayerBitmap(id);
        }
        layer->setParentId(parent);
        layers.append(layer);
    }
    return layers;
}

void freeAll(QList<Layer*>& layers)
{
    qDeleteAll(layers);
    layers.clear();
}
}

SCENARIO("A flat list with a valid group and a child is accepted")
{
    GIVEN("Group 1 at root and bitmap 2 inside it, listed after the group")
    {
        QList<Layer*> layers = makeList({
            {1, 0, Layer::GROUP},
            {2, 1, Layer::BITMAP},
        });

        THEN("The hierarchy is valid and the child has depth 1")
        {
            REQUIRE(LayerHierarchy::isValid(layers));
            REQUIRE(LayerHierarchy::depthOf(layers, 2) == 1);
            REQUIRE(LayerHierarchy::isDescendantOf(layers, 2, 1));
        }
        freeAll(layers);
    }
}

SCENARIO("Invalid hierarchies are rejected")
{
    GIVEN("A cycle between two groups")
    {
        QList<Layer*> layers = makeList({
            {1, 2, Layer::GROUP},
            {2, 1, Layer::GROUP},
        });

        THEN("It is invalid and depth reports the cycle")
        {
            REQUIRE_FALSE(LayerHierarchy::isValid(layers));
            REQUIRE(LayerHierarchy::depthOf(layers, 1) == -1);
        }
        freeAll(layers);
    }

    GIVEN("A layer that is its own parent")
    {
        QList<Layer*> layers = makeList({{1, 1, Layer::GROUP}});
        THEN("It is invalid") { REQUIRE_FALSE(LayerHierarchy::isValid(layers)); }
        freeAll(layers);
    }

    GIVEN("A child pointing to a missing parent")
    {
        QList<Layer*> layers = makeList({{2, 99, Layer::BITMAP}});
        THEN("It is invalid, and depth reports the orphan")
        {
            REQUIRE_FALSE(LayerHierarchy::isValid(layers));
            REQUIRE(LayerHierarchy::depthOf(layers, 2) == -1);
        }
        freeAll(layers);
    }

    GIVEN("A child whose parent is a bitmap, not a group")
    {
        QList<Layer*> layers = makeList({
            {1, 0, Layer::BITMAP},
            {2, 1, Layer::BITMAP},
        });
        THEN("It is invalid") { REQUIRE_FALSE(LayerHierarchy::isValid(layers)); }
        freeAll(layers);
    }

    GIVEN("A child listed before its parent")
    {
        QList<Layer*> layers = makeList({
            {2, 1, Layer::BITMAP},
            {1, 0, Layer::GROUP},
        });
        THEN("It is invalid") { REQUIRE_FALSE(LayerHierarchy::isValid(layers)); }
        freeAll(layers);
    }

    GIVEN("A chain of groups one level deeper than the limit")
    {
        // Groups 1..9, each inside the previous one: group 9 is at depth 8
        // (level 9). A bitmap inside it would be level 10, above the limit of 8.
        QList<Layer*> layers;
        for (int i = 1; i <= 9; ++i)
        {
            layers.append(new LayerGroup(i));
            layers.last()->setParentId(i == 1 ? 0 : i - 1);
        }
        layers.append(new LayerBitmap(10));
        layers.last()->setParentId(9);

        THEN("The chain is invalid")
        {
            REQUIRE(LayerHierarchy::depthOf(layers, 9) == 8);
            REQUIRE_FALSE(LayerHierarchy::isValid(layers));
        }
        freeAll(layers);
    }
}

SCENARIO("Children of a group must be contiguous with it")
{
    GIVEN("A group whose child is separated from it by an unrelated layer")
    {
        QList<Layer*> layers = makeList({
            {1, 0, Layer::GROUP},
            {2, 0, Layer::BITMAP},   // unrelated, sits inside the group's block
            {3, 1, Layer::BITMAP},
        });

        THEN("The list is invalid")
        {
            REQUIRE_FALSE(LayerHierarchy::isValid(layers));
        }
        freeAll(layers);
    }
}

SCENARIO("Moving layers into and out of groups keeps the list valid")
{
    GIVEN("A group and a root bitmap")
    {
        QList<Layer*> layers = makeList({
            {1, 0, Layer::GROUP},
            {2, 0, Layer::BITMAP},
        });

        WHEN("Moving the bitmap into the group")
        {
            REQUIRE(LayerHierarchy::moveIntoGroup(layers, 2, 1));

            THEN("It becomes a child, the list is valid and ordered parent first")
            {
                REQUIRE(LayerHierarchy::findById(layers, 2)->parentId() == 1);
                REQUIRE(LayerHierarchy::isValid(layers));
                REQUIRE(layers.first()->id() == 1);
            }

            AND_WHEN("Moving it back out")
            {
                REQUIRE(LayerHierarchy::moveOutOfGroup(layers, 2));
                THEN("It is at the root again") { REQUIRE(LayerHierarchy::findById(layers, 2)->parentId() == 0); }
            }
        }
        freeAll(layers);
    }

    GIVEN("Two groups, where group 2 is inside group 1")
    {
        QList<Layer*> layers = makeList({
            {1, 0, Layer::GROUP},
            {2, 1, Layer::GROUP},
        });

        THEN("Moving group 1 into its own child is rejected")
        {
            REQUIRE_FALSE(LayerHierarchy::moveIntoGroup(layers, 1, 2));
            REQUIRE(LayerHierarchy::findById(layers, 1)->parentId() == 0);
        }
        freeAll(layers);
    }

    GIVEN("A bitmap and a target that is not a group")
    {
        QList<Layer*> layers = makeList({
            {1, 0, Layer::BITMAP},
            {2, 0, Layer::BITMAP},
        });
        THEN("The move is rejected") { REQUIRE_FALSE(LayerHierarchy::moveIntoGroup(layers, 2, 1)); }
        freeAll(layers);
    }

    GIVEN("Eight nested groups, and a bitmap at the root")
    {
        QList<Layer*> layers;
        for (int i = 1; i <= 8; ++i)
        {
            layers.append(new LayerGroup(i));
            layers.last()->setParentId(i == 1 ? 0 : i - 1);
        }
        layers.append(new LayerBitmap(9));

        THEN("Putting it inside group 8 would exceed the level limit")
        {
            REQUIRE_FALSE(LayerHierarchy::moveIntoGroup(layers, 9, 8));
            REQUIRE(LayerHierarchy::findById(layers, 9)->parentId() == 0);
        }
        freeAll(layers);
    }
}

SCENARIO("Dropping a layer next to a target places it as a sibling")
{
    auto idsOf = [](const QList<Layer*>& layers) {
        QList<int> ids;
        for (Layer* layer : layers) { ids.append(layer->id()); }
        return ids;
    };

    GIVEN("Two root bitmaps 2 and 3, and group 1")
    {
        QList<Layer*> layers = makeList({
            {1, 0, Layer::GROUP},
            {2, 0, Layer::BITMAP},
            {3, 0, Layer::BITMAP},
        });

        WHEN("Dropping 3 below 2 (lower index)")
        {
            REQUIRE(LayerHierarchy::placeNextTo(layers, 3, 2, false));
            THEN("3 sits right under 2 and stays at the root") {
                REQUIRE(idsOf(layers) == QList<int>{1, 3, 2});
                REQUIRE(LayerHierarchy::findById(layers, 3)->parentId() == 0);
            }
        }
        freeAll(layers);
    }

    GIVEN("Group 1 with child 2, and a root bitmap 3")
    {
        QList<Layer*> layers = makeList({
            {1, 0, Layer::GROUP},
            {2, 1, Layer::BITMAP},
            {3, 0, Layer::BITMAP},
        });

        WHEN("Dropping 3 above the child 2")
        {
            REQUIRE(LayerHierarchy::placeNextTo(layers, 3, 2, true));
            THEN("3 joins group 1, above 2, and the list stays valid") {
                REQUIRE(LayerHierarchy::findById(layers, 3)->parentId() == 1);
                REQUIRE(idsOf(layers) == QList<int>{1, 2, 3});
                REQUIRE(LayerHierarchy::isValid(layers));
            }
        }
        freeAll(layers);
    }

    GIVEN("Group 1 containing group 2")
    {
        QList<Layer*> layers = makeList({
            {1, 0, Layer::GROUP},
            {2, 1, Layer::GROUP},
        });
        THEN("Dropping 1 next to its own child is rejected, since it would create a cycle")
        {
            REQUIRE_FALSE(LayerHierarchy::placeNextTo(layers, 1, 2, true));
        }
        freeAll(layers);
    }
}

SCENARIO("Several layers can be grouped together, keeping their order")
{
    auto idsOf = [](const QList<Layer*>& layers) {
        QList<int> ids;
        for (Layer* layer : layers) { ids.append(layer->id()); }
        return ids;
    };

    GIVEN("Root bitmaps 1, 2, 3 and an empty group 4 at the end of the list")
    {
        QList<Layer*> layers = makeList({
            {1, 0, Layer::BITMAP},
            {2, 0, Layer::BITMAP},
            {3, 0, Layer::BITMAP},
            {4, 0, Layer::GROUP},
        });

        WHEN("Grouping 1 and 3 into group 4")
        {
            REQUIRE(LayerHierarchy::groupMany(layers, {1, 3}, 4));
            THEN("Group 4 takes the place of 1, the children follow it, and 2 stays at the root") {
                REQUIRE(idsOf(layers) == QList<int>{4, 1, 3, 2});
                REQUIRE(LayerHierarchy::findById(layers, 1)->parentId() == 4);
                REQUIRE(LayerHierarchy::findById(layers, 3)->parentId() == 4);
                REQUIRE(LayerHierarchy::findById(layers, 2)->parentId() == 0);
                REQUIRE(LayerHierarchy::isValid(layers));
            }
        }
        freeAll(layers);
    }

    GIVEN("Layer 1 at the root, layer 2 inside group 5, and an empty group 4")
    {
        QList<Layer*> layers = makeList({
            {5, 0, Layer::GROUP},
            {1, 0, Layer::BITMAP},
            {2, 5, Layer::BITMAP},
            {4, 0, Layer::GROUP},
        });
        THEN("Layers with different parents cannot be grouped together")
        {
            REQUIRE_FALSE(LayerHierarchy::groupMany(layers, {1, 2}, 4));
            REQUIRE(LayerHierarchy::findById(layers, 2)->parentId() == 5);
        }
        freeAll(layers);
    }
}

SCENARIO("Ungroup removes the container and lifts its children")
{
    GIVEN("Group 1 with bitmap 2 inside, and a root bitmap 3")
    {
        QList<Layer*> layers = makeList({
            {1, 0, Layer::GROUP},
            {2, 1, Layer::BITMAP},
            {3, 0, Layer::BITMAP},
        });

        WHEN("Ungrouping 1")
        {
            Layer* removed = LayerHierarchy::ungroup(layers, 1);
            REQUIRE(removed != nullptr);
            delete removed;

            THEN("Only 2 and 3 remain, both at the root")
            {
                REQUIRE(layers.size() == 2);
                REQUIRE(LayerHierarchy::findById(layers, 2)->parentId() == 0);
                REQUIRE(LayerHierarchy::findById(layers, 3)->parentId() == 0);
                REQUIRE(LayerHierarchy::isValid(layers));
            }
        }
        freeAll(layers);
    }
}

TEST_CASE("LayerManager group operations keep the object consistent")
{
    Object* object = new Object;
    Editor* editor = new Editor;
    editor->setObject(object);
    LayerManager* layerMgr = new LayerManager(editor);
    layerMgr->init();
    object->init();

    SECTION("Grouping a layer wraps it in a new group at its position")
    {
        object->addNewBitmapLayer();                   // id 1
        const int layerId = object->addNewBitmapLayer()->id(); // id 2

        LayerGroup* group = layerMgr->groupLayer(layerId, "Wrapped");
        REQUIRE(group != nullptr);
        REQUIRE(layerMgr->count() == 3);
        REQUIRE(object->findLayerById(layerId)->parentId() == group->id());
        REQUIRE(LayerHierarchy::isValid(object->layerList()));
        REQUIRE(layerMgr->getLayer(layerMgr->indexOfLayerId(group->id()))->type() == Layer::GROUP);
    }

    SECTION("Deleting a group also deletes its children")
    {
        const int bitmapId = object->addNewBitmapLayer()->id();
        LayerGroup* group = layerMgr->groupLayer(bitmapId, "G");
        REQUIRE(group != nullptr);
        object->addNewBitmapLayer();                   // a root layer that must survive

        const int groupIndex = layerMgr->indexOfLayerId(group->id());
        REQUIRE(layerMgr->deleteLayer(groupIndex) == Status::OK);

        REQUIRE(layerMgr->count() == 1);
        REQUIRE(object->findLayerById(bitmapId) == nullptr);
        REQUIRE(LayerHierarchy::isValid(object->layerList()));
    }

    SECTION("The last remaining layer cannot be deleted even if it is a group")
    {
        LayerGroup* only = object->addNewGroupLayer();
        REQUIRE(layerMgr->deleteLayer(layerMgr->indexOfLayerId(only->id())) == Status::FAIL);
        REQUIRE(layerMgr->count() == 1);
    }

    SECTION("Ungrouping lifts children to the group's level")
    {
        const int bitmapId = object->addNewBitmapLayer()->id();
        LayerGroup* group = layerMgr->groupLayer(bitmapId, "G");
        REQUIRE(group != nullptr);
        const int groupId = group->id();

        REQUIRE(layerMgr->ungroupLayer(groupId));
        REQUIRE(layerMgr->indexOfLayerId(groupId) == -1);
        REQUIRE(object->findLayerById(bitmapId)->parentId() == 0);
        REQUIRE(LayerHierarchy::isValid(object->layerList()));
    }

    delete layerMgr;
    delete editor;
}

SCENARIO("A group sets the opacity ceiling of the layers inside it, whatever their number")
{
    GIVEN("A group at 50% opacity with one child")
    {
        LayerGroup* group = new LayerGroup(1);
        group->setOpacity(0.5);
        QList<Layer*> layers{group, new LayerBitmap(2)};
        layers.last()->setParentId(1);

        THEN("The child's ceiling is 50%, and a full-opacity child is effectively 50%")
        {
            REQUIRE(LayerHierarchy::ancestorOpacity(layers, 2) == Approx(0.5));
            REQUIRE(LayerHierarchy::effectiveOpacity(layers, 2, 1.0) == Approx(0.5));
            REQUIRE(LayerHierarchy::effectiveOpacity(layers, 2, 0.2) == Approx(0.1));
        }

        WHEN("Adding more children to the same group")
        {
            for (int id = 3; id <= 6; ++id)
            {
                layers.append(new LayerBitmap(id));
                layers.last()->setParentId(1);
            }
            THEN("The ceiling does not change")
            {
                for (int id = 2; id <= 6; ++id)
                {
                    REQUIRE(LayerHierarchy::effectiveOpacity(layers, id, 1.0) == Approx(0.5));
                }
            }
        }
        freeAll(layers);
    }

    GIVEN("Nested groups at 50% and 50%, and a root layer")
    {
        QList<Layer*> layers;
        auto* outer = new LayerGroup(1);
        outer->setOpacity(0.5);
        auto* inner = new LayerGroup(2);
        inner->setOpacity(0.5);
        layers << outer << inner << new LayerBitmap(3) << new LayerBitmap(4);
        layers[1]->setParentId(1);
        layers[2]->setParentId(2);

        THEN("Ceilings multiply down the chain, and root layers are not capped")
        {
            REQUIRE(LayerHierarchy::ancestorOpacity(layers, 3) == Approx(0.25));
            REQUIRE(LayerHierarchy::ancestorOpacity(layers, 4) == Approx(1.0));
            REQUIRE(LayerHierarchy::ancestorOpacity(layers, 1) == Approx(1.0));
        }
        freeAll(layers);
    }
}

SCENARIO("Subtree helpers report members and height")
{
    GIVEN("Group 1 > group 2 > group 3 > bitmap 4, plus a root bitmap 5")
    {
        QList<Layer*> layers = makeList({
            {1, 0, Layer::GROUP},
            {2, 1, Layer::GROUP},
            {3, 2, Layer::GROUP},
            {4, 3, Layer::BITMAP},
            {5, 0, Layer::BITMAP},
        });

        THEN("The subtree of 1 is 1..4 and its height is 3")
        {
            QList<int> ids = LayerHierarchy::subtreeIds(layers, 1);
            std::sort(ids.begin(), ids.end());
            REQUIRE(ids == QList<int>{1, 2, 3, 4});
            REQUIRE(LayerHierarchy::subtreeHeight(layers, 1) == 3);
            REQUIRE(LayerHierarchy::subtreeHeight(layers, 5) == 0);
        }
        freeAll(layers);
    }
}

SCENARIO("Repair reorders interleaved children into contiguous blocks")
{
    GIVEN("Group 1 with children 2 and 4, and an unrelated root layer 3 between them")
    {
        QList<Layer*> layers = makeList({
            {1, 0, Layer::GROUP},
            {2, 1, Layer::BITMAP},
            {3, 0, Layer::BITMAP},
            {4, 1, Layer::BITMAP},
        });
        REQUIRE_FALSE(LayerHierarchy::isValid(layers));

        WHEN("Repairing")
        {
            LayerHierarchy::repair(layers);

            THEN("The order becomes 1, 2, 4, 3 and the list is valid")
            {
                QList<int> ids;
                for (Layer* layer : layers) { ids.append(layer->id()); }
                REQUIRE(ids == QList<int>{1, 2, 4, 3});
                REQUIRE(LayerHierarchy::isValid(layers));
            }
        }
        freeAll(layers);
    }
}

SCENARIO("Repair moves broken layers to the root")
{
    GIVEN("An orphan, a cycle, and a child listed before its parent")
    {
        QList<Layer*> layers = makeList({
            {1, 42, Layer::BITMAP},          // orphan
            {2, 3, Layer::GROUP},            // cycle 2 <-> 3
            {3, 2, Layer::GROUP},
            {4, 5, Layer::BITMAP},           // listed before its parent
            {5, 0, Layer::GROUP},
        });

        WHEN("Repairing")
        {
            int moved = LayerHierarchy::repair(layers);

            THEN("Every broken layer ends at the root and the result is valid")
            {
                REQUIRE(moved >= 3);
                REQUIRE(LayerHierarchy::isValid(layers));
                REQUIRE(LayerHierarchy::findById(layers, 1)->parentId() == 0);
                REQUIRE(LayerHierarchy::findById(layers, 4)->parentId() == 0);
            }
        }
        freeAll(layers);
    }

    GIVEN("A valid hierarchy")
    {
        QList<Layer*> layers = makeList({
            {1, 0, Layer::GROUP},
            {2, 1, Layer::BITMAP},
        });

        WHEN("Repairing")
        {
            int moved = LayerHierarchy::repair(layers);
            THEN("Nothing changes")
            {
                REQUIRE(moved == 0);
                REQUIRE(LayerHierarchy::findById(layers, 2)->parentId() == 1);
            }
        }
        freeAll(layers);
    }
}

SCENARIO("Group layers survive an XML round trip")
{
    GIVEN("A collapsed group nested inside another group")
    {
        LayerGroup group(7);
        group.setName("Inner");
        group.setParentId(3);
        group.setExpanded(false);
        group.setVisible(false);

        QDomDocument doc;
        QDomElement element = group.createDomElement(doc);

        WHEN("Loading it into a new group object")
        {
            LayerGroup loaded(0);
            loaded.loadDomElement(element, QString(), []() {});

            THEN("Id, name, parent, expansion and visibility are kept")
            {
                REQUIRE(loaded.id() == 7);
                REQUIRE(loaded.name() == "Inner");
                REQUIRE(loaded.parentId() == 3);
                REQUIRE_FALSE(loaded.expanded());
                REQUIRE_FALSE(loaded.visible());
                REQUIRE(loaded.type() == Layer::GROUP);
            }
        }
    }

    GIVEN("An old layer element without parentId or expanded attributes")
    {
        QDomDocument doc;
        QDomElement element = doc.createElement("layer");
        element.setAttribute("id", 4);
        element.setAttribute("name", "Old");
        element.setAttribute("type", Layer::GROUP);

        WHEN("Loading it")
        {
            LayerGroup loaded(0);
            loaded.loadDomElement(element, QString(), []() {});

            THEN("It defaults to the root and expanded")
            {
                REQUIRE(loaded.parentId() == 0);
                REQUIRE(loaded.expanded());
            }
        }
    }
}

SCENARIO("Group opacity is clamped and survives an XML round trip")
{
    GIVEN("A group with opacity above one")
    {
        LayerGroup group(2);
        group.setOpacity(1.7);
        THEN("It is clamped to one") { REQUIRE(group.opacity() == Approx(1.0)); }

        group.setOpacity(-0.3);
        THEN("Negative values clamp to zero") { REQUIRE(group.opacity() == Approx(0.0)); }

        group.setOpacity(0.25);
        QDomDocument doc;
        QDomElement element = group.createDomElement(doc);
        LayerGroup loaded(0);
        loaded.loadDomElement(element, QString(), []() {});
        THEN("0.25 is kept") { REQUIRE(loaded.opacity() == Approx(0.25)); }
    }
}

SCENARIO("Painting an object with a group does not crash and keeps the canvas transparent for empty content")
{
    GIVEN("An object whose only layer is an empty group with a hidden child")
    {
        std::unique_ptr<Object> obj(new Object);
        obj->init();

        LayerGroup* group = new LayerGroup(obj->getUniqueLayerID());
        obj->addLayer(group);
        obj->addLayer(new LayerGroup(obj->getUniqueLayerID()));
        obj->getLayer(obj->getLayerCount() - 1)->setParentId(group->id());
        group->setOpacity(0.5);

        WHEN("Painting frame 1 into a transparent image")
        {
            QImage image(16, 16, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            obj->paintImage(painter, 1, false, true);
            painter.end();

            THEN("No pixel is painted, since no layer has content")
            {
                REQUIRE(image.pixelColor(8, 8).alpha() == 0);
            }
        }
    }
}

SCENARIO("A group holds no keyframes")
{
    GIVEN("A new group layer")
    {
        LayerGroup group(1);
        THEN("It has no keyframes")
        {
            REQUIRE(group.keyFrameCount() == 0);
            REQUIRE_FALSE(group.keyExists(1));
        }
    }
}
