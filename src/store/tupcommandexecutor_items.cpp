/***************************************************************************
 *   Project TupiTube Desk                                                 *
 *   Project Contact: info@tupitube.com                                    *
 *   Project Website: http://www.tupitube.com                              * 
 *                                                                         *
 *   Developers:                                                           *
 *   2025:                                                                 *
 *    Utopian Lab Development Team                                         *
 *   2010:                                                                 *
 *    Gustav Gonzalez                                                      *
 *   ---                                                                   *
 *   KTooN's versions:                                                     *
 *   2006:                                                                 *
 *    David Cuadrado                                                       *
 *    Jorge Cuadrado                                                       *
 *   2003:                                                                 *
 *    Fernado Roldan                                                       *
 *    Simena Dinas                                                         *
 *                                                                         *
 *   License:                                                              *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program.  If not, see <http://www.gnu.org/licenses/>. *
 ***************************************************************************/

#include "tupcommandexecutor.h"
#include "tupscene.h"

#include "tuppathitem.h"
#include "tuprectitem.h"
#include "tuplineitem.h"
#include "tupellipseitem.h"
#include "tupitemconverter.h"
#include "tuptweenservice.h"
#include "tupsvg2qt.h"

#include "tupprojectrequest.h"
#include "tuprequestbuilder.h"
#include "tupitemfactory.h"
#include "tupprojectresponse.h"
#include "tupproxyitem.h"
#include "tuptweenerstep.h"
#include "tupitemtweener.h"
#include "tupgraphicobject.h"
#include "tuplayer.h"
#include "tupbackground.h"

#include <QGraphicsItem>
#include <QDomDocument>
#include <algorithm>

namespace
{
    bool isDegeneratePrimitiveCreation(const QString &xml)
    {
        QDomDocument document;
        if (!document.setContent(xml))
            return false;

        const QDomElement root = document.documentElement();
        if (root.tagName() == QStringLiteral("rect")) {
            bool widthOk = false;
            bool heightOk = false;
            const qreal width = root.attribute(QStringLiteral("width")).toDouble(&widthOk);
            const qreal height = root.attribute(QStringLiteral("height")).toDouble(&heightOk);
            return widthOk && heightOk
                && (qFuzzyIsNull(width) || qFuzzyIsNull(height));
        }

        if (root.tagName() == QStringLiteral("ellipse")) {
            bool rxOk = false;
            bool ryOk = false;
            const qreal rx = root.attribute(QStringLiteral("rx")).toDouble(&rxOk);
            const qreal ry = root.attribute(QStringLiteral("ry")).toDouble(&ryOk);
            return rxOk && ryOk
                && (qFuzzyIsNull(rx) || qFuzzyIsNull(ry));
        }

        if (root.tagName() == QStringLiteral("path")) {
            const QString route = root.attribute(QStringLiteral("coords")).trimmed();
            if (route.isEmpty())
                return true;

            QPainterPath path;
            TupSvg2Qt::svgpath2qtpath(route, path);
            return path.elementCount() <= 1;
        }

        return false;
    }

    bool isGraphicObjectSnapshot(const QString &xml)
    {
        QDomDocument document;
        return document.setContent(xml)
            && document.documentElement().tagName() == QStringLiteral("object");
    }
}

bool TupCommandExecutor::createItem(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::createItem()]";
    #endif

    int sceneIndex = response->getSceneIndex();
    int layerIndex = response->getLayerIndex();
    int frameIndex = response->getFrameIndex();
    TupLibraryObject::ObjectType type = response->getItemType();
    QPointF point = response->position();

    TupProject::Mode mode = response->spaceMode();
    QString xml = response->getArg().toString();

    if (response->getMode() == TupProjectResponse::Do
            && type != TupLibraryObject::Svg
            && isDegeneratePrimitiveCreation(xml)) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupCommandExecutor::createItem()] - Rejecting degenerate primitive creation";
        #endif
        return false;
    }

    // Validate indices for FRAMES_MODE
    if (mode == TupProject::FRAMES_MODE && !validateIndices(sceneIndex, layerIndex, frameIndex))
        return true; // Silent skip for invalid indices

    // For background modes, only validate scene
    if (mode != TupProject::FRAMES_MODE && !validateIndices(sceneIndex))
        return true;

    /*
    if (xml.isEmpty()) {
        #ifdef TUP_DEBUG
            qDebug() << "[TupCommandExecutor::createItem()] - Fatal Error: xml content is empty!";
        #endif

        return false;
    }
    */

    TupScene *scene = project->sceneAt(sceneIndex);
    if (scene) {
        if (mode == TupProject::FRAMES_MODE) {
            TupLayer *layer = scene->layerAt(layerIndex);
            if (layer) {
                TupFrame *frame = layer->frameAt(frameIndex);
                if (frame) {
                    if (type == TupLibraryObject::Svg) {
                        if (response->getMode() == TupProjectResponse::Do) {
                            TupSvgItem *svg = frame->createSvgItem(point, xml);
                            if (svg) {
                                // Creation/paste is a new instance, not a restoration.
                                svg->setObjectId(response->getCommandId());
                                response->setItemIndex(frame->svgItemsCount()-1);
                            } else {                            
                                #ifdef TUP_DEBUG
                                    qDebug() << "[TupCommandExecutor::createItem()] - Error: Svg object is invalid!";
                                #endif                            
                                return false;
                            }
                        } else if (response->getMode() == TupProjectResponse::Undo) {
                            // Undo an Add: remove the item that was added
                            frame->removeSvg(response->getItemIndex());
                        } else {
                            // Redo: restore the item
                            frame->restoreSvg();
                        }
                    } else {
                        if (response->getMode() == TupProjectResponse::Do) {
                            TupGraphicObject *createdObject = nullptr;
                            if (isGraphicObjectSnapshot(xml)) {
                                createdObject = frame->insertGraphicObjectFromXml(
                                    response->getItemIndex(), xml);
                            } else {
                                QGraphicsItem *item = frame->createItem(point, xml);
                                if (item)
                                    createdObject = frame->graphicAt(frame->graphicsCount() - 1);
                            }

                            if (createdObject) {
                                const int createdIndex = frame->graphicIndexById(createdObject->objectId());
                                response->setItemIndex(createdIndex);

                                const QString requestedObjectId = response->getObjectId().trimmed();
                                if (!requestedObjectId.isEmpty())
                                    createdObject->setObjectId(requestedObjectId);

                                response->setObjectId(createdObject->objectId());
                            } else {
                                #ifdef TUP_DEBUG
                                    qDebug() << "[TupCommandExecutor::createItem()] - Error: QGraphicsItem object is invalid!";
                                #endif
                                return false;
                            }
                        } else if (response->getMode() == TupProjectResponse::Undo) {
                            // Undo an Add: remove the item that was added
                            int itemIdx = response->getItemIndex();
                            int count = frame->graphicsCount();
                            #ifdef TUP_DEBUG
                                qDebug() << "[TupCommandExecutor::createItem()] - UNDO Add: removing item at index ->" 
                                         << itemIdx << "/ graphics count:" << count;
                            #endif
                            if (itemIdx >= 0 && itemIdx < count) {
                                bool removed = frame->removeGraphic(itemIdx);
                                #ifdef TUP_DEBUG
                                    qDebug() << "[TupCommandExecutor::createItem()] - UNDO Add: removeGraphic returned ->" << removed
                                             << "/ new count:" << frame->graphicsCount();
                                #endif
                            } else {
                                #ifdef TUP_DEBUG
                                    qDebug() << "[TupCommandExecutor::createItem()] - UNDO Add: Invalid index! itemIdx=" 
                                             << itemIdx << " count=" << count;
                                #endif
                            }
                        } else {
                            // Redo: restore the item
                            frame->restoreGraphic();
                        }
                    }

                    response->setFrameState(frame->isEmpty());
                    emit responsed(response);
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::createItem()] - Error: Frame index doesn't exist! -> "
                                 << frameIndex;
                    #endif    
                    return false;
                }
            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[TupCommandExecutor::createItem()] - Error: Layer index doesn't exist! -> "
                             << layerIndex;
                #endif
                return false;
            }
        } else { 
            TupBackground *bg = scene->sceneBackground();
            if (bg) {
                TupFrame *frame = nullptr;
                if (mode == TupProject::VECTOR_STATIC_BG_MODE) {
                    frame = bg->vectorStaticFrame();
                } else if (mode == TupProject::VECTOR_FG_MODE) {
                    frame = bg->vectorForegroundFrame();
                } else if (mode == TupProject::VECTOR_DYNAMIC_BG_MODE) {
                    frame = bg->vectorDynamicFrame();
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::createItem()] - Error: Invalid mode!";
                    #endif    
                    return false;
                }

                if (frame) {
                    if (type == TupLibraryObject::Svg) {
                        if (response->getMode() == TupProjectResponse::Do) {
                            TupSvgItem *svg = frame->createSvgItem(point, xml);
                            if (svg) {
                                // Creation/paste is a new instance, not a restoration.
                                svg->setObjectId(response->getCommandId());
                                response->setItemIndex(frame->indexOf(svg));
                            } else {
                                #ifdef TUP_DEBUG
                                    qDebug() << "[TupCommandExecutor::createItem()] - Error: Svg object is invalid!";
                                #endif    
                                return false;
                            }
                        } else if (response->getMode() == TupProjectResponse::Undo) {
                            // Undo an Add: remove the item that was added
                            frame->removeSvg(response->getItemIndex());
                        } else {
                            // Redo: restore the item
                            frame->restoreSvg();
                        }
                    } else { 
                        if (response->getMode() == TupProjectResponse::Do) {
                            TupGraphicObject *createdObject = nullptr;
                            if (isGraphicObjectSnapshot(xml)) {
                                createdObject = frame->insertGraphicObjectFromXml(
                                    response->getItemIndex(), xml);
                            } else {
                                QGraphicsItem *item = frame->createItem(point, xml);
                                if (item)
                                    createdObject = frame->graphicAt(frame->indexOf(item));
                            }

                            if (createdObject) {
                                const int createdIndex = frame->graphicIndexById(createdObject->objectId());
                                response->setItemIndex(createdIndex);

                                const QString requestedObjectId = response->getObjectId().trimmed();
                                if (!requestedObjectId.isEmpty())
                                    createdObject->setObjectId(requestedObjectId);

                                response->setObjectId(createdObject->objectId());
                            } else {
                                #ifdef TUP_DEBUG
                                    qDebug() << "[TupCommandExecutor::createItem()] - Error: QGraphicsItem object is invalid!";
                                #endif
                                return false;
                            }
                        } else if (response->getMode() == TupProjectResponse::Undo) {
                            // Undo an Add: remove the item that was added
                            frame->removeGraphic(response->getItemIndex());
                        } else {
                            // Redo: restore the item
                            frame->restoreGraphic();
                        }
                    }

                    emit responsed(response);
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::createItem()] - Error: Invalid background frame!";
                    #endif    
                    return false;
                }
            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[TupCommandExecutor::createItem()] - Error: Invalid background data structure!";
                #endif                
                return false;
            }
        }

    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[TupCommandExecutor::createItem()] - Error: Invalid scene index!";
        #endif    
        return false;
    }
    
    return true;
}

