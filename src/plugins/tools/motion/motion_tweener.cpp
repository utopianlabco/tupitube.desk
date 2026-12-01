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

#include "motion_tweener.h"
#include "tconfig.h"
#include "tosd.h"
#include "tupsvg2qt.h"
#include "tupinputdeviceinformation.h"
#include "tupbrushmanager.h"
#include "tupgraphicsscene.h"
#include "tupgraphicobject.h"
#include "tweenitemrelease.h"
#include "tuppathitem.h"
#include "tuprectitem.h"
#include "tuplineitem.h"
#include "tupsvgitem.h"
#include "tupitemgroup.h"
#include "tupitemtweener.h"
#include "tuprequestbuilder.h"
#include "tupprojectrequest.h"
#include "tuplibraryobject.h"
#include "tupscene.h"
#include "tuplayer.h"
#include "tupframe.h"
#include "talgorithm.h"

#include <QMessageBox>
#include <QTimer>

// Compare serialized tween representations without depending on XML attribute order.
// This allows Apply to avoid creating a second Undo step when UpdateTweenPath
// has already committed exactly the state shown by the editor.
static bool motionTweenElementsEqual(const QDomElement &left, const QDomElement &right)
{
    if (left.tagName() != right.tagName())
        return false;
    const QDomNamedNodeMap leftAttributes = left.attributes();
    const QDomNamedNodeMap rightAttributes = right.attributes();
    if (leftAttributes.count() != rightAttributes.count())
        return false;
    for (int index = 0; index < leftAttributes.count(); ++index) {
        const QDomNode attribute = leftAttributes.item(index);
        if (right.attribute(attribute.nodeName(), QString()) != attribute.nodeValue())
            return false;
    }
    QDomElement a = left.firstChildElement();
    QDomElement b = right.firstChildElement();
    while (!a.isNull() && !b.isNull()) {
        if (!motionTweenElementsEqual(a, b))
            return false;
        a = a.nextSiblingElement();
        b = b.nextSiblingElement();
    }
    return a.isNull() && b.isNull();
}

static bool motionTweenXmlEqual(const QString &left, const QString &right)
{
    QDomDocument a, b;
    return a.setContent(left) && b.setContent(right)
        && motionTweenElementsEqual(a.documentElement(), b.documentElement());
}

MotionTweener::MotionTweener() : TupToolPlugin()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::Tweener()]";
    #endif

    setupActions();

    isPathInScene = false;
    configPanel = nullptr;
    scene = nullptr;
    linePath = nullptr;
    guideLine = nullptr;
    nodesGroup = nullptr;
    currentTween = nullptr;
    currentTweenId.clear();
    localTweenOperation = false;

    initFrame = 0;
    initLayer = 0;
    initScene = 0;
}

MotionTweener::~MotionTweener()
{
}

// This method initialize the context of the plugin
void MotionTweener::init(TupGraphicsScene *gScene)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::init()] - isPathInScene ->" << isPathInScene;
        qDebug() << "[Motion Tweener::init()] - Current scene index ->" << gScene->currentSceneIndex();
    #endif

    doList.clear();
    undoList.clear();

    if (nodesGroup) {
        delete nodesGroup;
        nodesGroup = nullptr;
    }

    removeTweenPoints();

    if (guideLine) {
        if (guideLine->scene())
            guideLine->scene()->removeItem(guideLine);
        delete guideLine;
        guideLine = nullptr;
    }

    if (linePath) {
        if (linePath->scene())
            linePath->scene()->removeItem(linePath);
        delete linePath;
        linePath = nullptr;
    }

    isPathInScene = false;

    scene = gScene;
    lineStraightMode = false;
    objects.clear();
    baseZValue = ZLAYER_BASE + (gScene->currentScene()->layersCount() * ZLAYER_LIMIT);

    pathOffset = QPointF(0, 0);
    firstNode = QPointF(0, 0);
    itemObjectReference = QPointF(0, 0);

    mode = TupToolPlugin::View;
    editMode = TupToolPlugin::None;

    configPanel->resetUI();

    QList<QPair<QString, QString>> tweenList = scene->currentScene()->getTweenEntries(TupItemTweener::Motion);
    if (tweenList.size() > 0) {
        configPanel->loadTweenList(tweenList);
        setCurrentTween(tweenList.at(0).second);
    } else {
        currentTween = nullptr;
        currentTweenId.clear();
        configPanel->activeButtonsPanel(false);
    }

    int total = framesCount();
    configPanel->initStartCombo(total, scene->currentFrameIndex());
}

void MotionTweener::updateStartFrame(int index)
{
    #ifdef TUP_DEBUG
       qDebug() << "[Motion Tweener::updateStartFrame()]";
       qDebug() << "*** index ->" << index;
    #endif

    // QSpinBox emits one-based UI frame numbers.
    --index;

    if (initFrame != index && index >= 0) {
        initFrame = index;
        #ifdef TUP_DEBUG
           qDebug() << "[Motion Tweener::updateStartFrame()] - initFrame ->" << initFrame;
        #endif
    }
}

// This method returns the plugin name
QList<TAction::ActionId> MotionTweener::keys() const
{
    return QList<TAction::ActionId>() << TAction::Motion;
}

/*
  This method makes an action when the mouse is pressed on the workspace 
  depending on the active mode: Selecting an object or Creating a path  
*/

void MotionTweener::press(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *gScene)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::press()] -> Motion";
    #endif

    Q_UNUSED(brushManager)
    Q_UNUSED(gScene)

    if (editMode == TupToolPlugin::Properties && scene->currentFrameIndex() == initFrame) {
        if (linePath) {
            QPointF point = linePath->mapFromParent(input->pos());
            if (lineStraightMode) {
                QPainterPath pathVar = linePath->path();
                pathVar.cubicTo(lastPoint, lastPoint, lastPoint);
                linePath->setPath(pathVar);
                currentPoint = lastPoint;
            } else {
                QPainterPath pathVar = linePath->path();
                pathVar.cubicTo(point, point, point);
                linePath->setPath(pathVar);
                currentPoint = point;
            }
        }
    } 
}

// This method is executed while the mouse is pressed and on movement

void MotionTweener::move(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *gScene)
{
    Q_UNUSED(input)
    Q_UNUSED(brushManager)
    Q_UNUSED(gScene)
}

/*
  This method finishes the action started on the press method depending
  on the active mode: Selecting an object or Creating a path
*/

void MotionTweener::release(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *gScene)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::release()]";
    #endif

    Q_UNUSED(input)
    Q_UNUSED(brushManager)

    if (gScene->currentFrameIndex() == initFrame) {
        if (editMode == TupToolPlugin::Properties) {
            #ifdef TUP_DEBUG
                qDebug() << "[Motion Tweener::release()] - Tracing properties mode";
            #endif
            if (nodesGroup) {
                // Finalize the local Motion timing/step state before building the
                // semantic ApplyMotionTween request. Persisting path edits
                // immediately as UpdateTweenPath splits undo history (path vs
                // frame extension) and can leave subpath rows desynced after
                // a single undo. Keep edits local until Apply commits once.
                configPanel->updateSteps(linePath);

                nodesGroup->createNodes(linePath);
                nodesGroup->show();
                nodesGroup->resizeNodes(realFactor);
                nodesGroup->expandAllNodes();

                QPainterPath::Element e = linePath->path().elementAt(0);
                QPointF begin = QPointF(e.x, e.y);

                if (begin != firstNode) { // Object has been moved to a new position!
                    QPointF oldPos = firstNode;
                    QPointF newPos = begin;

                    int distanceX = static_cast<int> (newPos.x() - oldPos.x());
                    int distanceY = static_cast<int> (newPos.y() - oldPos.y());

                    if (objects.size() > 0) {
                        foreach (QGraphicsItem *item, objects)
                            item->moveBy(distanceX, distanceY);

                        QGraphicsItem *item = objects.at(0);
                        QRectF rect = item->sceneBoundingRect();
                        itemObjectReference = rect.center();
                    }

                    firstNode = newPos;
                    currentPoint = firstNode;
                }

                updateTweenPoints();
            }
        } else { // Selection mode
            #ifdef TUP_DEBUG
                qDebug() << "[Motion Tweener::release()] - Tracing selection mode";
            #endif
            if (gScene->selectedItems().size() > 0) {
                #ifdef TUP_DEBUG
                    qDebug() << "[Motion Tweener::release()] - selection size ->" << gScene->selectedItems().size();
                #endif

                objects = gScene->selectedItems();
                foreach (QGraphicsItem *item, objects) {
                    QString tip = item->toolTip();
                    if (tip.contains(tr("Motion"))) {
                        QPair<int, int> dimension = TAlgorithm::screenDimension();
                        int screenWidth = dimension.first;
                        int screenHeight = dimension.second;

                        QMessageBox msgBox;
                        msgBox.setWindowTitle(tr("Warning"));
                        msgBox.setIcon(QMessageBox::Warning);
                        msgBox.setText(tr("The selected items already have this kind of tween assigned."));
                        msgBox.setInformativeText(tr("Please, edit the previous tween of these objects."));
                        msgBox.addButton(QString(tr("Accept")), QMessageBox::AcceptRole);
                        msgBox.show();
                        msgBox.move(static_cast<int>((screenWidth - msgBox.width()) / 2),
                                    static_cast<int>((screenHeight - msgBox.height()) / 2));
                        msgBox.exec();

                        objects.clear();
                        gScene->clearSelection();

                        return;
                    }
                }

                #ifdef TUP_DEBUG
                    qDebug() << "[Motion Tweener::release()] - Notifying selection...";
                #endif
                configPanel->notifySelection(true);

                QGraphicsItem *item = objects.at(0);
                QRectF rect = item->sceneBoundingRect();
                QPointF newPos = rect.center();
                QPointF oldPos = itemObjectReference;
                itemObjectReference = newPos;

                if (!linePath) {
                    linePath = new QGraphicsPathItem;
                    linePath->setZValue(baseZValue);

                    QColor pathColor = configPanel->getPathColor();
                    pathColor.setAlpha(200);
                    QPen pen(QBrush(pathColor), configPanel->getPathThickness(), Qt::DashDotLine, Qt::RoundCap, Qt::RoundJoin);
                    linePath->setPen(pen);

                    QPainterPath pathVar;
                    pathVar.moveTo(newPos);
                    firstNode = newPos;
                    currentPoint = newPos;
                    linePath->setPath(pathVar);
                    gScene->addItem(linePath);
                    isPathInScene = true;

                    pathOffset = QPointF(0, 0);

                    // Include guide line
                    setGuideLine(pathColor, firstNode);
                } else {
                    int distanceX = static_cast<int> (newPos.x() - oldPos.x());
                    int distanceY = static_cast<int> (newPos.y() - oldPos.y());
                    linePath->moveBy(distanceX, distanceY);
                    pathOffset = QPointF(distanceX, distanceY);
                }
            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[Motion Tweener::release()] - Selection mode: no items selected";
                #endif
            }
        }
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[Motion Tweener::release()] - scene->currentFrameIndex() != initFrame";
            qDebug() << "scene->currentFrameIndex() -> " << gScene->currentFrameIndex();
            qDebug() << "initFrame -> " << initFrame;
        #endif
    }
}