bool TupCommandExecutor::removeItem(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::removeItem()] - mode:" << response->getMode();
    #endif    

    int sceneIndex = response->getSceneIndex();
    int layerIndex = response->getLayerIndex();
    int frameIndex = response->getFrameIndex();
    TupLibraryObject::ObjectType type = response->getItemType();
    TupProject::Mode spaceMode = response->spaceMode();
    TupProjectResponse::Mode actionMode = response->getMode();

    // Validate indices - if target doesn't exist, consider it already removed
    if (spaceMode == TupProject::FRAMES_MODE && !validateIndices(sceneIndex, layerIndex, frameIndex))
        return true; // Already removed - not an error

    if (spaceMode != TupProject::FRAMES_MODE && !validateIndices(sceneIndex))
        return true;

    TupScene *scene = project->sceneAt(sceneIndex);

    if (scene) {
        if (spaceMode == TupProject::FRAMES_MODE) {
            TupLayer *layer = scene->layerAt(layerIndex);

            if (layer) {
                TupFrame *frame = layer->frameAt(frameIndex);

                if (frame) {
                    // Handle UNDO mode - restore the item instead of removing
                    if (actionMode == TupProjectResponse::Undo) {
                        #ifdef TUP_DEBUG
                            qDebug() << "[TupCommandExecutor::removeItem()] - UNDO: restoring item";
                        #endif
                        if (type == TupLibraryObject::Svg) {
                            frame->restoreSvg();
                        } else {
                            frame->restoreGraphic();
                        }
                        response->setFrameState(frame->isEmpty());
                        emit responsed(response);
                        return true;
                    }

                    // Handle DO/REDO mode - remove the item
                    if (type == TupLibraryObject::Svg) {
                        frame->removeSvg(response->getItemIndex());

                        response->setFrameState(frame->isEmpty());
                        emit responsed(response);
                        return true;
                    } else {
                        const int itemIndex = resolveItemIndex(frame, response);
                        if (itemIndex < 0) {
                            #ifdef TUP_DEBUG
                                qDebug() << "[TupCommandExecutor::removeItem()] - Error: Object id was not found ->"
                                         << response->getObjectId();
                            #endif
                            return false;
                        }

                        TupGraphicObject *object = frame->graphicAt(itemIndex);
                        if (object) {
                            response->setItemIndex(itemIndex);
                            const QString objectSnapshot = object->toString().trimmed();
                            if (objectSnapshot.isEmpty())
                                return false;

                            response->setArg(objectSnapshot);
                            response->setObjectId(object->objectId());
                            frame->removeGraphic(itemIndex);

                            // if (object->hasTween()) 
                            //     scene->removeTweenObject(layerIndex, object);

                            response->setFrameState(frame->isEmpty());
                            emit responsed(response);
                            return true;
                        } else {
                            #ifdef TUP_DEBUG
                                qDebug() << "[TupCommandExecutor::removeItem()] - Error: Invalid object index (value: "
                                         << response->getItemIndex() << ")";
                            #endif                                
                            return false;
                        }
                    }
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::removeItem()] - Error: Invalid frame index (value: "
                                 << frameIndex << ")";
                    #endif
                    return false;
                }
            }
        } else {
            TupBackground *bg = scene->sceneBackground();
            if (bg) {
                TupFrame *frame = nullptr;
                if (spaceMode == TupProject::VECTOR_STATIC_BG_MODE) {
                    frame = bg->vectorStaticFrame();
                } else if (spaceMode == TupProject::VECTOR_FG_MODE) {
                    frame = bg->vectorForegroundFrame();
                } else if (spaceMode == TupProject::VECTOR_DYNAMIC_BG_MODE) {
                    frame = bg->vectorDynamicFrame();
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::removeItem()] - Error: Invalid mode!";
                    #endif
                    return false;
                }

                if (frame) {
                    // Handle UNDO mode - restore the item
                    if (actionMode == TupProjectResponse::Undo) {
                        if (type == TupLibraryObject::Svg)
                            frame->restoreSvg();
                        else
                            frame->restoreGraphic();
                    } else {
                        // Handle DO/REDO mode - remove the item
                        if (type == TupLibraryObject::Svg) {
                            frame->removeSvg(response->getItemIndex());
                        } else {
                            const int itemIndex = resolveItemIndex(frame, response);
                            if (itemIndex < 0) {
                                #ifdef TUP_DEBUG
                                    qDebug() << "[TupCommandExecutor::removeItem()] - Error: Object id was not found ->"
                                             << response->getObjectId();
                                #endif
                                return false;
                            }
                            TupGraphicObject *object = frame->graphicAt(itemIndex);
                            if (!object)
                                return false;

                            response->setItemIndex(itemIndex);
                            const QString objectSnapshot = object->toString().trimmed();
                            if (objectSnapshot.isEmpty())
                                return false;

                            response->setArg(objectSnapshot);
                            response->setObjectId(object->objectId());
                            frame->removeGraphic(itemIndex);
                        }
                    }

                    emit responsed(response);
                    return true;
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::removeItem()] - Error: Invalid background frame!";
                    #endif
                    return false;
                }
            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[TupCommandExecutor::removeItem()] - Error: Invalid background data structure!";
                #endif
                return false;
            }
        }

    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[TupCommandExecutor::removeItem()] - Error: Invalid scene index!";
        #endif
        return false;
    }
    
    return false;
}

bool TupCommandExecutor::moveItem(TupItemResponse *response)
{    
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::moveItem()]";
    #endif

    int sceneIndex = response->getSceneIndex();
    int layerIndex = response->getLayerIndex();
    int frameIndex = response->getFrameIndex();
    int objectIndex = response->getItemIndex();
    const QString actionArgument = response->getArg().toString().trimmed();
    const QString restorePrefix = QStringLiteral("restore_z:");
    const bool authoritativeZRestore = actionArgument.startsWith(restorePrefix);

    const int action = authoritativeZRestore ? 0 : actionArgument.toInt();

    bool restoreZLevelOk = false;
    const int authoritativeTargetZLevel = authoritativeZRestore
        ? actionArgument.mid(restorePrefix.size()).toInt(&restoreZLevelOk)
        : 0;
    if (authoritativeZRestore && !restoreZLevelOk)
        return false;

    TupLibraryObject::ObjectType type = response->getItemType();
    TupProject::Mode mode = response->spaceMode();

    // Validate indices
    if (mode == TupProject::FRAMES_MODE && !validateIndices(sceneIndex, layerIndex, frameIndex))
        return true; // Silent skip for invalid indices

    if (mode != TupProject::FRAMES_MODE && !validateIndices(sceneIndex))
        return true;
    
    TupScene *scene = project->sceneAt(sceneIndex);
    
    if (scene) {
        TupFrame *frame = nullptr;
        if (mode == TupProject::FRAMES_MODE) {
            TupLayer *layer = scene->layerAt(layerIndex);
            if (layer)
                frame = layer->frameAt(frameIndex);
        } else {
            TupBackground *bg = scene->sceneBackground();
            if (bg) {
                if (mode == TupProject::VECTOR_STATIC_BG_MODE) {
                    frame = bg->vectorStaticFrame();
                } else if (mode == TupProject::VECTOR_FG_MODE) {
                    frame = bg->vectorForegroundFrame();
                } else if (mode == TupProject::VECTOR_DYNAMIC_BG_MODE) {
                    frame = bg->vectorDynamicFrame();
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::moveItem()] - Error: Invalid mode!";
                    #endif
                    return false;
                }
            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[TupCommandExecutor::moveItem()] - Error: Invalid background data structure!";
                #endif
                return false;
            }
        }

        if (!frame) {
            #ifdef TUP_DEBUG
                qDebug() << "[TupCommandExecutor::moveItem()] - Error: Invalid target frame!";
            #endif
            return false;
        }

        if (type != TupLibraryObject::Svg) {
            objectIndex = resolveItemIndex(frame, response);
            if (objectIndex < 0)
                return false;
        }

        if (authoritativeZRestore) {
            if (response->getMode() != TupProjectResponse::Do
                    || type == TupLibraryObject::Svg
                    || response->getObjectId().trimmed().isEmpty()) {
                return false;
            }

            #ifdef TUP_DEBUG
                qDebug() << "[TupCommandExecutor::moveItem()] - Authoritative z-level restore ->"
                         << authoritativeTargetZLevel;
            #endif

            // The action parameter is only needed by restoreItemZLevel() for
            // legacy SVG index recovery. Authoritative restore requests are
            // native-object operations and resolve the target by object_id.
            if (!frame->restoreItemZLevel(
                    type, objectIndex, TupFrame::MoveOneLevelBack,
                    authoritativeTargetZLevel)) {
                return false;
            }
        } else if (response->getMode() == TupProjectResponse::Undo) {
            bool ok = false;
            const int targetZLevel = QString::fromUtf8(response->getData()).toInt(&ok);
            if (!ok) {
                #ifdef TUP_DEBUG
                    qWarning() << "[TupCommandExecutor::moveItem()] - Error: Missing original z-level snapshot";
                #endif
                return false;
            }

            if (!frame->restoreItemZLevel(type, objectIndex, action, targetZLevel))
                return false;
        } else {
            if (response->getMode() == TupProjectResponse::Do) {
                int originalZLevel = -1;
                if (type == TupLibraryObject::Svg) {
                    TupSvgItem *item = frame->svgAt(objectIndex);
                    if (!item)
                        return false;
                    originalZLevel = static_cast<int>(item->zValue());
                } else {
                    TupGraphicObject *object = frame->graphicAt(objectIndex);
                    if (!object)
                        return false;
                    originalZLevel = object->itemZValue();
                }
                response->setData(QByteArray::number(originalZLevel));
            }

            if (!frame->moveItem(type, objectIndex, action))
                return false;
        }

        emit responsed(response);
        return true;
    }

    return false;
}