void MotionTweener::setGuideLine(const QColor &pathColor, const QPointF &initPoint)
{
    guideLine = new TupLineItem();
    QPen guidePen;
    guidePen.setWidth(configPanel->getPathThickness());
    guidePen.setBrush(pathColor);
    guideLine->setPen(guidePen);
    guideLine->setZValue(baseZValue);

    guideLine->setLine(QLineF(initPoint, initPoint));
}

void MotionTweener::updateTweenPath()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::updateTweenPath()]";
    #endif

    const QString preferredTweenId = currentTween ? currentTween->tweenId().trimmed() : currentTweenId;
    TupItemTweener *authoritativeTween = resolveMotionTween(preferredTweenId);
    if (!authoritativeTween) {
        #ifdef TUP_DEBUG
            qWarning() << "[Motion Tweener::updateTweenPath()] - Current tween is unavailable";
        #endif
        return;
    }

    const QString tweenId = authoritativeTween->tweenId().trimmed();
    if (tweenId.isEmpty()) {
        #ifdef TUP_DEBUG
            qWarning() << "[Motion Tweener::updateTweenPath()] - Current tween has no tween_id";
        #endif
        return;
    }

    TupScene *sceneData = scene ? scene->currentScene() : nullptr;

    TupLayer *layer = nullptr;
    if (sceneData && initLayer >= 0 && initLayer < sceneData->layersCount())
        layer = sceneData->layerAt(initLayer);
    TupFrame *frame = layer ? layer->frameAt(initFrame) : nullptr;
    if (!frame) {
        #ifdef TUP_DEBUG
            qWarning() << "[Motion Tweener::updateTweenPath()] - Tween source frame is unavailable";
        #endif
        return;
    }

    const QString route = pathToCoords();

    // Native Motion path editing is one logical tween mutation. Use one
    // representative native member only for durable membership validation;
    // TupTweenService applies the resulting Motion state to every native member
    // bound to tween_id atomically.
    int representativeIndex = -1;
    QString representativeObjectId;
    QGraphicsItem *representativeItem = nullptr;
    QList<QPair<TupSvgItem *, int>> svgMembers;

    foreach (QGraphicsItem *item, objects) {
        if (TupSvgItem *svg = qgraphicsitem_cast<TupSvgItem *>(item)) {
            const int svgIndex = frame->indexOf(svg);
            if (svgIndex >= 0)
                svgMembers.append(qMakePair(svg, svgIndex));
            continue;
        }

        const int objectIndex = frame->indexOf(item);
        TupGraphicObject *graphicObject = objectIndex >= 0
                ? frame->graphicAt(objectIndex) : nullptr;
        const QString objectId = graphicObject
                ? graphicObject->objectId().trimmed() : QString();
        if (objectIndex < 0 || objectId.isEmpty()) {
            #ifdef TUP_DEBUG
                qWarning() << "[Motion Tweener::updateTweenPath()] - Native tween member cannot be resolved by object_id";
            #endif
            return;
        }

        if (representativeObjectId.isEmpty()) {
            representativeIndex = objectIndex;
            representativeObjectId = objectId;
            representativeItem = item;
        }
    }

    if (!representativeObjectId.isEmpty()) {
        const QPointF representativePoint = representativeItem
                ? representativeItem->pos() : QPointF();
        QString routeCopy = route;
        const QString targetTweenXml = configPanel->tweenToXml(
                    initScene, initLayer, initFrame, tweenId,
                    representativePoint, routeCopy);

        QDomDocument targetDocument;
        if (!targetDocument.setContent(targetTweenXml)) {
            #ifdef TUP_DEBUG
                qWarning() << "[Motion Tweener::updateTweenPath()] - Unable to serialize Motion path timing state";
            #endif
            return;
        }

        const QDomElement targetRoot = targetDocument.documentElement();
        if (targetRoot.tagName() != QStringLiteral("tweening")
                || targetRoot.attribute(QStringLiteral("tween_id")).trimmed() != tweenId) {
            #ifdef TUP_DEBUG
                qWarning() << "[Motion Tweener::updateTweenPath()] - Invalid Motion target state";
            #endif
            return;
        }

        QDomDocument payloadDocument;
        QDomElement payload = payloadDocument.createElement(QStringLiteral("tween_path_update"));
        payload.setAttribute(QStringLiteral("tween_id"), tweenId);
        payload.setAttribute(QStringLiteral("coords"), route);
        payload.setAttribute(QStringLiteral("frames"), targetRoot.attribute(QStringLiteral("frames")));
        payload.setAttribute(QStringLiteral("intervals"), targetRoot.attribute(QStringLiteral("intervals")));

        QDomElement step = targetRoot.firstChildElement(QStringLiteral("step"));
        while (!step.isNull()) {
            payload.appendChild(payloadDocument.importNode(step, true));
            step = step.nextSiblingElement(QStringLiteral("step"));
        }

        payloadDocument.appendChild(payload);
        TupProjectRequest request = TupRequestBuilder::createItemRequest(
                                    initScene, initLayer, initFrame,
                                    representativeIndex, QPointF(),
                                    scene->getSpaceContext(), TupLibraryObject::Item,
                                    TupProjectRequest::UpdateTweenPath,
                                    payloadDocument.toString(0), QByteArray(),
                                    QString(), QString(), representativeObjectId);
        emit requested(&request);

        // Local optimistic execution may replace the per-member serialized tween
        // instances while preserving tween_id. Rebind the editor to the current
        // logical tween before the next user edit.
        currentTween = sceneData->tweenById(tweenId);
    }

    // SVG stable identity remains deferred. Preserve the legacy response-only
    // request for SVG-only/mixed membership without claiming atomic SVG support.
    for (const QPair<TupSvgItem *, int> &member : svgMembers) {
        Q_UNUSED(member.first)
        TupProjectRequest request = TupRequestBuilder::createItemRequest(
                                    initScene, initLayer, initFrame, member.second,
                                    QPointF(), scene->getSpaceContext(),
                                    TupLibraryObject::Svg,
                                    TupProjectRequest::UpdateTweenPath, route);
        emit requested(&request);
    }

    doList << linePath->path();
}

// This method returns the list of actions defined in this plugin

QMap<TAction::ActionId, TAction *> MotionTweener::actions() const
{
    return posActions;
}

TAction * MotionTweener::getAction(TAction::ActionId toolId)
{
    return posActions[toolId];
}

// This method returns the list of actions defined in this plugin

int MotionTweener::toolType() const
{
    return TupToolInterface::Tweener;
}

// This method returns the tool panel associated to this plugin

QWidget *MotionTweener::configurator()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::configurator()]";
    #endif

    if (!configPanel) {
        mode = TupToolPlugin::View;

        configPanel = new MotionConfigurator;
        connect(configPanel, SIGNAL(newTweenContextRequested()),
                this, SLOT(prepareNewTweenContext()), Qt::DirectConnection);
        connect(configPanel, SIGNAL(startingFrameChanged(int)), this, SLOT(updateStartFrame(int)));
        connect(configPanel, SIGNAL(clickedCreatePath()), this, SLOT(setTweenPath()));
        connect(configPanel, SIGNAL(clickedSelect()), this, SLOT(setSelection()));
        connect(configPanel, SIGNAL(clickedRemoveTween(const QString &)), this, SLOT(removeTween(const QString &)));
        connect(configPanel, SIGNAL(clickedResetInterface()), this, SLOT(applyReset()));
        connect(configPanel, SIGNAL(setMode(TupToolPlugin::Mode)), this, SLOT(updateMode(TupToolPlugin::Mode)));
        connect(configPanel, SIGNAL(clickedApplyTween()), this, SLOT(applyTween()));
        connect(configPanel, SIGNAL(tweenDataRequested(const QString &)), this, SLOT(setCurrentTween(const QString &)));
        connect(configPanel, SIGNAL(framesTotalChanged()), this, SLOT(updateTweenPoints()));
        connect(configPanel, SIGNAL(pathThicknessChanged(int)), this, SLOT(updatePathThickness(int)));
        connect(configPanel, SIGNAL(pathColorUpdated(const QColor &)), this, SLOT(updatePathColor(const QColor &)));
    } else {
        mode = configPanel->mode();
    }

    return configPanel;
}

// This method is called when there's a change on/of scene

void MotionTweener::aboutToChangeScene(TupGraphicsScene *scene)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::aboutToChangeScene()] - Scene index ->" << scene->currentSceneIndex();
    #else
        Q_UNUSED(scene)
    #endif
}

// This method is called when this plugin is off

void MotionTweener::aboutToChangeTool()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::aboutToChangeTool()]";
    #endif

    resetGUI();
}

void MotionTweener::resetGUI()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::resetGUI()]";
    #endif

    configPanel->clearData();

    if (editMode == TupToolPlugin::Selection) {
        clearSelection();
        disableSelection();
    } else if (editMode == TupToolPlugin::Properties) {
        // Nodes may survive even when the path has already been cleared.
        if (nodesGroup) {
            delete nodesGroup;
            nodesGroup = nullptr;
        }
        removeTweenPoints();
        if (linePath) {
            if (linePath->scene())
                linePath->scene()->removeItem(linePath);
            delete linePath;
            linePath = nullptr;
        }
        isPathInScene = false;
    }
}

// This method defines the actions contained in this plugin

void MotionTweener::setupActions()
{
    /*
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::setupActions()]";
    #endif
    */

    realFactor = 1;
    QString name = tr("Motion Tween");
    QString shortcut = tr("Shift+W");

    TAction *action = new TAction(QPixmap(ICONS_DIR + "motion_tween.png"), name, this);
    action->setCursor(QCursor(kAppProp->themeDir() + "cursors/tweener.png", 0 ,0));
    action->setShortcut(QKeySequence(shortcut));
    action->setToolTip(name + " - " + shortcut);
    action->setActionId(TAction::Motion);

    posActions.insert(TAction::Motion, action);
}

// This method initializes the "Create path" mode

void MotionTweener::setTweenPath()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::setTweenPath()]";
    #endif

    if (linePath) {
        pathOffset = QPointF(0, 0);
        if (linePath->scene() != scene) {
            if (linePath->scene())
                linePath->scene()->removeItem(linePath);
            scene->addItem(linePath);
        }
        isPathInScene = linePath->scene() == scene;

        if (nodesGroup) {
            delete nodesGroup;
            nodesGroup = nullptr;
        }
        nodesGroup = new TNodeGroup(linePath, scene, TNodeGroup::MotionTween, baseZValue);
        connect(nodesGroup, SIGNAL(nodeReleased()), this, SLOT(updatePath()));

        nodesGroup->createNodes(linePath);
        nodesGroup->show();
        nodesGroup->resizeNodes(realFactor);
        nodesGroup->expandAllNodes();

        paintTweenPoints();
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[Motion Tweener::setTweenPath()] - Warning: linePath variable is NULL!";
        #endif
    }

    editMode = TupToolPlugin::Properties;
    disableSelection();
}

// This method initializes the "Select object" mode

void MotionTweener::setSelection()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::setSelection()]";
    #endif

    if (mode == TupToolPlugin::Edit) {
        TupItemTweener *editableTween = resolveMotionTween();
        if (!editableTween)
            return;

        if (initFrame != scene->currentFrameIndex()) {
            QString selection = QString::number(initLayer) + "," + QString::number(initLayer) + ","
                                + QString::number(initFrame) + "," + QString::number(initFrame);

            TupProjectRequest request = TupRequestBuilder::createFrameRequest(editableTween->getInitScene(),
                                                                              editableTween->getInitLayer(),
                                                                              editableTween->getInitFrame(),
                                                                              TupProjectRequest::Select, selection);
            emit requested(&request);
        }
    }

    if (linePath) {
        removeTweenPoints();
        if (linePath->scene())
            linePath->scene()->removeItem(linePath);
        isPathInScene = false;
        if (nodesGroup) {
            delete nodesGroup;
            nodesGroup = nullptr;
        }
    }

    editMode = TupToolPlugin::Selection;

    scene->enableItemsForSelection();
    foreach (QGraphicsView *view, scene->views())
        view->setDragMode(QGraphicsView::RubberBandDrag);
    // When Object selection is enabled, previous selection is set
    if (objects.size() > 0) {
        foreach (QGraphicsItem *item, objects) {
            item->setFlags(QGraphicsItem::ItemIsSelectable | QGraphicsItem::ItemIsMovable);
            item->setSelected(true);
        }
    }
}

// This method transforms the path created into a QString representation

QString MotionTweener::pathToCoords()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::pathToCoords()]";
    #endif

    QString strPath = "";
    QChar t;
    int offsetX = static_cast<int> (pathOffset.x());
    int offsetY = static_cast<int> (pathOffset.y());

    QPainterPath pathVar = linePath->path();
    int total = pathVar.elementCount();
    for (int i=0; i < total; i++) {
         QPainterPath::Element e = pathVar.elementAt(i);
         switch (e.type) {
             case QPainterPath::MoveToElement:
             {
                 if (t != 'M') {
                     t = 'M';
                     strPath += "M " + QString::number(e.x + offsetX) + " " + QString::number(e.y + offsetY) + " ";
                 } else {
                     strPath += QString::number(e.x + offsetX) + " " + QString::number(e.y + offsetY) + " ";
                 }
             }
             break;
             case QPainterPath::LineToElement:
             {
                  if (t != 'L') {
                      t = 'L';
                      strPath += " L " + QString::number(e.x + offsetX) + " " + QString::number(e.y + offsetY) + " ";
                  } else {
                      strPath += QString::number(e.x + offsetX) + " " + QString::number(e.y + offsetY) + " ";
                  }
             }
             break;
             case QPainterPath::CurveToElement:
             {
                  if (t != 'C') {
                      t = 'C';
                      strPath += " C " + QString::number(e.x + offsetX) + " " + QString::number(e.y + offsetY) + " ";
                  } else {
                      strPath += "  " + QString::number(e.x + offsetX) + " " + QString::number(e.y + offsetY) + " ";
                  }
             }
             break;
             case QPainterPath::CurveToDataElement:
             {
                  if (t == 'C')
                      strPath +=  " " + QString::number(e.x + offsetX) + "  " + QString::number(e.y + offsetY) + " ";
             }
             break;
         }
    }

    return strPath.trimmed();
}

// This method resets this plugin

void MotionTweener::applyReset()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::applyReset()]";
    #endif

    // Control nodes are presentation state, not tween-domain state. They can
    // exist after Add/Selection as well as Edit/Properties; always release
    // them when resetting the Motion tool.
    if (nodesGroup) {
        delete nodesGroup;
        nodesGroup = nullptr;
    }

    mode = TupToolPlugin::View;
    editMode = TupToolPlugin::None;

    clearSelection();
    disableSelection();

    if (linePath) {
        removeTweenPoints();
        if (linePath->scene())
            linePath->scene()->removeItem(linePath);
        isPathInScene = false;
        delete linePath;
        linePath = nullptr;
    }

    initFrame = scene->currentFrameIndex();
    initLayer = scene->currentLayerIndex();
    initScene = scene->currentSceneIndex();

    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::applyReset()] - initFrame -> " << initFrame;
    #endif

    configPanel->clearData();
}

// This method applies to the project, the Tween created from this plugin