static TupFrame *groupingFrame(TupScene *scene, TupProject::Mode mode,
                               int layerIndex, int frameIndex)
{
    if (!scene)
        return nullptr;

    if (mode == TupProject::FRAMES_MODE) {
        TupLayer *layer = scene->layerAt(layerIndex);
        return layer ? layer->frameAt(frameIndex) : nullptr;
    }

    TupBackground *bg = scene->sceneBackground();
    if (!bg)
        return nullptr;

    if (mode == TupProject::VECTOR_STATIC_BG_MODE)
        return bg->vectorStaticFrame();
    if (mode == TupProject::VECTOR_FG_MODE)
        return bg->vectorForegroundFrame();
    if (mode == TupProject::VECTOR_DYNAMIC_BG_MODE)
        return bg->vectorDynamicFrame();

    return nullptr;
}

static QStringList groupedObjectIds(const QByteArray &data)
{
    QStringList objectIds;
    const QStringList values = QString::fromUtf8(data).split(
        QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &value : values) {
        const QString objectId = value.trimmed();
        if (!objectId.isEmpty() && !objectIds.contains(objectId))
            objectIds << objectId;
    }
    return objectIds;
}

static QList<int> groupedObjectPositions(TupFrame *frame, const QStringList &objectIds)
{
    QList<int> positions;
    if (!frame || objectIds.isEmpty())
        return positions;

    for (const QString &objectId : objectIds) {
        const int index = frame->graphicIndexById(objectId);
        if (index < 0)
            return QList<int>();
        positions << index;
    }

    std::sort(positions.begin(), positions.end());
    positions.erase(std::unique(positions.begin(), positions.end()), positions.end());
    return positions;
}

static QString groupedPositionsArgument(TupFrame *frame,
                                        const QList<TupGraphicObject *> &objects)
{
    QStringList indexes;
    for (TupGraphicObject *object : objects) {
        if (!object)
            continue;
        const int index = frame->indexOf(object);
        if (index >= 0)
            indexes << QString::number(index);
    }
    return QStringLiteral("(") + indexes.join(QStringLiteral(" , ")) + QStringLiteral(")");
}

static QStringList groupedIds(const QList<TupGraphicObject *> &objects)
{
    QStringList objectIds;
    for (TupGraphicObject *object : objects) {
        if (!object)
            continue;
        const QString objectId = object->objectId().trimmed();
        if (!objectId.isEmpty())
            objectIds << objectId;
    }
    return objectIds;
}

bool TupCommandExecutor::groupItems(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::groupItems()]";
    #endif

    if (!response)
        return false;

    const int sceneIndex = response->getSceneIndex();
    const int layerIndex = response->getLayerIndex();
    const int frameIndex = response->getFrameIndex();
    const TupProject::Mode mode = response->spaceMode();

    if (mode == TupProject::FRAMES_MODE
            && !validateIndices(sceneIndex, layerIndex, frameIndex)) {
        return false;
    }
    if (mode != TupProject::FRAMES_MODE && !validateIndices(sceneIndex))
        return false;

    TupScene *scene = project->sceneAt(sceneIndex);
    TupFrame *frame = groupingFrame(scene, mode, layerIndex, frameIndex);
    if (!frame)
        return false;

    if (response->getMode() == TupProjectResponse::Undo) {
        int groupIndex = response->getItemIndex();
        const QString groupObjectId = response->getObjectId().trimmed();
        if (!groupObjectId.isEmpty())
            groupIndex = frame->graphicIndexById(groupObjectId);
        if (groupIndex < 0)
            return false;

        const QList<TupGraphicObject *> objects = frame->splitGroup(groupIndex);
        if (objects.isEmpty())
            return false;

        response->setItemIndex(groupIndex);
        response->setArg(groupedPositionsArgument(frame, objects));
        response->setData(groupedIds(objects).join(QStringLiteral("\n")).toUtf8());
        emit responsed(response);
        return true;
    }

    QStringList objectIds = groupedObjectIds(response->getData());
    QList<int> positions;

    if (!objectIds.isEmpty()) {
        positions = groupedObjectPositions(frame, objectIds);
        if (positions.size() != objectIds.size())
            return false;
    } else {
        QString strList = response->getArg().toString();
        if (strList.trimmed().isEmpty())
            return false;

        QString::const_iterator itr = strList.constBegin();
        positions = TupSvg2Qt::parseIntList(++itr);
        std::sort(positions.begin(), positions.end());
        positions.erase(std::unique(positions.begin(), positions.end()), positions.end());
        if (positions.size() < 2)
            return false;

        for (int index : positions) {
            TupGraphicObject *object = frame->graphicAt(index);
            if (!object || object->objectId().trimmed().isEmpty())
                return false;
            objectIds << object->objectId().trimmed();
        }
    }

    const int position = positions.first();
    const int resultPosition = frame->createItemGroup(
        position, positions, response->getObjectId());
    if (resultPosition < 0)
        return false;

    TupGraphicObject *groupObject = frame->graphicAt(resultPosition);
    if (!groupObject)
        return false;

    response->setItemIndex(resultPosition);
    response->setObjectId(groupObject->objectId());
    response->setData(objectIds.join(QStringLiteral("\n")).toUtf8());
    emit responsed(response);
    return true;
}

bool TupCommandExecutor::ungroupItems(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::ungroupItems()]";
    #endif

    if (!response)
        return false;

    const int sceneIndex = response->getSceneIndex();
    const int layerIndex = response->getLayerIndex();
    const int frameIndex = response->getFrameIndex();
    const TupProject::Mode mode = response->spaceMode();

    if (mode == TupProject::FRAMES_MODE
            && !validateIndices(sceneIndex, layerIndex, frameIndex)) {
        return false;
    }
    if (mode != TupProject::FRAMES_MODE && !validateIndices(sceneIndex))
        return false;

    TupScene *scene = project->sceneAt(sceneIndex);
    TupFrame *frame = groupingFrame(scene, mode, layerIndex, frameIndex);
    if (!frame)
        return false;

    if (response->getMode() == TupProjectResponse::Undo) {
        const QStringList objectIds = groupedObjectIds(response->getData());
        const QList<int> positions = groupedObjectPositions(frame, objectIds);
        if (positions.size() < 2 || positions.size() != objectIds.size())
            return false;

        const int resultPosition = frame->createItemGroup(
            positions.first(), positions, response->getObjectId());
        if (resultPosition < 0)
            return false;

        TupGraphicObject *groupObject = frame->graphicAt(resultPosition);
        if (!groupObject)
            return false;

        response->setItemIndex(resultPosition);
        response->setObjectId(groupObject->objectId());
        emit responsed(response);
        return true;
    }

    int groupIndex = response->getItemIndex();
    QString groupObjectId = response->getObjectId().trimmed();
    if (!groupObjectId.isEmpty())
        groupIndex = frame->graphicIndexById(groupObjectId);
    if (groupIndex < 0)
        return false;

    TupGraphicObject *groupObject = frame->graphicAt(groupIndex);
    if (!groupObject)
        return false;
    if (groupObjectId.isEmpty()) {
        groupObjectId = groupObject->objectId().trimmed();
        response->setObjectId(groupObjectId);
    }

    const QList<TupGraphicObject *> objects = frame->splitGroup(groupIndex);
    if (objects.isEmpty())
        return false;

    response->setItemIndex(groupIndex);
    response->setArg(groupedPositionsArgument(frame, objects));
    response->setData(groupedIds(objects).join(QStringLiteral("\n")).toUtf8());
    emit responsed(response);
    return true;
}

static TupFrame *conversionFrame(TupScene *scene, TupProject::Mode mode,
                                 int layerIndex, int frameIndex)
{
    if (!scene)
        return nullptr;

    if (mode == TupProject::FRAMES_MODE) {
        TupLayer *layer = scene->layerAt(layerIndex);
        return layer ? layer->frameAt(frameIndex) : nullptr;
    }

    TupBackground *bg = scene->sceneBackground();
    if (!bg)
        return nullptr;

    if (mode == TupProject::VECTOR_STATIC_BG_MODE)
        return bg->vectorStaticFrame();
    if (mode == TupProject::VECTOR_FG_MODE)
        return bg->vectorForegroundFrame();
    if (mode == TupProject::VECTOR_DYNAMIC_BG_MODE)
        return bg->vectorDynamicFrame();

    return nullptr;
}

bool TupCommandExecutor::convertItem(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::convertItem()]";
    #endif

    if (!response)
        return false;

    const QString objectId = response->getObjectId().trimmed();
    if (objectId.isEmpty()) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupCommandExecutor::convertItem()] - Error: object_id is required";
        #endif
        return false;
    }

    if (response->getItemType() == TupLibraryObject::Svg) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupCommandExecutor::convertItem()] - Error: SVG conversion is not supported";
        #endif
        return false;
    }

    const QString target = response->getArg().toString().trimmed().toLower();
    if (target != QStringLiteral("path")) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupCommandExecutor::convertItem()] - Error: Unsupported conversion target ->" << target;
        #endif
        return false;
    }

    const int sceneIndex = response->getSceneIndex();
    const int layerIndex = response->getLayerIndex();
    const int frameIndex = response->getFrameIndex();
    const TupProject::Mode mode = response->spaceMode();

    if (mode == TupProject::FRAMES_MODE && !validateIndices(sceneIndex, layerIndex, frameIndex))
        return false;
    if (mode != TupProject::FRAMES_MODE && !validateIndices(sceneIndex))
        return false;

    TupScene *scene = project->sceneAt(sceneIndex);
    TupFrame *frame = conversionFrame(scene, mode, layerIndex, frameIndex);
    if (!frame) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupCommandExecutor::convertItem()] - Error: Invalid target frame";
        #endif
        return false;
    }

    const int itemIndex = frame->graphicIndexById(objectId);
    if (itemIndex < 0) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupCommandExecutor::convertItem()] - Error: object_id was not found ->" << objectId;
        #endif
        return false;
    }

    response->setItemIndex(itemIndex);
    TupGraphicObject *object = frame->graphicAt(itemIndex);
    if (!object)
        return false;

    QString errorCode;
    bool success = false;

    if (response->getMode() == TupProjectResponse::Undo) {
        if (!response->hasConversionSnapshots())
            return false;
        success = TupItemConverter::applyRepresentation(
            object, response->conversionSourceSnapshot(), &errorCode);
    } else if (response->getMode() == TupProjectResponse::Redo) {
        if (!response->hasConversionSnapshots())
            return false;
        success = TupItemConverter::applyRepresentation(
            object, response->conversionTargetSnapshot(), &errorCode);
    } else {
        const QByteArray authoritativeData = response->getData();
        if (response->external() && !authoritativeData.isEmpty()) {
            const QString sourceSnapshot =
                TupItemConverter::representationSnapshot(object, &errorCode);
            const QString targetSnapshot = QString::fromUtf8(authoritativeData);

            if (!sourceSnapshot.isEmpty()) {
                success = TupItemConverter::applyRepresentation(
                    object, targetSnapshot, &errorCode);
                if (success)
                    response->setConversionSnapshots(sourceSnapshot, targetSnapshot);
            }
        } else {
            TupConversionResult result;
            success = TupItemConverter::convertToPath(object, &result, &errorCode);
            if (success)
                response->setConversionSnapshots(result.sourceRepresentation, result.targetRepresentation);
        }
    }

    if (!success) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupCommandExecutor::convertItem()] - Conversion failed ->" << errorCode;
        #endif
        return false;
    }

    emit responsed(response);
    return true;
}

bool TupCommandExecutor::transformItem(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::transformItem()]";
    #endif

    int sceneIndex = response->getSceneIndex();
    int layerIndex = response->getLayerIndex();
    int frameIndex = response->getFrameIndex();
    int itemIndex = response->getItemIndex();
    TupProject::Mode mode = response->spaceMode();
    TupLibraryObject::ObjectType type = response->getItemType();
    QString xml = response->getArg().toString();

    // Validate indices
    if (mode == TupProject::FRAMES_MODE && !validateIndices(sceneIndex, layerIndex, frameIndex))
        return true; // Silent skip for invalid indices

    if (mode != TupProject::FRAMES_MODE && !validateIndices(sceneIndex))
        return true;

    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::transformItem()] - xml -> " << xml;
    #endif

    TupScene *scene = project->sceneAt(sceneIndex);
    if (scene) {
        if (mode == TupProject::FRAMES_MODE) {
            TupLayer *layer = scene->layerAt(layerIndex);
            if (layer) {
                TupFrame *frame = layer->frameAt(frameIndex);
                if (frame) {
                    if (type != TupLibraryObject::Svg) {
                        itemIndex = resolveItemIndex(frame, response);
                        if (itemIndex < 0)
                            return false;
                    }

                    QGraphicsItem *item;
                    if (type == TupLibraryObject::Svg)
                        item = frame->svgAt(itemIndex);
                    else
                        item = frame->item(itemIndex);

                    if (item) {
                        if (response->getMode() == TupProjectResponse::Do)
                            frame->storeItemTransformation(type, itemIndex, xml);

                        if (response->getMode() == TupProjectResponse::Undo)
                            frame->undoTransformation(type, itemIndex);

                        if (response->getMode() == TupProjectResponse::Redo)
                            frame->redoTransformation(type, itemIndex);

                        response->setArg(xml);
                        emit responsed(response);
                    
                        return true;
                    } 
                }
            }
        } else {
            TupBackground *bg = scene->sceneBackground();
            if (bg) {
                TupFrame *frame = nullptr;
                if (mode == TupProject::VECTOR_STATIC_BG_MODE) {
                    frame = bg->vectorStaticFrame();
                } else if (mode == TupProject::VECTOR_FG_MODE) {
                    frame = bg->vectorForegroundFrame();
                } else if (mode == TupProject::VECTOR_DYNAMIC_BG_MODE) {
                    frame = bg->vectorDynamicFrame();
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::transformItem()] - Error: Invalid spaceMode!";
                    #endif
                    return false;
                }

                if (frame) {
                    if (type != TupLibraryObject::Svg) {
                        itemIndex = resolveItemIndex(frame, response);
                        if (itemIndex < 0)
                            return false;
                    }

                    QGraphicsItem *item;
                    if (type == TupLibraryObject::Svg)
                        item = frame->svgAt(itemIndex);
                    else
                        item = frame->item(itemIndex);

                    if (item) {
                        if (response->getMode() == TupProjectResponse::Do)
                            frame->storeItemTransformation(type, itemIndex, xml);

                        if (response->getMode() == TupProjectResponse::Undo)
                            frame->undoTransformation(type, itemIndex);

                        if (response->getMode() == TupProjectResponse::Redo)
                            frame->redoTransformation(type, itemIndex);

                        response->setArg(xml);
                        emit responsed(response);

                        return true;
                    } else {
                        #ifdef TUP_DEBUG
                            qDebug() << "[TupCommandExecutor::transformItem()] - Error: Invalid item index!";
                        #endif
                        return false;
                    }
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::transformItem()] - Error: Invalid background frame!";
                    #endif
                    return false;
                }
            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[TupCommandExecutor::transformItem()] - Error: Invalid background data structure!";
                #endif
                return false;
            }
        }
    }
    
    return false;
}

// Nodes Edition

bool TupCommandExecutor::setPathItem(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::setPathItem()]";
        qDebug() << response->getArg().toString();
    #endif
    
    int sceneIndex = response->getSceneIndex();
    int layerIndex = response->getLayerIndex();
    int frameIndex = response->getFrameIndex();
    int itemIndex = response->getItemIndex();
    TupProject::Mode mode = response->spaceMode();
    QString route = response->getArg().toString();
    TupScene *scene = project->sceneAt(sceneIndex);
    
    if (scene) {
        if (mode == TupProject::FRAMES_MODE) {
            TupLayer *layer = scene->layerAt(layerIndex);
            if (layer) {
                TupFrame *frame = layer->frameAt(frameIndex);
                if (frame) {
                    itemIndex = resolveItemIndex(frame, response);
                    if (itemIndex < 0)
                        return false;

                    TupPathItem *item = qgraphicsitem_cast<TupPathItem *>(frame->item(itemIndex));
                    if (item) {
                        if (response->getMode() == TupProjectResponse::Do) {
                            const QString currentRoute = item->pathToString();
                            QString sourceRoute = currentRoute;
                            const QString suppliedSource = QString::fromUtf8(response->getData());

                            // NodesTool edits the live path before submitting the command.
                            // If the model already equals the requested target, use the
                            // producer's pre-edit snapshot. Otherwise the current model is
                            // authoritative and is the correct source snapshot.
                            if (currentRoute == route && !suppliedSource.isEmpty())
                                sourceRoute = suppliedSource;

                            response->setState(sourceRoute);
                            item->setPathFromString(route);
                        }

                        if (response->getMode() == TupProjectResponse::Redo) {
                            QPainterPath path;
                            TupSvg2Qt::svgpath2qtpath(route, path);
                            item->setPath(path);
                        }

                        if (response->getMode() == TupProjectResponse::Undo) {
                            const QString sourceRoute = response->getState();
                            if (sourceRoute.isEmpty())
                                return false;

                            QPainterPath path;
                            TupSvg2Qt::svgpath2qtpath(sourceRoute, path);
                            item->setPath(path);
                        }

                        emit responsed(response);
                        return true;
                    } else {
                        #ifdef TUP_DEBUG
                            qDebug() << "[TupCommandExecutor::setPathItem()] - Invalid path item at index -> "
                                     << itemIndex;
                        #endif
                        return false;
                    }
                }
            }
        } else {
            TupBackground *bg = scene->sceneBackground();
            if (bg) {
                TupFrame *frame = nullptr;
                if (mode == TupProject::VECTOR_STATIC_BG_MODE) {
                    frame = bg->vectorStaticFrame();
                } else if (mode == TupProject::VECTOR_FG_MODE) {
                    frame = bg->vectorForegroundFrame();
                } else if (mode == TupProject::VECTOR_DYNAMIC_BG_MODE) {
                    frame = bg->vectorDynamicFrame();
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::setPathItem()] - Error: Invalid mode!";
                    #endif
                    return false;
                }

                if (frame) {
                    itemIndex = resolveItemIndex(frame, response);
                    if (itemIndex < 0)
                        return false;

                    TupPathItem *item = qgraphicsitem_cast<TupPathItem *>(frame->item(itemIndex));
                    if (item) {
                        if (response->getMode() == TupProjectResponse::Do) {
                            const QString currentRoute = item->pathToString();
                            QString sourceRoute = currentRoute;
                            const QString suppliedSource = QString::fromUtf8(response->getData());

                            // NodesTool edits the live path before submitting the command.
                            // If the model already equals the requested target, use the
                            // producer's pre-edit snapshot. Otherwise the current model is
                            // authoritative and is the correct source snapshot.
                            if (currentRoute == route && !suppliedSource.isEmpty())
                                sourceRoute = suppliedSource;

                            response->setState(sourceRoute);
                            item->setPathFromString(route);
                        }

                        if (response->getMode() == TupProjectResponse::Redo) {
                            QPainterPath path;
                            TupSvg2Qt::svgpath2qtpath(route, path);
                            item->setPath(path);
                        }

                        if (response->getMode() == TupProjectResponse::Undo) {
                            const QString sourceRoute = response->getState();
                            if (sourceRoute.isEmpty())
                                return false;

                            QPainterPath path;
                            TupSvg2Qt::svgpath2qtpath(sourceRoute, path);
                            item->setPath(path);
                        }

                        emit responsed(response);
                        return true;
                    } else {
                        #ifdef TUP_DEBUG
                            qDebug() << "[TupCommandExecutor::setPathItem()] - Invalid path item at index -> "
                                     << itemIndex;
                        #endif
                        return false;
                    }
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::setPathItem()] - Error: Invalid background frame!";
                    #endif
                    return false;
                }

            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[TupCommandExecutor::setPathItem()] - Error: Invalid background data structure!";
                #endif
                return false;
            }
        }
    }

    return false;
}