void MotionTweener::applyTween()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::applyTween()]";
    #endif

    QApplication::setOverrideCursor(QCursor(Qt::WaitCursor));

    QString name = configPanel->currentTweenName();
    if (name.length() == 0) {
        TOsd::self()->display(TOsd::Error, tr("Tween name is missing!"));
        QApplication::restoreOverrideCursor();
        return;
    }

    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    TupItemTweener *identityTween = nullptr;
    if (mode == TupToolPlugin::Edit && sceneData) {
        const QString selectedTweenId = configPanel->getTweenIdFromList().trimmed();
        identityTween = resolveMotionTween(selectedTweenId);

        // Fallback for cases where the list selection lags behind the model.
        if (!identityTween) {
            identityTween = sceneData->tween(name, TupItemTweener::Motion);
            if (identityTween) {
                currentTween = identityTween;
                currentTweenId = identityTween->tweenId().trimmed();
                initScene = identityTween->getInitScene();
                initLayer = identityTween->getInitLayer();
                initFrame = identityTween->getInitFrame();
            }
        }

        if (identityTween && identityTween->getType() != TupItemTweener::Motion)
            identityTween = nullptr;
    }

    const bool tweenAlreadyExists = identityTween != nullptr;
    const QString sourceTweenName = tweenAlreadyExists ? identityTween->getTweenName() : name;
    QString tweenId;
    if (tweenAlreadyExists) {
        currentTween = identityTween;
        tweenId = currentTween->tweenId().trimmed();
        if (tweenId.isEmpty()) {
            #ifdef TUP_DEBUG
                qWarning() << "[Motion Tweener::applyTween()] - Existing tween is missing tween_id ->" << sourceTweenName;
            #endif
            QApplication::restoreOverrideCursor();
            return;
        }

        TupItemTweener *authoritativeTween = sceneData ? sceneData->tweenById(tweenId) : nullptr;
        if (!authoritativeTween || authoritativeTween->getType() != TupItemTweener::Motion) {
            QApplication::restoreOverrideCursor();
            TOsd::self()->display(TOsd::Error,
                                  tr("Motion tween is no longer available for editing."));
            return;
        }
        currentTween = authoritativeTween;
    } else {
        tweenId = TupItemTweener::createTweenId();
    }

    localTweenOperation = true;
    bool semanticRebase = false;
    bool containsSvgMembers = false;
    foreach (QGraphicsItem *item, objects) {
        if (qgraphicsitem_cast<TupSvgItem *>(item)) {
            containsSvgMembers = true;
            break;
        }
    }

    auto safeLayerAt = [](TupScene *sceneData, int layerIndex) -> TupLayer * {
        if (!sceneData)
            return nullptr;

        const int totalLayers = sceneData->layersCount();
        if (layerIndex < 0 || layerIndex >= totalLayers)
            return nullptr;

        return sceneData->layerAt(layerIndex);
    };

    // New and existing non-rebase Apply are sent as one semantic domain command.
    if (!tweenAlreadyExists) {
        initFrame = scene->currentFrameIndex();
        initLayer = scene->currentLayerIndex();
        initScene = scene->currentSceneIndex();
    } else { // Tween already exists
        if (!currentTween) {
            localTweenOperation = false;
            QApplication::restoreOverrideCursor();
            return;
        }

        const int previousInitFrame = currentTween->getInitFrame();
        const int previousInitLayer = currentTween->getInitLayer();
        const int previousInitScene = currentTween->getInitScene();

        TupScene *sceneData = scene->currentScene();
        TupLayer *previousLayer = safeLayerAt(sceneData, previousInitLayer);
        if (!sceneData || !previousLayer) {
            localTweenOperation = false;
            QApplication::restoreOverrideCursor();
            TOsd::self()->display(TOsd::Error,
                                  tr("Motion tween source layer is no longer available."));
            return;
        }

        TupFrame *previousFrame = previousLayer->frameAt(previousInitFrame);
        if (!previousFrame) {
            localTweenOperation = false;
            QApplication::restoreOverrideCursor();
            TOsd::self()->display(TOsd::Error,
                                  tr("Motion tween source frame is no longer available."));
            return;
        }

        initFrame = configPanel->startFrame();
        initLayer = previousInitLayer;
        initScene = previousInitScene;

        #ifdef TUP_DEBUG
            qDebug() << "[Motion Tweener::applyTween()] - initFrame -> " << initFrame;
        #endif

        if (initFrame != previousInitFrame) {
            semanticRebase = true;
            // T-05: a start-frame change is one semantic RebaseTween. Native
            // members are identified by object_id and the server/domain layer
            // relocates the same TupGraphicObject wrappers atomically.
            TupLayer *layer = safeLayerAt(sceneData, previousInitLayer);
            TupFrame *sourceFrame = layer ? layer->frameAt(previousInitFrame) : nullptr;
            if (!sceneData || !layer || !sourceFrame) {
                localTweenOperation = false;
                QApplication::restoreOverrideCursor();
                return;
            }

            QDomDocument payloadDocument;
            QDomElement payload = payloadDocument.createElement(QStringLiteral("tween_rebase"));
            payload.setAttribute(QStringLiteral("tween_id"), tweenId);
            payload.setAttribute(QStringLiteral("target_layer"), initLayer);
            payload.setAttribute(QStringLiteral("target_frame"), initFrame);

            QString representativeObjectId;
            int representativeIndex = -1;
            bool validPayload = true;
            bool requiresSetTweenFallback = false;
            QString route = pathToCoords();

            foreach (QGraphicsItem *item, objects) {
                if (qgraphicsitem_cast<TupSvgItem *>(item)) {
                    requiresSetTweenFallback = true;
                    break;
                }

                const int objectIndex = sourceFrame->indexOf(item);
                TupGraphicObject *graphicObject = sourceFrame->graphicAt(objectIndex);
                const QString objectId = graphicObject ? graphicObject->objectId().trimmed() : QString();
                if (objectIndex < 0 || objectId.isEmpty()) {
                    validPayload = false;
                    #ifdef TUP_DEBUG
                        qWarning() << "[Motion Tweener::applyTween()] - RebaseTween requires object_id for every native member";
                    #endif
                    break;
                }

                if (representativeObjectId.isEmpty()) {
                    representativeObjectId = objectId;
                    representativeIndex = objectIndex;
                }

                QDomElement member = payloadDocument.createElement(QStringLiteral("member"));
                member.setAttribute(QStringLiteral("object_id"), objectId);
                const QString targetTweenXml = configPanel->tweenToXml(
                            initScene, initLayer, initFrame, tweenId,
                            item->pos(), route);
                member.setAttribute(QStringLiteral("tween"),
                                    QString::fromLatin1(targetTweenXml.toUtf8().toBase64()));
                payload.appendChild(member);
            }

            if (requiresSetTweenFallback) {
                semanticRebase = false;
                foreach (QGraphicsItem *item, objects) {
                    TupLibraryObject::ObjectType type = TupLibraryObject::Item;
                    int objectIndex = sourceFrame->indexOf(item);
                    QPointF memberPoint = item->pos();

                    if (TupSvgItem *svg = qgraphicsitem_cast<TupSvgItem *>(item)) {
                        type = TupLibraryObject::Svg;
                        objectIndex = sourceFrame->indexOf(svg);
                    }

                    QString objectId;
                    if (type == TupLibraryObject::Item) {
                        TupGraphicObject *graphicObject = sourceFrame->graphicAt(objectIndex);
                        if (graphicObject)
                            objectId = graphicObject->objectId();
                    } else if (TupSvgItem *svg = qgraphicsitem_cast<TupSvgItem *>(item)) {
                        objectId = svg->objectId();
                    }

                    if (objectId.trimmed().isEmpty() || objectIndex < 0)
                        continue;

                    QString routeCopy = route;
                    TupProjectRequest request = TupRequestBuilder::createItemRequest(
                                initScene, initLayer, initFrame,
                                objectIndex, QPointF(), scene->getSpaceContext(),
                                type, TupProjectRequest::SetTween,
                                configPanel->tweenToXml(initScene, initLayer, initFrame,
                                                        tweenId, memberPoint, routeCopy),
                                QByteArray(), QString(), QString(), objectId);
                    emit requested(&request);
                }
            }

            if (!requiresSetTweenFallback
                    && (!validPayload || representativeObjectId.isEmpty())) {
                localTweenOperation = false;
                QApplication::restoreOverrideCursor();
                TOsd::self()->display(TOsd::Error,
                                      tr("Unable to rebase this Motion tween safely."));
                return;
            }

            if (!requiresSetTweenFallback) {
                payloadDocument.appendChild(payload);
                TupProjectRequest request = TupRequestBuilder::createItemRequest(
                            initScene, previousInitLayer, previousInitFrame,
                            representativeIndex, QPointF(), scene->getSpaceContext(),
                            TupLibraryObject::Item, TupProjectRequest::RebaseTween,
                            payloadDocument.toString(0), QByteArray(), QString(),
                            QString(), representativeObjectId);
                emit requested(&request);
            }
        }
    }

    if (!semanticRebase) {
        TupScene *sceneData = scene->currentScene();
        TupLayer *layer = safeLayerAt(sceneData, initLayer);
        TupFrame *frame = layer ? layer->frameAt(initFrame) : nullptr;
        if (!frame || scene->getSpaceContext() != TupProject::FRAMES_MODE) {
            localTweenOperation = false;
            QApplication::restoreOverrideCursor();
            TOsd::self()->display(TOsd::Error, tr("Motion Apply requires a normal vector frame."));
            return;
        }
        QString route = pathToCoords();
        if (containsSvgMembers) {
            TupFrame *sourceFrame = frame;
            if (tweenAlreadyExists && currentTween && currentTween->getInitFrame() != initFrame) {
                TupLayer *sourceLayer = safeLayerAt(sceneData, currentTween->getInitLayer());
                TupFrame *existingFrame = sourceLayer ? sourceLayer->frameAt(currentTween->getInitFrame()) : nullptr;
                if (existingFrame)
                    sourceFrame = existingFrame;
            }

            foreach (QGraphicsItem *item, objects) {
                TupLibraryObject::ObjectType type = TupLibraryObject::Item;
                int objectIndex = sourceFrame->indexOf(item);

                if (TupSvgItem *svg = qgraphicsitem_cast<TupSvgItem *>(item)) {
                    type = TupLibraryObject::Svg;
                    objectIndex = sourceFrame->indexOf(svg);
                }

                QString objectId;
                if (type == TupLibraryObject::Item) {
                    TupGraphicObject *graphicObject = sourceFrame->graphicAt(objectIndex);
                    if (graphicObject)
                        objectId = graphicObject->objectId();
                } else if (TupSvgItem *svg = qgraphicsitem_cast<TupSvgItem *>(item)) {
                    objectId = svg->objectId();
                }

                if (objectId.trimmed().isEmpty() || objectIndex < 0)
                    continue;

                QString routeCopy = route;
                TupProjectRequest request = TupRequestBuilder::createItemRequest(
                            initScene, initLayer, initFrame, objectIndex, QPointF(),
                            scene->getSpaceContext(), type, TupProjectRequest::SetTween,
                            configPanel->tweenToXml(initScene, initLayer, initFrame,
                                                    tweenId, item->pos(), routeCopy),
                            QByteArray(), QString(), QString(), objectId);
                emit requested(&request);
            }
        } else {
            QDomDocument document;
            QDomElement root = document.createElement(QStringLiteral("tween_apply"));
            root.setAttribute(QStringLiteral("tween_id"), tweenId);
            root.setAttribute(QStringLiteral("target_layer"), initLayer);
            root.setAttribute(QStringLiteral("target_frame"), initFrame);
            QString representativeId;
            int representativeIndex = -1;
            bool valid = !objects.isEmpty();
            bool unchangedExistingTween = tweenAlreadyExists;
            foreach (QGraphicsItem *item, objects) {
                const int index = frame->indexOf(item);
                TupGraphicObject *object = index >= 0 ? frame->graphicAt(index) : nullptr;
                const QString objectId = object ? object->objectId().trimmed() : QString();
                if (objectId.isEmpty()) { valid = false; break; }
                if (representativeId.isEmpty()) {
                    representativeId = objectId;
                    representativeIndex = index;
                }
                qWarning() << "[P05-B03-TRACE-v1] local-apply"
                           << "existing" << tweenAlreadyExists << "object" << objectId
                           << "tween" << tweenId << "frameIndex" << initFrame
                           << "pos" << item->pos() << "transform" << item->transform()
                           << "sceneTransform" << item->sceneTransform()
                           << "pivot" << item->transformOriginPoint()
                           << "rotation" << item->rotation() << "scale" << item->scale()
                           << "sceneBounds" << item->sceneBoundingRect();
                const QString targetTweenXml = configPanel->tweenToXml(
                    initScene, initLayer, initFrame, tweenId, item->pos(), route);
                if (unchangedExistingTween) {
                    TupItemTweener *existingMemberTween = object->tweenById(tweenId);
                    if (!existingMemberTween) {
                        unchangedExistingTween = false;
                    } else {
                        QDomDocument currentDocument;
                        currentDocument.appendChild(existingMemberTween->toXml(currentDocument));
                        unchangedExistingTween = motionTweenXmlEqual(
                            currentDocument.toString(0), targetTweenXml);
                    }
                }
                QDomElement member = document.createElement(QStringLiteral("member"));
                member.setAttribute(QStringLiteral("object_id"), objectId);
                member.setAttribute(QStringLiteral("tween"), QString::fromLatin1(
                    targetTweenXml.toUtf8().toBase64()));
                root.appendChild(member);
            }
            if (!valid || representativeId.isEmpty()) {
                localTweenOperation = false;
                QApplication::restoreOverrideCursor();
                TOsd::self()->display(TOsd::Error, tr("Motion Apply requires valid native object IDs."));
                return;
            }
                const int total = initFrame + configPanel->totalSteps();
                const int framesNumber = framesCount();
                const bool needsFrameExtension = total > framesNumber;

            // An edited path was already committed as UpdateTweenPath when the
            // control point was released. If Apply contains the same complete
            // per-member representation, it is not a second domain operation.
                if (!unchangedExistingTween || needsFrameExtension) {
                document.appendChild(root);
                TupProjectRequest request = TupRequestBuilder::createItemRequest(
                    initScene, initLayer, initFrame, representativeIndex, QPointF(),
                    scene->getSpaceContext(), TupLibraryObject::Item,
                    TupProjectRequest::ApplyMotionTween, document.toString(0),
                    QByteArray(), QString(), QString(), representativeId);
                emit requested(&request);
            }
        }

        TupProjectRequest request;

        // Native Motion Apply already extends required timeline frames inside
        // one authoritative command and captures layer_counts in its snapshot
        // state. Emitting separate Frame/Add commands here would split Undo
        // history and let frame removal diverge from path restoration.
        if (containsSvgMembers) {
            int total = initFrame + configPanel->totalSteps();
            int framesNumber = framesCount();
            int layersCount = sceneData->layersCount();

            if (total >= framesNumber) {
                for (int i = framesNumber; i < total; i++) {
                    for (int j = 0; j < layersCount; j++) {
                        request = TupRequestBuilder::createFrameRequest(
                                    initScene, j, i, TupProjectRequest::Add, tr("Frame"));
                        emit requested(&request);
                    }
                }
            }
        }

        QString selection = QString::number(initLayer) + "," + QString::number(initLayer) + ","
                            + QString::number(initFrame) + "," + QString::number(initFrame);

        request = TupRequestBuilder::createFrameRequest(initScene, initLayer, initFrame,
                                                        TupProjectRequest::Select, selection);
        emit requested(&request);
    }

    localTweenOperation = false;
    refreshTweenList();
    setCurrentTween(tweenId);
    TOsd::self()->display(TOsd::Info, tr("Tween %1 applied!").arg(name));

    QApplication::restoreOverrideCursor();

    /*
    // SQA: Debugging code
    // QColor color = TAlgorithm::randomColor(false);
    QColor color = Qt::red;
    QPolygonF points = path->path().toFillPolygon();
    points.removeLast();
    for (int i=0; i<points.size(); i++) {
        QPen inkPen(color, 1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        TupEllipseItem *ellipse = new TupEllipseItem(QRectF(points.at(i), QSize(3, 3)));
        ellipse->setPen(inkPen);
        ellipse->setBrush(inkPen.brush());
        scene->addItem(ellipse);
    }
    */
}