static int tweenIndexByIdAndType(const QList<TupItemTweener *> &tweens,
                                 const QString &tweenId,
                                 TupItemTweener::Type type)
{
    for (int i = 0; i < tweens.count(); ++i) {
        TupItemTweener *tween = tweens.at(i);
        if (tween && tween->tweenId() == tweenId && tween->getType() == type)
            return i;
    }

    return -1;
}

static QString tweenSnapshot(TupItemTweener *tween)
{
    if (!tween)
        return QString();

    QDomDocument document;
    document.appendChild(tween->toXml(document));
    return document.toString(0);
}

static QString updateMotionTweenSnapshot(const QString &sourceXml,
                                         const QString &route,
                                         const QDomElement &payloadRoot,
                                         bool semanticPayload,
                                         QString *error)
{
    QDomDocument sourceDocument;
    if (!sourceDocument.setContent(sourceXml)) {
        if (error)
            *error = QStringLiteral("Invalid source tween snapshot");
        return QString();
    }

    QDomElement root = sourceDocument.documentElement();
    if (root.tagName() != QStringLiteral("tweening")
            || root.attribute(QStringLiteral("type")).toInt() != TupItemTweener::Motion) {
        if (error)
            *error = QStringLiteral("UpdateTweenPath requires a Motion tween snapshot");
        return QString();
    }

    root.setAttribute(QStringLiteral("coords"), route);

    if (semanticPayload) {
        root.setAttribute(QStringLiteral("frames"), payloadRoot.attribute(QStringLiteral("frames")));
        root.setAttribute(QStringLiteral("intervals"), payloadRoot.attribute(QStringLiteral("intervals")));

        while (!root.firstChild().isNull())
            root.removeChild(root.firstChild());

        QDomElement step = payloadRoot.firstChildElement(QStringLiteral("step"));
        while (!step.isNull()) {
            root.appendChild(sourceDocument.importNode(step, true));
            step = step.nextSiblingElement(QStringLiteral("step"));
        }
    }

    return sourceDocument.toString(0);
}

static bool graphicHasTween(const TupGraphicObject *object, const QString &tweenId)
{
    if (!object || tweenId.isEmpty())
        return false;

    const QList<TupItemTweener *> tweens = object->tweensList();
    for (TupItemTweener *tween : tweens) {
        if (tween && tween->tweenId() == tweenId)
            return true;
    }

    return false;
}

static bool svgHasTween(const TupSvgItem *item, const QString &tweenId)
{
    if (!item || tweenId.isEmpty())
        return false;

    const QList<TupItemTweener *> tweens = item->tweensList();
    for (TupItemTweener *tween : tweens) {
        if (tween && tween->tweenId() == tweenId)
            return true;
    }

    return false;
}

static bool resolveTweenItemByIdentity(TupScene *scene,
                                       TupFrame *preferredFrame,
                                       TupLibraryObject::ObjectType type,
                                       const QString &objectId,
                                       const QString &tweenId,
                                       TupFrame **resolvedFrame,
                                       int *resolvedIndex)
{
    if (!scene || !resolvedFrame || !resolvedIndex || objectId.trimmed().isEmpty())
        return false;

    TupFrame *firstMatchFrame = nullptr;
    int firstMatchIndex = -1;

    auto inspectFrame = [&](TupFrame *candidateFrame) -> bool {
        if (!candidateFrame)
            return false;

        if (type == TupLibraryObject::Item) {
            const int index = candidateFrame->graphicIndexById(objectId);
            if (index < 0)
                return false;

            TupGraphicObject *candidateObject = candidateFrame->graphicAt(index);
            if (!candidateObject)
                return false;

            if (firstMatchIndex < 0) {
                firstMatchFrame = candidateFrame;
                firstMatchIndex = index;
            }

            return tweenId.isEmpty() || graphicHasTween(candidateObject, tweenId);
        }

        if (type == TupLibraryObject::Svg) {
            const int index = candidateFrame->svgIndexById(objectId);
            if (index < 0)
                return false;

            TupSvgItem *candidateSvg = candidateFrame->svgAt(index);
            if (!candidateSvg)
                return false;

            if (firstMatchIndex < 0) {
                firstMatchFrame = candidateFrame;
                firstMatchIndex = index;
            }

            return tweenId.isEmpty() || svgHasTween(candidateSvg, tweenId);
        }

        return false;
    };

    if (inspectFrame(preferredFrame)) {
        *resolvedFrame = preferredFrame;
        *resolvedIndex = (type == TupLibraryObject::Item)
            ? preferredFrame->graphicIndexById(objectId)
            : preferredFrame->svgIndexById(objectId);
        return *resolvedIndex >= 0;
    }

    for (int layerPos = 0; layerPos < scene->layersCount(); ++layerPos) {
        TupLayer *candidateLayer = scene->layerAt(layerPos);
        if (!candidateLayer)
            continue;

        for (int framePos = 0; framePos < candidateLayer->framesCount(); ++framePos) {
            TupFrame *candidateFrame = candidateLayer->frameAt(framePos);
            if (candidateFrame == preferredFrame)
                continue;

            if (inspectFrame(candidateFrame)) {
                *resolvedFrame = candidateFrame;
                *resolvedIndex = (type == TupLibraryObject::Item)
                    ? candidateFrame->graphicIndexById(objectId)
                    : candidateFrame->svgIndexById(objectId);
                return *resolvedIndex >= 0;
            }
        }
    }

    if (firstMatchFrame && firstMatchIndex >= 0) {
        *resolvedFrame = firstMatchFrame;
        *resolvedIndex = firstMatchIndex;
        return true;
    }

    return false;
}

bool TupCommandExecutor::setTween(TupItemResponse *response)
{
    if (!response || !validateIndices(response->getSceneIndex(),
                                      response->getLayerIndex(), response->getFrameIndex()))
        return false;

    TupScene *scene = project->sceneAt(response->getSceneIndex());
    TupLayer *layer = scene ? scene->layerAt(response->getLayerIndex()) : nullptr;
    TupFrame *targetFrame = layer ? layer->frameAt(response->getFrameIndex()) : nullptr;
    TupFrame *frame = targetFrame;
    if (!scene || !targetFrame)
        return false;

    const bool native = response->getItemType() == TupLibraryObject::Item;
    if (!native && response->getItemType() != TupLibraryObject::Svg)
        return false;
    QString requestedTweenId;
    QDomDocument tweenDocument;
    if (tweenDocument.setContent(response->getArg().toString()))
        requestedTweenId = tweenDocument.documentElement().attribute(QStringLiteral("tween_id")).trimmed();

    int itemIndex = resolveItemIndex(frame, response);
    if (itemIndex < 0) {
        TupFrame *resolvedFrame = nullptr;
        int resolvedIndex = -1;
        if (resolveTweenItemByIdentity(scene, targetFrame,
                                       response->getItemType(),
                                       response->getObjectId().trimmed(),
                                       requestedTweenId,
                                       &resolvedFrame, &resolvedIndex)) {
            frame = resolvedFrame;
            itemIndex = resolvedIndex;
            response->setItemIndex(itemIndex);
        }
    }

    if (itemIndex < 0)
        return false;

    TupGraphicObject *object = nullptr;
    TupSvgItem *svg = nullptr;
    if (native) {
        object = frame->graphicAt(itemIndex);
        if (!object)
            return false;
    } else {
        svg = frame->svgAt(itemIndex);
        if (!svg)
            return false;

        if (!requestedTweenId.isEmpty()) {
            TupFrame *sourceFrame = svg->frame();
            const int sourceIndex = sourceFrame ? sourceFrame->indexOf(svg) : -1;
            if (sourceFrame && targetFrame && sourceFrame != targetFrame && sourceIndex >= 0
                    && svg->tweenById(requestedTweenId)) {
                TupSvgItem *relocatedItem = nullptr;
                QString relocatedLabel;
                int sourceZLevel = -1;
                if (!sourceFrame->takeSvgItemForRelocation(sourceIndex, &relocatedItem,
                                                           &relocatedLabel, &sourceZLevel)
                        || relocatedItem != svg) {
                    return false;
                }

                const int targetPosition = qMin(sourceIndex, targetFrame->svgItemsCount());
                if (!targetFrame->insertSvgItemForRelocation(targetPosition, relocatedItem,
                                                       relocatedLabel, sourceZLevel)) {
                    if (!sourceFrame->insertSvgItemForRelocation(sourceIndex, relocatedItem,
                                                                  relocatedLabel, sourceZLevel)) {
                        return false;
                    }
                    return false;
                }

                frame = targetFrame;
                const int relocatedIndex = frame->svgIndexById(relocatedItem->objectId());
                if (relocatedIndex < 0)
                    return false;

                itemIndex = relocatedIndex;
                response->setItemIndex(itemIndex);
                svg = frame->svgAt(itemIndex);
                if (!svg)
                    return false;
            } else if (targetFrame) {
                frame = targetFrame;
                const int targetIndex = frame->svgIndexById(svg->objectId());
                if (targetIndex >= 0) {
                    itemIndex = targetIndex;
                    response->setItemIndex(itemIndex);
                    svg = frame->svgAt(itemIndex);
                    if (!svg)
                        return false;
                }
            }
        }
    }

    static const QString absent = QStringLiteral("<tween_absent/>");
    const bool undo = response->getMode() == TupProjectResponse::Undo;
    const QString requestedXml = undo ? response->getState() : response->getArg().toString();
    if (requestedXml.trimmed().isEmpty())
        return false;

    const bool restoringAbsence = requestedXml == absent;
    QString targetId;
    TupItemTweener *replacement = nullptr;
    if (restoringAbsence) {
        // Only a previously captured creation can be removed this way.
        QDomDocument original;
        const QString originalXml = undo ? response->getArg().toString()
            : QString::fromUtf8(response->getData());
        if (!original.setContent(originalXml)
                || original.documentElement().tagName() != QStringLiteral("tweening"))
            return false;
        targetId = original.documentElement().attribute(QStringLiteral("tween_id")).trimmed();
    } else {
        QDomDocument targetDocument;
        if (!targetDocument.setContent(requestedXml)
                || targetDocument.documentElement().tagName() != QStringLiteral("tweening"))
            return false;
        replacement = new TupItemTweener();
        replacement->fromXml(requestedXml);
        // Historical Undo/Redo snapshots must be restored exactly as captured.
        if (response->getMode() == TupProjectResponse::Do
                && !replacement->hasValidParameters()) {
            delete replacement;
            return false;
        }
        targetId = replacement->tweenId().trimmed();
    }
    if (targetId.isEmpty()) {
        delete replacement;
        return false;
    }

    const QList<TupItemTweener *> existing = native ? object->tweensList() : svg->tweensList();
    int previousIndex = -1;
    for (int i = 0; i < existing.size(); ++i) {
        if (existing.at(i) && (existing.at(i)->tweenId() == targetId
                || (!restoringAbsence && existing.at(i)->getType() == replacement->getType()))) {
            previousIndex = i;
            break;
        }
    }

    if (response->getMode() == TupProjectResponse::Do) {
        // Capture before overwriting; this survives the optimistic client
        // execution and the authoritative server's rollback path.
        const QString previousSnapshot = previousIndex < 0
            ? absent : tweenSnapshot(existing.at(previousIndex));
        if (previousSnapshot.trimmed().isEmpty()) {
            delete replacement;
            return false;
        }
        response->setState(previousSnapshot);
    }

    if (restoringAbsence) {
        if (previousIndex < 0 || existing.at(previousIndex)->tweenId() != targetId)
            return false;
        if (native) {
            object->removeTween(previousIndex);
            if (object->tweensList().isEmpty())
                scene->removeTweenObject(response->getLayerIndex(), object);
        } else {
            svg->removeTween(previousIndex);
            if (svg->tweensList().isEmpty())
                scene->removeTweenObject(response->getLayerIndex(), svg);
        }
    } else {
        if (TupItemTweener *sceneTween = scene->tweenById(targetId)) {
            if (sceneTween->getType() != replacement->getType()
                    || previousIndex < 0 || sceneTween != existing.at(previousIndex)) {
                delete replacement;
                return false;
            }
        }
        replacement->setZLevel(itemIndex);
        if (native) {
            object->addTween(replacement);
            scene->addTweenObject(response->getLayerIndex(), object);
        } else {
            svg->addTween(replacement);
            scene->addTweenObject(response->getLayerIndex(), svg);
        }
    }

    emit responsed(response);
    return true;
}


bool TupCommandExecutor::applyMotionTween(TupItemResponse *response)
{
    if (!response
            || (response->getItemType() != TupLibraryObject::Item
                && response->getItemType() != TupLibraryObject::Svg)
            || response->getObjectId().trimmed().isEmpty()
            || !validateIndices(response->getSceneIndex()))
        return false;
    TupScene *scene = project->sceneAt(response->getSceneIndex());
    if (!scene)
        return false;
    QString error;
    bool success = false;
    if (response->getMode() == TupProjectResponse::Undo
            || response->getMode() == TupProjectResponse::Redo) {
        QString source, target;
        if (!TupTweenService::unpackSnapshots(response->getState(), &source, &target))
            return false;
        success = TupTweenService::restoreMotionTweenSnapshot(
            scene, response->getMode() == TupProjectResponse::Undo ? source : target, &error);
    } else if (response->external() && !response->getData().isEmpty()) {
        success = TupTweenService::restoreMotionTweenSnapshot(
            scene, QString::fromUtf8(response->getData()), &error);
    } else {
        TupTweenService::Result result = TupTweenService::applyMotionTween(
            scene, response->getArg().toString());
        success = result.success;
        error = result.error;
        if (success) {
            const QString packed = TupTweenService::packSnapshots(
                result.sourceSnapshot, result.targetSnapshot);
            if (packed.isEmpty()) {
                TupTweenService::restoreMotionTweenSnapshot(scene, result.sourceSnapshot, &error);
                return false;
            }
            response->setState(packed);
        }
    }
    if (!success) {
        qWarning() << "[TupCommandExecutor::applyMotionTween()]" << error;
        return false;
    }
    emit responsed(response);
    return true;
}

bool TupCommandExecutor::rebaseTween(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::rebaseTween()]";
        SHOW_VAR(response)
    #endif

    if (!response || response->getItemType() != TupLibraryObject::Item)
        return false;

    const QString objectId = response->getObjectId().trimmed();
    if (objectId.isEmpty()) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupCommandExecutor::rebaseTween()] - Native RebaseTween requires object_id";
        #endif
        return false;
    }

    const int sceneIndex = response->getSceneIndex();
    if (!validateIndices(sceneIndex))
        return false;

    TupScene *scene = project->sceneAt(sceneIndex);
    if (!scene)
        return false;

    QString sourceSnapshot;
    QString targetSnapshot;
    QString error;
    bool success = false;

    if (response->getMode() == TupProjectResponse::Undo
            || response->getMode() == TupProjectResponse::Redo) {
        if (!TupTweenService::unpackSnapshots(response->getState(),
                                              &sourceSnapshot, &targetSnapshot)) {
            return false;
        }

        const QString &snapshot = response->getMode() == TupProjectResponse::Undo
                ? sourceSnapshot : targetSnapshot;
        success = TupTweenService::restoreMotionTweenSnapshot(scene, snapshot, &error);
    } else if (response->external() && !response->getData().trimmed().isEmpty()) {
        // Collaborative authoritative-result events carry the exact resulting
        // snapshot. Never recompute a rebase on remote clients or for an
        // authoritative restore command.
        const QString authoritativeSnapshot = QString::fromUtf8(response->getData());
        success = TupTweenService::restoreMotionTweenSnapshot(
            scene, authoritativeSnapshot, &error);
    } else {
        TupTweenService::Result result = TupTweenService::rebaseMotionTween(
                    scene, response->getArg().toString());
        success = result.success;
        error = result.error;
        if (success) {
            const QString state = TupTweenService::packSnapshots(
                        result.sourceSnapshot, result.targetSnapshot);
            if (state.isEmpty())
                return false;
            response->setState(state);
        }
    }

    if (!success) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupCommandExecutor::rebaseTween()] - Rebase failed ->" << error;
        #endif
        return false;
    }

    // Resolve the response location from the logical tween after applying or
    // restoring the snapshot. This reports the source frame on Undo and the
    // target frame on Do/Redo without computing an inverse operation.
    QDomDocument payloadDocument;
    if (payloadDocument.setContent(response->getArg().toString())) {
        const QString tweenId = payloadDocument.documentElement()
                .attribute(QStringLiteral("tween_id")).trimmed();
        TupItemTweener *currentTween = scene->tweenById(tweenId);
        if (currentTween) {
            response->setLayerIndex(currentTween->getInitLayer());
            response->setFrameIndex(currentTween->getInitFrame());
        }
    }

    emit responsed(response);
    return true;
}