/*
  This method updates the data of the path into the tool panel 
  and disables edition mode for nodes
*/

void MotionTweener::updatePath()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::updatePath()]";
    #endif

    if (linePath) {
        QPainterPath::Element e = linePath->path().elementAt(0);
        QPointF point = QPointF(e.x, e.y);
        if (point != firstNode) {
            int distanceX = static_cast<int> (point.x() - firstNode.x());
            int distanceY = static_cast<int> (point.y() - firstNode.y());
            firstNode = point;
            pathOffset = QPointF(distanceX, distanceY);

            if (objects.size() > 0) {
                int i = 0;
                foreach (QGraphicsItem *item, objects) {
                    item->moveBy(distanceX, distanceY);
                    if (i == 0) {
                        QRectF rect = item->sceneBoundingRect();
                        itemObjectReference = rect.center();
                    }
                    i++;
                }
            }
        }

        doList << linePath->path();

        configPanel->updateSteps(linePath);
        updateTweenPoints();
    }
}

// This method saves the settings of this plugin

void MotionTweener::saveConfig()
{
}

/* This method updates the workspace when the plugin changes the scene */

void MotionTweener::updateScene(TupGraphicsScene *scene)
{
    if (!configPanel || !scene || !scene->currentScene())
        return;

    mode = configPanel->mode();
    configPanel->updateTimelineContext(framesCount(), scene->currentFrameIndex());

    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::updateScene()] - Scene index ->" << scene->currentSceneIndex();
        qDebug() << "[Motion Tweener::updateScene()] - Current mode ->" << mode;
    #endif

    if (mode == TupToolPlugin::Edit) {
        int total = initFrame + configPanel->totalSteps();

        if (editMode == TupToolPlugin::Properties) {
            if (scene->currentFrameIndex() >= initFrame && scene->currentFrameIndex() < total) {
                if (linePath && nodesGroup) {
                    scene->addItem(linePath);
                    nodesGroup->createNodes(linePath);
                    nodesGroup->show();
                    nodesGroup->resizeNodes(realFactor);
                    nodesGroup->expandAllNodes();

                    removeTweenPoints();
                    paintTweenPoints();
                }
            }
        }
    } else if (mode == TupToolPlugin::Add) {
        if (editMode == TupToolPlugin::Properties) {
            linePath = nullptr;
            configPanel->clearData();
            configPanel->activateMode(TupToolPlugin::Selection);
            clearSelection();
            if (scene->currentFrameIndex() != initFrame)
                configPanel->setStartFrame(scene->currentFrameIndex());
            initFrame = scene->currentFrameIndex();
            setSelection();
        } else if (editMode == TupToolPlugin::Selection) {
            linePath = nullptr;
            if (scene->currentFrameIndex() != initFrame) {
                clearSelection();
                configPanel->setStartFrame(scene->currentFrameIndex());
            }
            initFrame = scene->currentFrameIndex();            
            #ifdef TUP_DEBUG
                qDebug() << "[Motion Tweener::updateScene()] - initFrame -> " << initFrame;
            #endif
            setSelection();
        }
    } else if (mode == TupToolPlugin::View) {
        // Snapshot recovery replaces the project model in place. If a local
        // optimistic RemoveTween was rejected, currentTween is NULL after the
        // local removal, but the authoritative snapshot may contain the tween
        // again. Rebind the manager to the restored model during the first
        // redraw after recovery.
        if (!currentTween && scene->currentScene())
            refreshTweenList();

        initFrame = scene->currentFrameIndex();
    }
}