bool TupCommandExecutor::removeTween(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::removeTween()]";
        SHOW_VAR(response)
    #endif

    if (!response)
        return false;

    const int sceneIndex = response->getSceneIndex();
    const int layerIndex = response->getLayerIndex();
    const int frameIndex = response->getFrameIndex();
    const TupLibraryObject::ObjectType itemType = response->getItemType();
    int itemIndex = response->getItemIndex();
    const QString tweenId = response->getArg().toString().trimmed();

    bool typeOk = false;
    const int tweenTypeValue = QString::fromUtf8(response->getData()).toInt(&typeOk);
    if (tweenId.isEmpty() || !typeOk) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupCommandExecutor::removeTween()] - Invalid tween identity ->"
                       << tweenId << response->getData();
        #endif
        return false;
    }
    const TupItemTweener::Type tweenType = static_cast<TupItemTweener::Type>(tweenTypeValue);

    if (!validateIndices(sceneIndex, layerIndex, frameIndex))
        return false;

    TupScene *scene = project->sceneAt(sceneIndex);
    TupLayer *layer = scene ? scene->layerAt(layerIndex) : nullptr;
    TupFrame *frame = layer ? layer->frameAt(frameIndex) : nullptr;
    if (!scene || !layer || !frame)
        return false;

    if (itemType == TupLibraryObject::Item) {
        const QString objectId = response->getObjectId().trimmed();
        if (objectId.isEmpty()) {
            #ifdef TUP_DEBUG
                qWarning() << "[TupCommandExecutor::removeTween()] - Native tween removal requires object_id";
            #endif
            return false;
        }

        itemIndex = resolveItemIndex(frame, response);
        if (itemIndex < 0) {
            TupFrame *resolvedFrame = nullptr;
            int resolvedIndex = -1;
            if (resolveTweenItemByIdentity(scene, frame, itemType, objectId, tweenId,
                                           &resolvedFrame, &resolvedIndex)) {
                frame = resolvedFrame;
                itemIndex = resolvedIndex;
                response->setItemIndex(itemIndex);
            }
        }
        if (itemIndex < 0)
            return false;

        TupGraphicObject *object = frame->graphicAt(itemIndex);
        if (!object)
            return false;

        const int effectiveLayerIndex = frame->parentLayer()
            ? frame->parentLayer()->layerIndex() : layerIndex;

        if (response->getMode() == TupProjectResponse::Undo) {
            const QString xml = response->getState();
            if (xml.isEmpty())
                return false;

            TupItemTweener *tween = new TupItemTweener();
            tween->fromXml(xml);
            if (tween->tweenId() != tweenId || tween->getType() != tweenType) {
                delete tween;
                return false;
            }

            tween->setZLevel(itemIndex);
            object->addTween(tween);
            scene->addTweenObject(effectiveLayerIndex, object);
        } else {
            QList<TupItemTweener *> tweens = object->tweensList();
            const int tweenIndex = tweenIndexByIdAndType(tweens, tweenId, tweenType);
            if (tweenIndex < 0)
                return false;

            if (response->getMode() == TupProjectResponse::Do) {
                const QString xml = tweenSnapshot(tweens.at(tweenIndex));
                if (xml.isEmpty())
                    return false;
                response->setState(xml);
            }

            object->removeTween(tweenIndex);
            if (object->tweensList().isEmpty())
                scene->removeTweenObject(effectiveLayerIndex, object);
        }
    } else if (itemType == TupLibraryObject::Svg) {
        itemIndex = resolveItemIndex(frame, response);
        if (itemIndex < 0) {
            TupFrame *resolvedFrame = nullptr;
            int resolvedIndex = -1;
            if (resolveTweenItemByIdentity(scene, frame, itemType,
                                           response->getObjectId().trimmed(),
                                           tweenId, &resolvedFrame, &resolvedIndex)) {
                frame = resolvedFrame;
                itemIndex = resolvedIndex;
                response->setItemIndex(itemIndex);
            }
        }
        if (itemIndex < 0)
            return false;
        TupSvgItem *svg = frame->svgAt(itemIndex);
        if (!svg)
            return false;

        const int effectiveLayerIndex = frame->parentLayer()
                ? frame->parentLayer()->layerIndex() : layerIndex;

        if (response->getMode() == TupProjectResponse::Undo) {
            const QString xml = response->getState();
            if (xml.isEmpty())
                return false;

            TupItemTweener *tween = new TupItemTweener();
            tween->fromXml(xml);
            if (tween->tweenId() != tweenId || tween->getType() != tweenType) {
                delete tween;
                return false;
            }

            tween->setZLevel(itemIndex);
            svg->addTween(tween);
            scene->addTweenObject(effectiveLayerIndex, svg);
        } else {
            QList<TupItemTweener *> tweens = svg->tweensList();
            const int tweenIndex = tweenIndexByIdAndType(tweens, tweenId, tweenType);
            if (tweenIndex < 0)
                return false;

            if (response->getMode() == TupProjectResponse::Do) {
                const QString xml = tweenSnapshot(tweens.at(tweenIndex));
                if (xml.isEmpty())
                    return false;
                response->setState(xml);
            }

            svg->removeTween(tweenIndex);
            if (svg->tweensList().isEmpty())
                scene->removeTweenObject(effectiveLayerIndex, svg);
        }
    } else {
        return false;
    }

    emit responsed(response);
    return true;
}

bool TupCommandExecutor::updateTweenPath(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::updateTweenPath()]";
        SHOW_VAR(response)
    #endif

    if (!response)
        return false;

    QDomDocument payloadDocument;
    const bool semanticPayload = payloadDocument.setContent(response->getArg().toString())
        && payloadDocument.documentElement().tagName() == QStringLiteral("tween_path_update");

    const QDomElement payload = payloadDocument.documentElement();
    const QString tweenId = semanticPayload
        ? payload.attribute(QStringLiteral("tween_id")).trimmed()
        : QString();
    const QString route = semanticPayload
        ? payload.attribute(QStringLiteral("coords"))
        : response->getArg().toString();
    if (route.trimmed().isEmpty())
        return false;
    if (semanticPayload && tweenId.isEmpty())
        return false;

    const int sceneIndex = response->getSceneIndex();
    const int layerIndex = response->getLayerIndex();
    const int frameIndex = response->getFrameIndex();
    if (!validateIndices(sceneIndex, layerIndex, frameIndex))
        return false;

    TupScene *scene = project->sceneAt(sceneIndex);
    TupLayer *layer = scene ? scene->layerAt(layerIndex) : nullptr;
    TupFrame *frame = layer ? layer->frameAt(frameIndex) : nullptr;
    if (!scene || !layer || !frame)
        return false;

    if (response->getItemType() == TupLibraryObject::Svg) {
        TupFrame *resolvedFrame = frame;
        int itemIndex = resolveItemIndex(resolvedFrame, response);
        if (itemIndex < 0) {
            TupFrame *fallbackFrame = nullptr;
            int fallbackIndex = -1;
            if (resolveTweenItemByIdentity(scene, frame, response->getItemType(),
                                           response->getObjectId().trimmed(), tweenId,
                                           &fallbackFrame, &fallbackIndex)) {
                resolvedFrame = fallbackFrame;
                itemIndex = fallbackIndex;
            }
        }

        if (itemIndex < 0)
            return false;

        response->setItemIndex(itemIndex);

        TupSvgItem *svg = resolvedFrame->svgAt(itemIndex);
        if (!svg)
            return false;

        if (response->getObjectId().trimmed().isEmpty()
                && !svg->objectId().trimmed().isEmpty()) {
            response->setObjectId(svg->objectId());
        }

        const QList<TupItemTweener *> tweens = svg->tweensList();
        int tweenIndex = -1;
        if (!tweenId.isEmpty())
            tweenIndex = tweenIndexByIdAndType(tweens, tweenId, TupItemTweener::Motion);
        if (tweenIndex < 0) {
            for (int i = 0; i < tweens.count(); ++i) {
                TupItemTweener *candidate = tweens.at(i);
                if (candidate && candidate->getType() == TupItemTweener::Motion) {
                    tweenIndex = i;
                    break;
                }
            }
        }

        if (tweenIndex < 0)
            return false;

        TupItemTweener *currentTween = tweens.at(tweenIndex);
        const QString sourceSnapshot = tweenSnapshot(currentTween);
        if (sourceSnapshot.trimmed().isEmpty())
            return false;

        QString targetSnapshot;
        if (response->getMode() == TupProjectResponse::Undo
                || response->getMode() == TupProjectResponse::Redo) {
            QString sourceState;
            QString targetState;
            if (!TupTweenService::unpackSnapshots(
                    response->getState(), &sourceState, &targetState)) {
                return false;
            }

            targetSnapshot = response->getMode() == TupProjectResponse::Undo
                ? sourceState : targetState;
        } else if (response->external() && !response->getData().trimmed().isEmpty()) {
            targetSnapshot = QString::fromUtf8(response->getData());
        } else {
            QString updateError;
            targetSnapshot = updateMotionTweenSnapshot(
                sourceSnapshot, route, payload, semanticPayload, &updateError);
            if (targetSnapshot.trimmed().isEmpty()) {
                #ifdef TUP_DEBUG
                    qWarning() << "[TupCommandExecutor::updateTweenPath()] - SVG update failed ->"
                               << updateError;
                #endif
                return false;
            }

            const QString packedState = TupTweenService::packSnapshots(
                sourceSnapshot, targetSnapshot);
            if (packedState.trimmed().isEmpty())
                return false;
            response->setState(packedState);
            response->setData(targetSnapshot.toUtf8());
        }

        TupItemTweener *replacement = new TupItemTweener();
        replacement->fromXml(targetSnapshot);
        if (replacement->getType() != TupItemTweener::Motion) {
            delete replacement;
            return false;
        }

        replacement->setZLevel(itemIndex);
        svg->addTween(replacement);

        const int effectiveLayerIndex = resolvedFrame->parentLayer()
            ? resolvedFrame->parentLayer()->layerIndex() : layerIndex;
        scene->addTweenObject(effectiveLayerIndex, svg);

        emit responsed(response);
        return true;
    }

    const QString objectId = response->getObjectId().trimmed();
    if (objectId.isEmpty()) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupCommandExecutor::updateTweenPath()] - Native UpdateTweenPath requires object_id";
        #endif
        return false;
    }

    if (!semanticPayload) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupCommandExecutor::updateTweenPath()] - Native UpdateTweenPath requires semantic payload";
        #endif
        return false;
    }

    const int itemIndex = resolveItemIndex(frame, response);
    if (itemIndex < 0)
        return false;
    response->setItemIndex(itemIndex);

    QString error;
    bool success = false;

    if (response->getMode() == TupProjectResponse::Undo
            || response->getMode() == TupProjectResponse::Redo) {
        QString sourceSnapshot;
        QString targetSnapshot;
        if (!TupTweenService::unpackSnapshots(
                response->getState(), &sourceSnapshot, &targetSnapshot)) {
            return false;
        }

        const QString &snapshot = response->getMode() == TupProjectResponse::Undo
                ? sourceSnapshot : targetSnapshot;
        success = TupTweenService::restoreMotionTweenSnapshot(
            scene, snapshot, &error);
    } else if (response->external() && !response->getData().trimmed().isEmpty()) {
        const QString authoritativeSnapshot = QString::fromUtf8(response->getData());
        success = TupTweenService::restoreMotionTweenSnapshot(
            scene, authoritativeSnapshot, &error);
    } else {
        TupTweenService::Result result = TupTweenService::updateMotionTweenPath(
            scene, tweenId, objectId, response->getArg().toString());
        success = result.success;
        error = result.error;
        if (success) {
            const QString state = TupTweenService::packSnapshots(
                result.sourceSnapshot, result.targetSnapshot);
            if (state.isEmpty())
                return false;
            response->setState(state);
        }
    }

    if (!success) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupCommandExecutor::updateTweenPath()] - Update failed ->" << error;
        #endif
        return false;
    }

    emit responsed(response);
    return true;
}