void MotionTweener::updateMode(TupToolPlugin::Mode currentMode)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::updateMode()] - currentMode ->" << currentMode;
    #endif

    mode = currentMode;

    if (mode == TupToolPlugin::Edit)
        setEditEnv();
}

void MotionTweener::refreshTweenList()
{
    QList<QPair<QString, QString>> tweenList = scene->currentScene()->getTweenEntries(TupItemTweener::Motion);
    QString tweenId = configPanel->getTweenIdFromList();

    configPanel->loadTweenList(tweenList);

    if (tweenList.isEmpty()) {
        currentTween = nullptr;
        currentTweenId.clear();
        return;
    }

    TupItemTweener *selectedTween = scene->currentScene()->tweenById(tweenId);
    if (!selectedTween || selectedTween->getType() != TupItemTweener::Motion)
        tweenId = tweenList.at(0).second;

    setCurrentTween(tweenId);
}

void MotionTweener::refreshRebasedTween(const QString &tweenId)
{
    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    TupItemTweener *tween = sceneData ? sceneData->tweenById(tweenId) : nullptr;
    if (!tween) {
        refreshTweenList();
        return;
    }

    if (nodesGroup) {
        delete nodesGroup;
        nodesGroup = nullptr;
    }

    removeTweenPoints();

    if (guideLine) {
        if (guideLine->scene())
            guideLine->scene()->removeItem(guideLine);
        delete guideLine;
        guideLine = nullptr;
    }

    if (linePath) {
        if (linePath->scene())
            linePath->scene()->removeItem(linePath);
        delete linePath;
        linePath = nullptr;
    }

    objects.clear();
    currentTween = tween;
    currentTweenId = tween->tweenId().trimmed();

    // Authoritative refresh must not feed programmatic, one-based UI values
    // back into updateStartFrame(). Keep the domain indexes zero-based while
    // the Properties form is rebuilt from the authoritative tween.
    const bool signalsBlocked = configPanel->blockSignals(true);
    configPanel->setCurrentTween(currentTween);
    configPanel->refreshCurrentTweenProperties(framesCount());
    mode = TupToolPlugin::Edit;
    editMode = TupToolPlugin::Properties;
    // RebaseTween responses are delivered synchronously to all project
    // observers. Re-entering the project manager here with a Select request
    // can invalidate the outer TupProjectResponse before the remaining
    // observers receive it. Rebuild the Motion edit environment in place
    // without issuing a nested project command.
    loadEditEnvironment(false, false);

    configPanel->blockSignals(signalsBlocked);
}

void MotionTweener::removeTweenFromProject(const QString &tweenId)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::removeTweenFromProject()] - name ->" << tweenId;
    #endif

    TupScene *sceneData = scene->currentScene();
    TupItemTweener *tween = sceneData->tweenById(tweenId);
    if (!tween || tween->getType() != TupItemTweener::Motion) {
        #ifdef TUP_DEBUG
            qDebug() << "[Motion Tweener::removeTweenFromProject()] - Motion tween couldn't be found ->" << tweenId;
        #endif
        return;
    }

    const int tweenScene = tween->getInitScene();
    const int tweenLayer = tween->getInitLayer();
    const int tweenFrame = tween->getInitFrame();
    QList<QGraphicsItem *> tweenItems = sceneData->getItemsFromTweenId(tweenId);

    TupLayer *layer = sceneData->layerAt(tweenLayer);
    TupFrame *frame = layer ? layer->frameAt(tweenFrame) : nullptr;
    if (!frame) {
        #ifdef TUP_DEBUG
            qDebug() << "[Motion Tweener::removeTweenFromProject()] - Invalid tween frame ->"
                     << tweenScene << tweenLayer << tweenFrame;
        #endif
        return;
    }

    bool requestSent = false;
    foreach (QGraphicsItem *item, tweenItems) {
        TupLibraryObject::ObjectType type = TupLibraryObject::Item;
        int objectIndex = -1;
        QString objectId;

        if (TupSvgItem *svg = qgraphicsitem_cast<TupSvgItem *>(item)) {
            type = TupLibraryObject::Svg;
            objectIndex = frame->indexOf(svg);
            objectId = svg->objectId().trimmed();
            if (objectId.isEmpty())
                continue;
        } else {
            objectIndex = frame->indexOf(item);
            TupGraphicObject *graphicObject = frame->graphicAt(objectIndex);
            if (graphicObject)
                objectId = graphicObject->objectId().trimmed();

            if (objectId.isEmpty()) {
                #ifdef TUP_DEBUG
                    qWarning() << "[Motion Tweener::removeTweenFromProject()] - "
                                  "Native tween removal requires object_id at index ->"
                               << objectIndex;
                #endif
                continue;
            }
        }

        if (objectIndex < 0)
            continue;

        TupProjectRequest request = TupRequestBuilder::createItemRequest(
                                    tweenScene, tweenLayer, tweenFrame,
                                    objectIndex, QPointF(), scene->getSpaceContext(),
                                    type, TupProjectRequest::RemoveTween, tweenId,
                                    QByteArray::number(static_cast<int>(TupItemTweener::Motion)),
                                    QString(), QString(), objectId);
        emit requested(&request);
        requestSent = true;
    }

    if (requestSent) {
        foreach (QGraphicsView * view, scene->views()) {
            foreach (QGraphicsItem *item, view->scene()->items()) {
                QString tip = item->toolTip();
                if (tip.compare("Tweens: " + tr("Motion")) == 0) {
                    item->setToolTip("");
                } else {
                    if (tip.contains(tr("Motion"))) {
                        tip = tip.replace(tr("Motion") + ",", "");
                        tip = tip.replace(tr("Motion"), "");
                        if (tip.endsWith(","))
                            tip.chop(1);
                        item->setToolTip(tip);
                    }
                }
            }
        }
        emit tweenRemoved();
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[Motion Tweener::removeTweenFromProject()] - No tween removal request was sent ->" << tweenId;
        #endif
    }
}

void MotionTweener::removeTween(const QString &tweenId)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::removeTween()] - tween_id ->" << tweenId;
    #endif

    localTweenOperation = true;
    removeTweenFromProject(tweenId);
    localTweenOperation = false;
    applyReset();
    refreshTweenList();

    const QString nextTweenId = configPanel->getTweenIdFromList();
    if (!nextTweenId.isEmpty())
        setCurrentTween(nextTweenId);
}

TupItemTweener *MotionTweener::resolveMotionTween(const QString &preferredTweenId, bool syncContext)
{
    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    if (!sceneData) {
        currentTween = nullptr;
        currentTweenId.clear();
        return nullptr;
    }

    QString tweenId = preferredTweenId.trimmed();
    if (tweenId.isEmpty())
        tweenId = currentTweenId;

    if (tweenId.isEmpty() && configPanel)
        tweenId = configPanel->getTweenIdFromList().trimmed();

    TupItemTweener *resolved = nullptr;
    if (!tweenId.isEmpty())
        resolved = sceneData->tweenById(tweenId);

    if ((!resolved || resolved->getType() != TupItemTweener::Motion) && configPanel) {
        const QString tweenName = configPanel->currentTweenName().trimmed();
        if (!tweenName.isEmpty())
            resolved = sceneData->tween(tweenName, TupItemTweener::Motion);
    }

    if (!resolved || resolved->getType() != TupItemTweener::Motion) {
        currentTween = nullptr;
        if (!preferredTweenId.isEmpty())
            currentTweenId.clear();
        return nullptr;
    }

    currentTween = resolved;
    currentTweenId = resolved->tweenId().trimmed();
    if (syncContext) {
        initScene = resolved->getInitScene();
        initLayer = resolved->getInitLayer();
        initFrame = resolved->getInitFrame();
    }

    return resolved;
}

void MotionTweener::setCurrentTween(const QString &tweenId)
{
    if (resolveMotionTween(tweenId)) {
        configPanel->setCurrentTween(currentTween);
    } else {
        currentTween = nullptr;
        currentTweenId.clear();
        configPanel->setCurrentTween(nullptr);
    }
}

void MotionTweener::setEditEnv()
{
    // The existing tween already owns authoritative path geometry. Do not
    // reposition it to the first member returned by the scene query.
    loadEditEnvironment(true, false);
}

void MotionTweener::loadEditEnvironment(bool requestFrameSelection, bool alignPathToObject)
{
    TupItemTweener *editableTween = resolveMotionTween();
    if (!editableTween) {
        #ifdef TUP_DEBUG
            qWarning() << "[Motion Tweener::setEditEnv()] - Current tween is NULL!";
        #endif
        return;
    }

    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::setEditEnv()] - Loading tween ->" << editableTween->getTweenName();
    #endif

    initFrame = editableTween->getInitFrame();
    initLayer = editableTween->getInitLayer();
    initScene = editableTween->getInitScene();

    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::setEditEnv()] - initFrame -> " << initFrame;
        qDebug() << "[Motion Tweener::setEditEnv()] - initLayer -> " << initLayer;
        qDebug() << "[Motion Tweener::setEditEnv()] - initScene -> " << initScene;
    #endif

    if (requestFrameSelection
            && (initFrame != scene->currentFrameIndex()
                || initLayer != scene->currentLayerIndex()
                || initScene != scene->currentSceneIndex())) {
        QString selection = QString::number(initLayer) + "," + QString::number(initLayer) + ","
                            + QString::number(initFrame) + "," + QString::number(initFrame);

        TupProjectRequest request = TupRequestBuilder::createFrameRequest(initScene, initLayer, initFrame,
                                                                          TupProjectRequest::Select, selection);
        emit requested(&request);
    }

    mode = TupToolPlugin::Edit;

    TupScene *sceneData = scene->currentScene();
    objects = sceneData->getItemsFromTweenId(editableTween->tweenId());

    if (!objects.isEmpty()) {
        QGraphicsItem *item = objects.at(0);
        QRectF rect = item->sceneBoundingRect();
        itemObjectReference = rect.center();

        linePath = editableTween->graphicsPath();
        linePath->setZValue(baseZValue);

        QPainterPath::Element e = linePath->path().elementAt(0);
        firstNode = QPointF(e.x, e.y);

        if (alignPathToObject) {
            QPointF oldPos = QPointF(e.x, e.y);
            QPointF newPos = rect.center();

            int distanceX = static_cast<int> (newPos.x() - oldPos.x());
            int distanceY = static_cast<int> (newPos.y() - oldPos.y());
            linePath->moveBy(distanceX, distanceY);
            pathOffset = QPointF(distanceX, distanceY);
        } else {
            // An authoritative RebaseTween already carries the exact Motion path
            // geometry. During an external rebase the local canvas may still be
            // displaying the previous frame until the queued frame-follow runs,
            // so anchoring the path to the currently rendered object would
            // translate valid authoritative geometry to a stale presentation
            // position. Keep the authoritative path coordinates unchanged.
            pathOffset = QPointF(0, 0);
        }

        QColor pathColor = configPanel->getPathColor();
        pathColor.setAlpha(200);
        QPen pen(QBrush(pathColor), configPanel->getPathThickness(), Qt::DashDotLine, Qt::RoundCap, Qt::RoundJoin);
        linePath->setPen(pen);

        setTweenPath();

        int index = linePath->path().elementCount() - 1;
        QPainterPath::Element lastElement = linePath->path().elementAt(index);
        QPointF lastNode = QPointF(lastElement.x, lastElement.y);
        currentPoint = lastNode;

        doList.clear();
        doList << linePath->path();

        setGuideLine(pathColor, lastNode + pathOffset);
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[Motion Tweener::setEditEnv()] - Fatal Error: Motion tween wasn't found -> "
                     << editableTween->getTweenName();
        #endif
    }
}

// The active layer is the source of truth at the Add Tween boundary.
void MotionTweener::prepareNewTweenContext()
{
    if (!configPanel || !scene || !scene->currentScene())
        return;

    initScene = scene->currentSceneIndex();
    initLayer = scene->currentLayerIndex();
    initFrame = scene->currentFrameIndex();
    configPanel->updateTimelineContext(framesCount(), initFrame);
}

int MotionTweener::framesCount()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::framesCount()]";
    #endif

    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    TupLayer *layer = sceneData ? sceneData->layerAt(scene->currentLayerIndex()) : nullptr;
    return layer ? qMax(1, layer->framesCount()) : 1;
}

/* This method clear selection */

void MotionTweener::clearSelection()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::clearSelection()]";
    #endif

    if (objects.size() > 0) {
        foreach (QGraphicsItem *item, objects) {
            if (item->isSelected())
                item->setSelected(false);
        }
        objects.clear();
        configPanel->notifySelection(false);
    }
}

// This method disables object selection

void MotionTweener::disableSelection()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::disableSelection()]";
    #endif

    foreach (QGraphicsView *view, scene->views()) {
        view->setDragMode (QGraphicsView::NoDrag);
        foreach (QGraphicsItem *item, view->scene()->items()) {
            item->setFlag(QGraphicsItem::ItemIsSelectable, false);
            item->setFlag(QGraphicsItem::ItemIsMovable, false);
        }
    }
}

void MotionTweener::sceneResponse(const TupSceneResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::sceneResponse()]";
    #endif

    if ((response->getAction() == TupProjectRequest::Remove || response->getAction() == TupProjectRequest::Reset)
        && (scene->currentSceneIndex() == response->getSceneIndex())) {
        init(scene);
    }

    if (response->getAction() == TupProjectRequest::Select)
        init(scene);
}

void MotionTweener::layerResponse(const TupLayerResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::layerResponse()]";
    #endif

    if (response->getAction() == TupProjectRequest::Remove)
        init(scene);
}

void MotionTweener::frameResponse(const TupFrameResponse *response)
{
    if (response->getAction() == TupProjectRequest::Reset && scene && configPanel
            && scene->currentSceneIndex() == response->getSceneIndex()) {
        // The frame remains in Undo storage, but its tweens are no longer active.
        // Rebuild the editor list and discard references to the old selection.
        clearSelection();
        currentTween = nullptr;
        currentTweenId.clear();
        configPanel->setCurrentTween(nullptr);
        init(scene);
        return;
    }

    if (configPanel && scene && scene->currentScene())
        configPanel->updateTimelineContext(framesCount(), scene->currentFrameIndex());

    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::frameResponse()] - index ->" << response->getFrameIndex();
    #endif

    if (response->getAction() == TupProjectRequest::Remove && scene->currentLayerIndex() == response->getLayerIndex()) {
        isPathInScene = false;
        init(scene);

        if (initFrame != scene->currentFrameIndex()) {
            TupItemTweener *editableTween = resolveMotionTween();
            if (!editableTween)
                return;

            QString selection = QString::number(initLayer) + "," + QString::number(initLayer) + ","
                                + QString::number(initFrame) + "," + QString::number(initFrame);

            TupProjectRequest request = TupRequestBuilder::createFrameRequest(editableTween->getInitScene(),
                                                                              editableTween->getInitLayer(),
                                                                              editableTween->getInitFrame(),
                                                                              TupProjectRequest::Select, selection);
            emit requested(&request);
        }
        return;
    }

    if (response->getAction() == TupProjectRequest::Select) {
        if (mode == TupToolPlugin::Edit) {
            if (editMode == TupToolPlugin::Properties)
                paintTweenPoints();
        }

        if (initLayer != response->getLayerIndex() || initScene != response->getSceneIndex()) {
            resetGUI();
            init(scene);
        }
    }
}