bool TupCommandExecutor::setBrush(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::setBrush()]";
    #endif

    int sceneIndex = response->getSceneIndex();
    int layerIndex = response->getLayerIndex();
    int frameIndex = response->getFrameIndex();
    int itemIndex = response->getItemIndex();
    TupProject::Mode mode = response->spaceMode();
    QString xml = response->getArg().toString();
    TupScene *scene = project->sceneAt(sceneIndex);

    if (scene) {
        if (mode == TupProject::FRAMES_MODE) {
            TupLayer *layer = scene->layerAt(layerIndex);
            if (layer) {
                TupFrame *frame = layer->frameAt(frameIndex);
                if (frame) {
                    itemIndex = resolveItemIndex(frame, response);
                    if (itemIndex < 0)
                        return false;

                    QGraphicsItem *item = frame->item(itemIndex);
                    if (item) {
                        if (response->getMode() == TupProjectResponse::Do)
                            frame->setBrushAtItem(itemIndex, xml);

                        if (response->getMode() == TupProjectResponse::Redo)
                            frame->redoBrushAction(itemIndex);

                        if (response->getMode() == TupProjectResponse::Undo)
                            frame->undoBrushAction(itemIndex);

                        emit responsed(response);
                        return true;
                    }
                }
            }
        } else {
            TupBackground *bg = scene->sceneBackground();
            if (bg) {
                TupFrame *frame = nullptr;
                if (mode == TupProject::VECTOR_STATIC_BG_MODE) {
                    frame = bg->vectorStaticFrame();
                } else if (mode == TupProject::VECTOR_FG_MODE) {
                    frame = bg->vectorForegroundFrame();
                } else if (mode == TupProject::VECTOR_DYNAMIC_BG_MODE) {
                    frame = bg->vectorDynamicFrame();
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::setBrush()] - Error: Invalid mode!";
                    #endif
                    return false;
                }

                if (frame) {
                    itemIndex = resolveItemIndex(frame, response);
                    if (itemIndex < 0)
                        return false;

                    QGraphicsItem *item = frame->item(itemIndex);
                    if (item) {
                        if (response->getMode() == TupProjectResponse::Do)
                            frame->setBrushAtItem(itemIndex, xml);

                        if (response->getMode() == TupProjectResponse::Redo)
                            frame->redoBrushAction(itemIndex);

                        if (response->getMode() == TupProjectResponse::Undo)
                            frame->undoBrushAction(itemIndex);

                        emit responsed(response);
                        return true;
                    } else {
                        #ifdef TUP_DEBUG
                            qDebug() << "[TupCommandExecutor::setBrush()] - Invalid path item at index -> " << itemIndex;
                        #endif
                        return false;
                    }
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::setBrush()] - Error: Invalid background frame!";
                    #endif
                    return false;
                }
            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[TupCommandExecutor::setBrush()] - Error: Invalid background data structure!";
                #endif
                return false;
            }
        }
    }

    return false;
}

bool TupCommandExecutor::setPen(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::setPen()]";
    #endif

    int sceneIndex = response->getSceneIndex();
    int layerIndex = response->getLayerIndex();
    int frameIndex = response->getFrameIndex();
    int itemIndex = response->getItemIndex();
    TupProject::Mode mode = response->spaceMode();

    QString xml = response->getArg().toString();
    TupScene *scene = project->sceneAt(sceneIndex);

    if (scene) {
        if (mode == TupProject::FRAMES_MODE) {
            TupLayer *layer = scene->layerAt(layerIndex);
            if (layer) {
                TupFrame *frame = layer->frameAt(frameIndex);
                if (frame) {
                    itemIndex = resolveItemIndex(frame, response);
                    if (itemIndex < 0)
                        return false;

                    QGraphicsItem *item = frame->item(itemIndex);
                    if (item) {
                        if (response->getMode() == TupProjectResponse::Do)
                            frame->setPenAtItem(itemIndex, xml);

                        if (response->getMode() == TupProjectResponse::Redo)
                            frame->redoPenAction(itemIndex);

                        if (response->getMode() == TupProjectResponse::Undo)
                            frame->undoPenAction(itemIndex);

                        emit responsed(response);
                        return true;
                    }
                }
            }
        } else {
            TupBackground *bg = scene->sceneBackground();
            if (bg) {
                TupFrame *frame = nullptr;
                if (mode == TupProject::VECTOR_STATIC_BG_MODE) {
                    frame = bg->vectorStaticFrame();
                } else if (mode == TupProject::VECTOR_DYNAMIC_BG_MODE) {
                    frame = bg->vectorDynamicFrame();
                } else if (mode == TupProject::VECTOR_FG_MODE) {
                    frame = bg->vectorForegroundFrame();
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::setPen()] - Error: Invalid mode!";
                    #endif
                    return false;
                }

                if (frame) {
                    itemIndex = resolveItemIndex(frame, response);
                    if (itemIndex < 0)
                        return false;

                    QGraphicsItem *item = frame->item(itemIndex);
                    if (item) {
                        if (response->getMode() == TupProjectResponse::Do)
                            frame->setPenAtItem(itemIndex, xml);

                        if (response->getMode() == TupProjectResponse::Redo)
                            frame->redoPenAction(itemIndex);

                        if (response->getMode() == TupProjectResponse::Undo)
                            frame->undoPenAction(itemIndex);

                        emit responsed(response);
                        return true;
                    } else {
                        #ifdef TUP_DEBUG
                            qDebug() << "[TupCommandExecutor::setPen()] - Invalid path item at index -> " << itemIndex;
                        #endif
                        return false;
                    }
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::setPen()] - Error: Invalid background frame!";
                    #endif
                    return false;
                }
            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[TupCommandExecutor::setPen()] - Error: Invalid background data structure!";
                #endif
                return false;
            }
        }
    }

    return false;
}

bool TupCommandExecutor::setTextColor(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::setTextColor()]";
    #endif

    int sceneIndex = response->getSceneIndex();
    int layerIndex = response->getLayerIndex();
    int frameIndex = response->getFrameIndex();
    int itemIndex = response->getItemIndex();
    TupProject::Mode mode = response->spaceMode();

    QStringList params = response->getArg().toString().split("|");
    QString textColor = params.at(0);
    TupScene *scene = project->sceneAt(sceneIndex);

    if (scene) {
        if (mode == TupProject::FRAMES_MODE) {
            TupLayer *layer = scene->layerAt(layerIndex);
            if (layer) {
                TupFrame *frame = layer->frameAt(frameIndex);
                if (frame) {
                    itemIndex = resolveItemIndex(frame, response);
                    if (itemIndex < 0)
                        return false;

                    QGraphicsItem *item = frame->item(itemIndex);
                    if (item) {
                        if (response->getMode() == TupProjectResponse::Do)
                            frame->setTextColorAtItem(itemIndex, textColor);

                        if (response->getMode() == TupProjectResponse::Redo)
                            frame->redoTextColorAction(itemIndex);

                        if (response->getMode() == TupProjectResponse::Undo)
                            frame->undoTextColorAction(itemIndex);

                        emit responsed(response);
                        return true;
                    }
                }
            }
        } else {
            TupBackground *bg = scene->sceneBackground();
            if (bg) {
                TupFrame *frame = nullptr;
                if (mode == TupProject::VECTOR_STATIC_BG_MODE) {
                    frame = bg->vectorStaticFrame();
                } else if (mode == TupProject::VECTOR_DYNAMIC_BG_MODE) {
                    frame = bg->vectorDynamicFrame();
                } else if (mode == TupProject::VECTOR_FG_MODE) {
                    frame = bg->vectorForegroundFrame();
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::setTextColor()] - Error: Invalid mode!";
                    #endif
                    return false;
                }

                if (frame) {
                    itemIndex = resolveItemIndex(frame, response);
                    if (itemIndex < 0)
                        return false;

                    QGraphicsItem *item = frame->item(itemIndex);
                    if (item) {
                        if (response->getMode() == TupProjectResponse::Do)
                            frame->setTextColorAtItem(itemIndex, textColor);

                        if (response->getMode() == TupProjectResponse::Redo)
                            frame->redoTextColorAction(itemIndex);

                        if (response->getMode() == TupProjectResponse::Undo)
                            frame->undoTextColorAction(itemIndex);

                        emit responsed(response);
                        return true;
                    } else {
                        #ifdef TUP_DEBUG
                            qDebug() << "[TupCommandExecutor::setTextColor()] - Invalid path item at index -> " << itemIndex;
                        #endif
                        return false;
                    }
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[TupCommandExecutor::setTextColor()] - Error: Invalid background frame!";
                    #endif
                    return false;
                }
            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[TupCommandExecutor::setTextColor()] - Error: Invalid background data structure!";
                #endif
                return false;
            }
        }
    }

    return false;
}

bool TupCommandExecutor::createRasterPath(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::createRasterPath()]";
    #endif

    emit responsed(response);
    return true;
}

bool TupCommandExecutor::clearRasterCanvas(TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupCommandExecutor::clearRasterCanvas()]";
    #endif

    emit responsed(response);
    return true;
}