void MotionTweener::itemResponse(const TupItemResponse *response)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::itemResponse()] - index ->" << response->getItemIndex();
    #endif

    // Atomic Motion Apply (including authoritative Undo/Redo) changes tween
    // membership without separate SetTween/RemoveTween responses. The manager
    // must reflect the model immediately, including a removed selected tween.
    if (response->getAction() == TupProjectRequest::ApplyMotionTween) {
        if (localTweenOperation)
            return;

        auto deferAuthoritativeRefresh = [this](const QString &tweenId) {
            if (tweenId.isEmpty())
                return;
            QTimer::singleShot(0, this, [this, tweenId]() {
                TupScene *sceneData = scene ? scene->currentScene() : nullptr;
                if (configPanel->mode() == TupToolPlugin::Edit
                        && sceneData && sceneData->tweenById(tweenId)) {
                    refreshRebasedTween(tweenId);
                } else {
                    refreshTweenList();
                }
            });
        };

        const QString selectedId = configPanel->getTweenIdFromList().trimmed();
        const QString editedTweenId = !selectedId.isEmpty() ? selectedId : currentTweenId;
        TupScene *sceneData = scene ? scene->currentScene() : nullptr;
        TupItemTweener *selected = sceneData && !selectedId.isEmpty()
                ? sceneData->tweenById(selectedId) : nullptr;
        TupItemTweener *edited = sceneData && !editedTweenId.isEmpty()
                ? sceneData->tweenById(editedTweenId) : nullptr;
        if (configPanel->mode() == TupToolPlugin::Edit && !selected) {
            // The edited tween was removed by Undo. Clear the editor's
            // canvas path and nodes before resetting the properties UI.
            // This is local presentation cleanup, not a project command.
            resetGUI();
            configPanel->resetUI();
            mode = TupToolPlugin::View;
            editMode = TupToolPlugin::None;
            currentTween = nullptr;
            currentTweenId.clear();
            objects.clear();
        }
        // A remote Apply or authoritative Undo/Redo may replace the tween's
        // representation while its properties editor is open. Refresh that
        // editor from the current model, not from cached local step values.
        // Do not rebuild an unrelated tween's in-progress edit.
        QString affectedTweenId;
        QDomDocument applyDocument;
        if (applyDocument.setContent(response->getArg().toString()))
            affectedTweenId = applyDocument.documentElement()
                    .attribute(QStringLiteral("tween_id")).trimmed();
        if (configPanel->mode() == TupToolPlugin::Edit && selected
                && !selectedId.isEmpty()
                && (affectedTweenId.isEmpty() || selectedId == affectedTweenId)) {
            // Some authoritative restore paths may not expose tween_id in arg
            // consistently across local result/event handlers. When the edited
            // tween still exists, always reload its properties from model state.
            refreshRebasedTween(selectedId);
            deferAuthoritativeRefresh(selectedId);
        } else if (configPanel->mode() == TupToolPlugin::Edit
                   && edited && !editedTweenId.isEmpty()
                   && (affectedTweenId.isEmpty() || editedTweenId == affectedTweenId)) {
            // Fallback when tween manager selection is temporarily unavailable
            // during authoritative Undo/Redo propagation.
            refreshRebasedTween(editedTweenId);
            deferAuthoritativeRefresh(editedTweenId);
        }
        refreshTweenList();
        return;
    }

    if (response->getAction() == TupProjectRequest::SetTween
            || response->getAction() == TupProjectRequest::RebaseTween
            || response->getAction() == TupProjectRequest::RemoveTween) {
        if (localTweenOperation)
            return;

        QString affectedTweenId;
        if (response->getAction() == TupProjectRequest::RemoveTween) {
            affectedTweenId = response->getArg().toString().trimmed();
        } else if (response->getAction() == TupProjectRequest::RebaseTween) {
            QDomDocument rebaseDocument;
            if (rebaseDocument.setContent(response->getArg().toString())) {
                affectedTweenId = rebaseDocument.documentElement()
                        .attribute(QStringLiteral("tween_id")).trimmed();
            }
        } else {
            QDomDocument tweenDocument;
            if (tweenDocument.setContent(response->getArg().toString()))
                affectedTweenId = tweenDocument.documentElement().attribute(QStringLiteral("tween_id")).trimmed();
        }

        const QString selectedTweenId = configPanel->getTweenIdFromList().trimmed();
        const bool editingAffectedTween = configPanel->mode() == TupToolPlugin::Edit
                && !affectedTweenId.isEmpty()
                && selectedTweenId == affectedTweenId;

        const bool tweenWasRemoved = response->getAction() == TupProjectRequest::RemoveTween
                && response->getMode() != TupProjectResponse::Undo;

        if (tweenWasRemoved) {
            // Reconcile presentation only after the domain RemoveTween result.
            // Shared with Rotation, Scale, Shear, Opacity and Coloring.
            TweenItemRelease::reconcile(scene, response, TupItemTweener::Motion, tr("Motion"));
        }

        if (editingAffectedTween) {
            if (response->getAction() == TupProjectRequest::RebaseTween
                    && !affectedTweenId.isEmpty()) {
                refreshRebasedTween(affectedTweenId);
                if (response->external())
                    emit rebasedFrameFollowRequested(initFrame, initLayer, initScene);
            } else if (response->getAction() == TupProjectRequest::SetTween
                       && !affectedTweenId.isEmpty()) {
                refreshRebasedTween(affectedTweenId);
            } else {
                currentTween = nullptr;
                currentTweenId.clear();
                init(scene);
            }
        } else {
            refreshTweenList();
        }
        return;
    }

    if (response->getAction() == TupProjectRequest::UpdateTweenPath
            && (response->external()
                || response->getMode() == TupProjectResponse::Undo
                || response->getMode() == TupProjectResponse::Redo)) {
        // The domain executor has already restored the authoritative tween
        // snapshot. Never replay independent plugin-local path history here.
        // Leave local optimistic Do untouched while updateTweenPath() is on
        // the stack, because rebuilding linePath then would invalidate its
        // active mouse-release handler.
        const QString selectedTweenId = configPanel->getTweenIdFromList().trimmed();
        const QString editedTweenId = !selectedTweenId.isEmpty()
                ? selectedTweenId : currentTweenId;
        TupScene *sceneData = scene ? scene->currentScene() : nullptr;
        if (!editedTweenId.isEmpty() && sceneData
                && sceneData->tweenById(editedTweenId)
                && configPanel->mode() == TupToolPlugin::Edit) {
            refreshRebasedTween(editedTweenId);
            QTimer::singleShot(0, this, [this, editedTweenId]() {
                TupScene *deferredScene = scene ? scene->currentScene() : nullptr;
                if (configPanel->mode() == TupToolPlugin::Edit
                        && deferredScene && deferredScene->tweenById(editedTweenId)) {
                    refreshRebasedTween(editedTweenId);
                } else {
                    refreshTweenList();
                }
            });
        } else {
            refreshTweenList();
        }
    }
}

TupToolPlugin::Mode MotionTweener::currentMode()
{
    return mode;
}

TupToolPlugin::EditMode MotionTweener::currentEditMode()
{
    return editMode;
}

void MotionTweener::removeTweenPoints()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::removeTweenPoints()]";
    #endif

    int total = dots.size();
    for (int i=0; i<total; i++) {
        TupEllipseItem *dot = dots.at(i);
        if (!dot)
            continue;
        if (dot->scene())
            dot->scene()->removeItem(dot);
        delete dot;
    }
    dots.clear();
}

void MotionTweener::paintTweenPoints()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::paintTweenPoints()]";
    #endif

    // Edit mode can synchronously select its start frame before loadEditEnvironment()
    // has created linePath. The later setTweenPath() call paints the points once
    // that path is ready; never dereference it during the nested frame response.
    if (!linePath)
        return;

    if (dots.isEmpty()) {
        QColor color = Qt::black;
        QList<QPointF> points = configPanel->tweenPoints();
        int total = points.size();
        for (int i=0; i < total; i++) {
            QPen inkPen(color, 1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            const QPointF scenePoint = linePath->mapToScene(points.at(i));
            TupEllipseItem *ellipse = new TupEllipseItem(QRectF(scenePoint - QPointF(2,2), QSize(4, 4)));
            ellipse->setPen(inkPen);
            ellipse->setBrush(inkPen.brush());
            scene->addItem(ellipse);
            dots << ellipse;
        }
    } 

    if (nodesGroup) {
        if (nodesGroup->nodesTotalCount() == 4)
            configPanel->enableSaveOption(true);
    } else {
        if (mode == TupToolPlugin::Add)
            configPanel->enableSaveOption(false);
    }
}

void MotionTweener::updateTweenPoints()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::updateTweenPoints()]";
    #endif

    removeTweenPoints();
    paintTweenPoints();
}

void MotionTweener::resizeNode(qreal scaleFactor)
{
    realFactor = scaleFactor;
    if (nodesGroup)
        nodesGroup->resizeNodes(scaleFactor);
}

void MotionTweener::updateZoomFactor(qreal scaleFactor)
{
    realFactor = scaleFactor;
}

void MotionTweener::updatePathThickness(int thickness)
{
    if (linePath) {
        QPen pen = linePath->pen();
        pen.setWidth(thickness);
        linePath->setPen(pen);
    }
}

void MotionTweener::updatePathColor(const QColor &color)
{
    if (linePath) {
        QPen pen = linePath->pen();
        pen.setColor(color);
        linePath->setPen(pen);
    }
}

void MotionTweener::keyPressEvent(QKeyEvent *event)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::keyPressEvent()] - key ->" << event->key();
    #endif

    if (editMode == TupToolPlugin::Properties) {
        if (event->key() == Qt::Key_Control) {
            lineStraightMode = true;
            if (guideLine)
                scene->addItem(guideLine);
        }
    }
}

void MotionTweener::keyReleaseEvent(QKeyEvent *event)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::keyReleaseEvent()] - key ->" << event->key();
    #endif

    if (editMode == TupToolPlugin::Properties) {
        if (event->key() == Qt::Key_Control) {
            lineStraightMode = false;
            if (guideLine && guideLine->scene())
                guideLine->scene()->removeItem(guideLine);
        }
    }
}

void MotionTweener::updatePos(QPointF pos)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Motion Tweener::updatePos()] - pos ->" << pos;
        qDebug() << "[Motion Tweener::updatePos()] - currentPoint.x() ->" << currentPoint.x();
        qDebug() << "[Motion Tweener::updatePos()] - currentPoint.y() ->" << currentPoint.y();
    #endif

    if (editMode == TupToolPlugin::Selection)
        return;

    if (linePath) {
        QLineF lineVar;
        if (lineStraightMode) {
            qreal dx = pos.x() - currentPoint.x();
            qreal dy = pos.y() - currentPoint.y();
            qreal m = fabs(dx/dy);

            if (m > 1) {
                lineVar = QLineF(currentPoint.x(), currentPoint.y(), pos.x(), currentPoint.y());
                lastPoint = QPointF(pos.x(), currentPoint.y());
            } else {
                lineVar = QLineF(currentPoint.x(), currentPoint.y(), currentPoint.x(), pos.y());
                lastPoint = QPointF(currentPoint.x(), pos.y());
            }

            if (guideLine)
                guideLine->setLine(lineVar);
        }
    }
}

