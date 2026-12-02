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

#include "shear_tweener.h"
#include "taction.h"
#include "tosd.h"
#include "tupinputdeviceinformation.h"
#include "tupbrushmanager.h"
#include "tupgraphicsscene.h"
#include "tupgraphicobject.h"
#include "tweenitemrelease.h"
#include "tupsvgitem.h"
#include "tuppathitem.h"
#include "tuppixmapitem.h"
#include "tupitemtweener.h"
#include "tuprequestbuilder.h"
#include "tupprojectrequest.h"
#include "tuplibraryobject.h"
#include "tupscene.h"
#include "tuplayer.h"
#include "talgorithm.h"

#include <QMessageBox>
#include <QDir>
#include <QGraphicsItemGroup>
#include <QGraphicsScene>

ShearTweener::ShearTweener(): TupToolPlugin()
{
    setupActions();

    configPanel = nullptr;
    scene = nullptr;
    framesTotal = 1;
    target = nullptr;
    currentTween = nullptr;
}

ShearTweener::~ShearTweener()
{
}

/* This method initializes the plugin */

void ShearTweener::init(TupGraphicsScene *gScene)
{
    scene = gScene;
    objects.clear();
    currentTween = nullptr;
    configPanel->setCurrentTween(nullptr);

    if (target) {
        if (target->scene() == scene)
            scene->removeItem(target);
        delete target.data();
        target = nullptr;
    }

    mode = TupToolPlugin::View;
    editMode = TupToolPlugin::None;
    baseZValue = ZLAYER_BASE + (scene->currentScene()->layersCount() * ZLAYER_LIMIT);
    initFrame = scene->currentFrameIndex();
    initLayer = scene->currentLayerIndex();
    initScene = scene->currentSceneIndex();

    configPanel->resetUI();

    QList<QPair<QString, QString>> tweenList = scene->currentScene()->getTweenEntries(TupItemTweener::Shear);
    if (tweenList.size() > 0) {
        configPanel->loadTweenList(tweenList);
        setCurrentTween(tweenList.at(0).second);
    } else {
        configPanel->activeButtonsPanel(false);
    }

    framesTotal = framesCount();
    configPanel->initStartCombo(framesTotal, initFrame);
}

void ShearTweener::updateInitFrame(int index)
{
     if ((initFrame != index) && (index >= 0))
         initFrame = index;
}

/* This method returns the plugin name */

QList<TAction::ActionId> ShearTweener::keys() const
{
    return QList<TAction::ActionId>() << TAction::Shear;
}

/* This method makes an action when the mouse is pressed on the workspace 
 * depending on the active mode: Selecting an object or Creating a path  
*/

void ShearTweener::press(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *gScene)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Shear Tweener::press()]";
    #endif

    Q_UNUSED(input)
    Q_UNUSED(brushManager)
    Q_UNUSED(gScene)
}

/* This method is executed while the mouse is pressed and on movement */

void ShearTweener::move(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *gScene)
{
    Q_UNUSED(input)
    Q_UNUSED(brushManager)
    Q_UNUSED(gScene)
}

/* This method finishes the action started on the press method depending
 * on the active mode: Selecting an object or Creating a path
*/

void ShearTweener::release(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *gScene)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Shear Tweener::release()]";
    #endif

    Q_UNUSED(input);
    Q_UNUSED(brushManager);

    if (gScene->currentFrameIndex() == initFrame) {
        if (editMode == TupToolPlugin::Selection) {
            #ifdef TUP_DEBUG
                qDebug() << "[Shear Tweener::release()] - Tracing selection mode";
            #endif
            if (gScene->selectedItems().size() > 0) {
                #ifdef TUP_DEBUG
                    qDebug() << "[Shear Tweener::release()] - selection size -> " << gScene->selectedItems().size();
                #endif
                objects = gScene->selectedItems();
                foreach (QGraphicsItem *item, objects) {
                    QString tip = item->toolTip();
                    if (tip.contains(tr("Shear"))) {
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
                        msgBox.move(static_cast<int>((screenWidth - msgBox.width())/2),
                                    static_cast<int>((screenHeight - msgBox.height())/2));
                        msgBox.exec();

                        objects.clear();
                        gScene->clearSelection();
                        return;
                    }
                }
                #ifdef TUP_DEBUG
                    qDebug() << "[Shear Tweener::release()] - Notifying selection...";
                #endif
                configPanel->notifySelection(true);
                QGraphicsItem *item = objects.at(0);
                QRectF rect = item->sceneBoundingRect();
                origin = rect.center();
            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[Shear Tweener::release()] - Selection mode: no items selected";
                #endif
            }
        }
    }
}

/* This method returns the list of actions defined in this plugin */

QMap<TAction::ActionId, TAction *> ShearTweener::actions() const
{
    return shearActions;
}

TAction * ShearTweener::getAction(TAction::ActionId toolId)
{
    return shearActions[toolId];
}

/* This method returns the list of actions defined in this plugin */

int ShearTweener::toolType() const
{
    return TupToolInterface::Tweener;
}

/* This method returns the tool panel associated to this plugin */

QWidget *ShearTweener::configurator()
{
    if (!configPanel) {
        mode = TupToolPlugin::View;

        configPanel = new ShearConfigurator;
        connect(configPanel, SIGNAL(newTweenContextRequested()),
                this, SLOT(prepareNewTweenContext()), Qt::DirectConnection);
        connect(configPanel, SIGNAL(initFrameChanged(int)), this, SLOT(updateInitFrame(int)));
        connect(configPanel, SIGNAL(clickedApplyTween()), this, SLOT(applyTween()));
        connect(configPanel, SIGNAL(clickedSelect()), this, SLOT(setSelection()));
        connect(configPanel, SIGNAL(clickedResetInterface()), this, SLOT(applyReset()));
        connect(configPanel, SIGNAL(setMode(TupToolPlugin::Mode)), this, SLOT(updateMode(TupToolPlugin::Mode)));
        connect(configPanel, SIGNAL(clickedDefineProperties()), this, SLOT(setPropertiesMode()));
        connect(configPanel, SIGNAL(getTweenData(const QString &)), this, SLOT(setCurrentTween(const QString &)));
        connect(configPanel, SIGNAL(clickedRemoveTween(const QString &)), this, SLOT(removeTween(const QString &)));
    } 

    return configPanel;
}

/* This method is called when there's a change on/of scene */
void ShearTweener::aboutToChangeScene(TupGraphicsScene *)
{
}

/* This method is called when this plugin is off */

void ShearTweener::aboutToChangeTool()
{
    if (editMode == TupToolPlugin::Selection) {
        clearSelection();
        disableSelection();

        return;
    }

    if (editMode == TupToolPlugin::Properties && target) {
        if (target->scene() == scene)
            scene->removeItem(target);
        delete target.data();
        target = nullptr;
    }
}

/* This method defines the actions contained in this plugin */

void ShearTweener::setupActions()
{
    realFactor = 1;
    QString name = tr("Shear Tween");
    QString shortcut = tr("Shift+H");

    TAction *action = new TAction(QPixmap(ICONS_DIR + "shear_tween.png"), name, this);
    action->setCursor(QCursor(kAppProp->themeDir() + "cursors/tweener.png", 0, 0));
    action->setShortcut(QKeySequence(shortcut));
    action->setToolTip(name + " - " + shortcut);
    action->setActionId(TAction::Shear);

    shearActions.insert(TAction::Shear, action);
}

/* This method saves the settings of this plugin */

void ShearTweener::saveConfig()
{
}

/* This method updates the workspace when the plugin changes the scene */

void ShearTweener::updateScene(TupGraphicsScene *scene)
{
    if (!configPanel || !scene || !scene->currentScene())
        return;

    mode = configPanel->mode();
    configPanel->updateTimelineContext(framesCount(), scene->currentFrameIndex());

    // As in Rotation, an ordinary canvas refresh must not discard an
    // unapplied origin drag. Reattach the *same* live Target when detached;
    // reconstruct from authoritative state only if Qt destroyed it.
    if (mode == TupToolPlugin::Edit && editMode == TupToolPlugin::Properties
            && scene && scene->currentSceneIndex() == initScene
            && scene->currentLayerIndex() == initLayer
            && scene->currentFrameIndex() >= initFrame
            && scene->currentFrameIndex() < initFrame + configPanel->totalSteps()) {
        if (target && !target->scene()) {
            scene->addItem(target.data());
        } else if (target && target->scene() != scene) {
            QGraphicsScene *ownerScene = target->scene();
            ownerScene->removeItem(target.data());
            delete target.data();
            target = nullptr;
        }
        if (!target) {
            const QString tweenId = configPanel->getTweenIdFromList().trimmed();
            TupScene *sceneData = scene->currentScene();
            if (sceneData && !tweenId.isEmpty()
                    && sceneData->tweenById(tweenId))
                refreshAuthoritativeTween(tweenId);
        }
    }

    if (mode == TupToolPlugin::Add) {
        const int frameIndex = scene->currentFrameIndex();
        if (editMode == TupToolPlugin::Properties && frameIndex != initFrame) {
            // A pending tween belongs to its selected objects' frame.
            // Re-select objects only on actual frame navigation, not growth.
            configPanel->activateMode(TupToolPlugin::Selection);
            clearSelection();
            configPanel->setStartFrame(frameIndex);
            initFrame = frameIndex;
            setSelection();
        } else if (editMode == TupToolPlugin::Selection) {
            if (frameIndex != initFrame) {
                clearSelection();
                configPanel->setStartFrame(frameIndex);
            }
            initFrame = frameIndex;
            setSelection();
        }
    } else if (mode == TupToolPlugin::View) {
        // Track selection without rewriting an existing or pending property.
        initFrame = scene->currentFrameIndex();
    }
}

void ShearTweener::setCurrentTween(const QString &tweenId)
{
    TupScene *sceneData = scene->currentScene();
    currentTween = sceneData->tweenById(tweenId);
    if (currentTween && currentTween->getType() == TupItemTweener::Shear)
        configPanel->setCurrentTween(currentTween);
    else
        currentTween = nullptr;
}

// The active layer is the source of truth at the Add Tween boundary.
void ShearTweener::prepareNewTweenContext()
{
    if (!configPanel || !scene || !scene->currentScene())
        return;

    initScene = scene->currentSceneIndex();
    initLayer = scene->currentLayerIndex();
    initFrame = scene->currentFrameIndex();
    configPanel->updateTimelineContext(framesCount(), initFrame);
}

int ShearTweener::framesCount()
{
    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    TupLayer *layer = sceneData ? sceneData->layerAt(scene->currentLayerIndex()) : nullptr;
    return layer ? qMax(1, layer->framesCount()) : 1;
}

/* This method clears selection */

void ShearTweener::clearSelection()
{
    if (objects.size() > 0) {
        foreach (QGraphicsItem *item, objects) {
            if (item->isSelected())
                item->setSelected(false);
        }
        objects.clear();
        configPanel->notifySelection(false);
    }
}

/* This method disables object selection */

void ShearTweener::disableSelection()
{
    foreach (QGraphicsView *view, scene->views()) {
        view->setDragMode (QGraphicsView::NoDrag);
        foreach (QGraphicsItem *item, view->scene()->items()) {
            item->setFlag(QGraphicsItem::ItemIsSelectable, false);
            item->setFlag(QGraphicsItem::ItemIsMovable, false);
        }
    }
}

/* This method initializes the "Select object" mode */

void ShearTweener::setSelection()
{
    if (target) {
        if (target->scene() == scene)
            scene->removeItem(target);
        delete target.data();
        target = nullptr;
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
        configPanel->notifySelection(true);
    }
}

void ShearTweener::setPropertiesMode()
{
    editMode = TupToolPlugin::Properties;
    disableSelection();

    addTarget();
}

/* This method resets this plugin */

void ShearTweener::applyReset()
{
    if ((mode == TupToolPlugin::Edit || mode == TupToolPlugin::Add)
            && editMode == TupToolPlugin::Properties && target) {
        if (target->scene() == scene)
            scene->removeItem(target);
        delete target.data();
        target = nullptr;
    }

    disableSelection();
    clearSelection();

    mode = TupToolPlugin::View;
    editMode = TupToolPlugin::None;

    initFrame = scene->currentFrameIndex();
    initLayer = scene->currentLayerIndex();
    initScene = scene->currentSceneIndex();
}

/* This method applies to the project, the Tween created from this plugin */

void ShearTweener::applyTween()
{
    QApplication::setOverrideCursor(QCursor(Qt::WaitCursor));

    QString name = configPanel->currentTweenName();
    if (name.length() == 0) {
        TOsd::self()->display(TOsd::Warning, tr("Tween name is missing!"));
        QApplication::restoreOverrideCursor();
        return;
    }

    TupItemTweener *identityTween = nullptr;
    if (mode == TupToolPlugin::Edit) {
        TupScene *sceneData = scene ? scene->currentScene() : nullptr;
        const QString selectedTweenId = configPanel->getTweenIdFromList().trimmed();
        if (sceneData && !selectedTweenId.isEmpty()) {
            identityTween = sceneData->tweenById(selectedTweenId);
            if (identityTween && identityTween->getType() != TupItemTweener::Shear)
                identityTween = nullptr;
        }
    }

    const bool tweenAlreadyExists = identityTween != nullptr;
    const QString sourceTweenName = tweenAlreadyExists ? identityTween->getTweenName() : name;
    QString tweenId;
    if (tweenAlreadyExists) {
        currentTween = identityTween;
        tweenId = currentTween->tweenId().trimmed();
        if (tweenId.isEmpty()) {
            #ifdef TUP_DEBUG
                qWarning() << "[Shear Tweener::applyTween()] - Existing tween is missing tween_id ->" << sourceTweenName;
            #endif
            QApplication::restoreOverrideCursor();
            return;
        }
    } else {
        tweenId = TupItemTweener::createTweenId();
    }

    // The green Target reports a scene-space position. Preserve it before
    // synchronous SetTween responses can refresh the editor and the model.
    // Target::positionUpdated() supplies the mouse-release cursor position,
    // which can differ from the target center by the initial grab offset.
    // Serialize the actual origin handle position, not the cursor position.
    const QPointF requestedSceneOrigin = target ? target->scenePos() : origin;

    bool semanticRebase = false;

    // Tween is new
    if (!tweenAlreadyExists) {
        initFrame = scene->currentFrameIndex();
        initLayer = scene->currentLayerIndex();
        initScene = scene->currentSceneIndex();

        QDomDocument applyDocument;
        QDomElement root = applyDocument.createElement(QStringLiteral("tween_apply"));
        root.setAttribute(QStringLiteral("tween_id"), tweenId);
        root.setAttribute(QStringLiteral("target_layer"), initLayer);
        root.setAttribute(QStringLiteral("target_frame"), initFrame);

        QString representativeObjectId;
        int representativeObjectIndex = -1;
        TupLibraryObject::ObjectType representativeType = TupLibraryObject::Item;

        foreach (QGraphicsItem *item, objects) {
            TupLibraryObject::ObjectType type = TupLibraryObject::Item;
            int objectIndex = scene->currentFrame()->indexOf(item);
            QPointF pos = item->mapFromParent(origin);
            QString objectId;

            if (TupSvgItem *svg = qgraphicsitem_cast<TupSvgItem *>(item)) {
                type = TupLibraryObject::Svg;
                objectIndex = scene->currentFrame()->indexOf(svg);
                objectId = svg->objectId().trimmed();
            } else {
                if (qgraphicsitem_cast<QGraphicsItemGroup *>(item)
                        || qgraphicsitem_cast<TupPathItem *>(item)) {
                    pos = origin;
                }

                TupGraphicObject *graphicObject = scene->currentFrame()->graphicAt(objectIndex);
                objectId = graphicObject ? graphicObject->objectId().trimmed() : QString();
            }

            if (objectIndex < 0 || objectId.isEmpty()) {
                TOsd::self()->display(TOsd::Error, tr("Shear tween members require object identities."));
                QApplication::restoreOverrideCursor();
                return;
            }

            if (representativeObjectId.isEmpty()) {
                representativeObjectId = objectId;
                representativeObjectIndex = objectIndex;
                representativeType = type;
            }

            const QString targetTweenXml = configPanel->tweenToXml(
                        initScene, initLayer, initFrame, tweenId, pos);
            QDomElement member = applyDocument.createElement(QStringLiteral("member"));
            member.setAttribute(QStringLiteral("object_id"), objectId);
            member.setAttribute(QStringLiteral("object_type"),
                                type == TupLibraryObject::Svg
                                ? QStringLiteral("svg")
                                : QStringLiteral("item"));
            member.setAttribute(QStringLiteral("tween"),
                                QString::fromLatin1(targetTweenXml.toUtf8().toBase64()));
            root.appendChild(member);
        }

        if (representativeObjectId.isEmpty()) {
            TOsd::self()->display(TOsd::Error, tr("Shear tween apply payload is empty."));
            QApplication::restoreOverrideCursor();
            return;
        }

        applyDocument.appendChild(root);
        TupProjectRequest request = TupRequestBuilder::createItemRequest(
                    initScene, initLayer, initFrame, representativeObjectIndex,
                    QPointF(), scene->getSpaceContext(), representativeType,
                    TupProjectRequest::ApplyMotionTween, applyDocument.toString(0),
                    QByteArray(), QString(), QString(), representativeObjectId);
        emit requested(&request);
    } else { // Tween already exists
        const int previousInitFrame = currentTween->getInitFrame();
        const int previousInitLayer = currentTween->getInitLayer();

        initFrame = configPanel->startFrame();
        initLayer = previousInitLayer;
        initScene = scene->currentSceneIndex();

        if (initFrame != previousInitFrame) {
            semanticRebase = true;

            TupScene *sceneData = scene->currentScene();
            TupLayer *layer = sceneData->layerAt(previousInitLayer);
            TupFrame *sourceFrame = layer ? layer->frameAt(previousInitFrame) : nullptr;
            if (!sourceFrame) {
                TOsd::self()->display(TOsd::Error, tr("Shear tween source frame is unavailable!"));
                QApplication::restoreOverrideCursor();
                return;
            }

            QDomDocument rebaseDocument;
            QDomElement root = rebaseDocument.createElement(QStringLiteral("tween_rebase"));
            root.setAttribute(QStringLiteral("tween_id"), tweenId);
            root.setAttribute(QStringLiteral("target_layer"), initLayer);
            root.setAttribute(QStringLiteral("target_frame"), initFrame);

            QString representativeObjectId;
            int representativeObjectIndex = -1;
            TupLibraryObject::ObjectType representativeType = TupLibraryObject::Item;

            foreach (QGraphicsItem *item, objects) {
                TupLibraryObject::ObjectType type = TupLibraryObject::Item;
                int sourceIndex = sourceFrame->indexOf(item);
                QString objectId;

                if (TupSvgItem *svg = qgraphicsitem_cast<TupSvgItem *>(item)) {
                    type = TupLibraryObject::Svg;
                    sourceIndex = sourceFrame->indexOf(svg);
                    objectId = svg->objectId().trimmed();
                } else {
                    TupGraphicObject *graphicObject =
                            sourceIndex >= 0 ? sourceFrame->graphicAt(sourceIndex) : nullptr;
                    objectId = graphicObject ? graphicObject->objectId().trimmed() : QString();
                }

                if (sourceIndex < 0 || objectId.isEmpty()) {
                    TOsd::self()->display(TOsd::Error, tr("Shear tween member is missing object identity."));
                    QApplication::restoreOverrideCursor();
                    return;
                }

                const QPointF memberOrigin =
                        (qgraphicsitem_cast<QGraphicsItemGroup *>(item)
                         || qgraphicsitem_cast<TupPathItem *>(item))
                        ? requestedSceneOrigin : item->mapFromParent(requestedSceneOrigin);
                const QString targetTweenXml = configPanel->tweenToXml(
                            initScene, initLayer, initFrame, tweenId, memberOrigin);

                QDomElement member = rebaseDocument.createElement(QStringLiteral("member"));
                member.setAttribute(QStringLiteral("object_id"), objectId);
                member.setAttribute(QStringLiteral("object_type"),
                                    type == TupLibraryObject::Svg
                                    ? QStringLiteral("svg")
                                    : QStringLiteral("item"));
                member.setAttribute(QStringLiteral("tween"),
                                    QString::fromLatin1(targetTweenXml.toUtf8().toBase64()));
                root.appendChild(member);

                if (representativeObjectId.isEmpty()) {
                    representativeObjectId = objectId;
                    representativeObjectIndex = sourceIndex;
                    representativeType = type;
                }
            }

            if (root.firstChildElement(QStringLiteral("member")).isNull()) {
                TOsd::self()->display(TOsd::Error, tr("Shear tween has no members to rebase."));
                QApplication::restoreOverrideCursor();
                return;
            }

            rebaseDocument.appendChild(root);
            TupProjectRequest request = TupRequestBuilder::createItemRequest(
                        initScene, previousInitLayer, previousInitFrame,
                        representativeObjectIndex, QPointF(), scene->getSpaceContext(),
                        representativeType, TupProjectRequest::RebaseTween,
                        rebaseDocument.toString(0), QByteArray(), QString(), QString(),
                        representativeObjectId);
            emit requested(&request);
        } else {
            TupScene *sceneData = scene->currentScene();
            TupLayer *layer = sceneData->layerAt(initLayer);
            TupFrame *frame = layer ? layer->frameAt(previousInitFrame) : nullptr;
            if (!frame) {
                QApplication::restoreOverrideCursor();
                return;
            }

            QDomDocument applyDocument;
            QDomElement root = applyDocument.createElement(QStringLiteral("tween_apply"));
            root.setAttribute(QStringLiteral("tween_id"), tweenId);
            root.setAttribute(QStringLiteral("target_layer"), initLayer);
            root.setAttribute(QStringLiteral("target_frame"), initFrame);

            QString representativeObjectId;
            int representativeObjectIndex = -1;
            TupLibraryObject::ObjectType representativeType = TupLibraryObject::Item;

            foreach (QGraphicsItem *item, objects) {
                TupLibraryObject::ObjectType type = TupLibraryObject::Item;
                int objectIndex = frame->indexOf(item);
                QString objectId;

                if (TupSvgItem *svg = qgraphicsitem_cast<TupSvgItem *>(item)) {
                    type = TupLibraryObject::Svg;
                    objectIndex = frame->indexOf(svg);
                    objectId = svg->objectId().trimmed();
                } else {
                    TupGraphicObject *graphicObject = frame->graphicAt(objectIndex);
                    objectId = graphicObject ? graphicObject->objectId().trimmed() : QString();
                }

                if (objectIndex < 0 || objectId.isEmpty()) {
                    TOsd::self()->display(TOsd::Error, tr("Shear tween members require object identities."));
                    QApplication::restoreOverrideCursor();
                    return;
                }

                if (representativeObjectId.isEmpty()) {
                    representativeObjectId = objectId;
                    representativeObjectIndex = objectIndex;
                    representativeType = type;
                }

                const QPointF memberOrigin =
                        (qgraphicsitem_cast<QGraphicsItemGroup *>(item)
                         || qgraphicsitem_cast<TupPathItem *>(item))
                        ? requestedSceneOrigin : item->mapFromParent(requestedSceneOrigin);
                const QString targetTweenXml = configPanel->tweenToXml(
                            initScene, initLayer, initFrame, tweenId, memberOrigin);
                QDomElement member = applyDocument.createElement(QStringLiteral("member"));
                member.setAttribute(QStringLiteral("object_id"), objectId);
                member.setAttribute(QStringLiteral("object_type"),
                                    type == TupLibraryObject::Svg
                                    ? QStringLiteral("svg")
                                    : QStringLiteral("item"));
                member.setAttribute(QStringLiteral("tween"),
                                    QString::fromLatin1(targetTweenXml.toUtf8().toBase64()));
                root.appendChild(member);
            }

            if (representativeObjectId.isEmpty()) {
                TOsd::self()->display(TOsd::Error, tr("Shear tween apply payload is empty."));
                QApplication::restoreOverrideCursor();
                return;
            }

            applyDocument.appendChild(root);
            TupProjectRequest request = TupRequestBuilder::createItemRequest(
                        initScene, initLayer, initFrame, representativeObjectIndex,
                        QPointF(), scene->getSpaceContext(), representativeType,
                        TupProjectRequest::ApplyMotionTween, applyDocument.toString(0),
                        QByteArray(), QString(), QString(), representativeObjectId);
            emit requested(&request);
        }
    }

    if (!semanticRebase) {
        TupProjectRequest request;

        QString selection = QString::number(initLayer) + "," + QString::number(initLayer) + ","
                            + QString::number(initFrame) + "," + QString::number(initFrame);

        request = TupRequestBuilder::createFrameRequest(initScene, initLayer, initFrame,
                                                        TupProjectRequest::Select, selection);
        emit requested(&request);
    }

    refreshTweenList();
    // Applying a tween may refresh the canvas and detach the temporary
    // shear-origin target. Rebind it while the Properties panel stays open.
    if (editMode == TupToolPlugin::Properties
            && configPanel->mode() == TupToolPlugin::Edit
            && scene->currentScene()->tweenById(tweenId)) {
        refreshAuthoritativeTween(tweenId);
    } else {
        setCurrentTween(tweenId);
    }
    TOsd::self()->display(TOsd::Info, tr("Tween %1 applied!").arg(name));

    QApplication::restoreOverrideCursor();
}

void ShearTweener::removeTweenFromProject(const QString &tweenId)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Shear Tweener::removeTweenFromProject()] - name ->" << tweenId;
    #endif

    TupScene *sceneData = scene->currentScene();
    TupItemTweener *tween = sceneData->tweenById(tweenId);
    if (!tween || tween->getType() != TupItemTweener::Shear) {
        #ifdef TUP_DEBUG
            qDebug() << "[Shear Tweener::removeTweenFromProject()] - Shear tween couldn't be found ->" << tweenId;
        #endif
        return;
    }

    const QTransform resetTransform = initialStep(tween);
    const int tweenScene = tween->getInitScene();
    const int tweenLayer = tween->getInitLayer();
    const int tweenFrame = tween->getInitFrame();
    QList<QGraphicsItem *> tweenItems = sceneData->getItemsFromTweenId(tweenId);

    TupLayer *layer = sceneData->layerAt(tweenLayer);
    TupFrame *frame = layer ? layer->frameAt(tweenFrame) : nullptr;
    if (!frame) {
        #ifdef TUP_DEBUG
            qDebug() << "[Shear Tweener::removeTweenFromProject()] - Invalid tween frame ->"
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
                    qWarning() << "[Shear Tweener::removeTweenFromProject()] - "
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
                                    QByteArray::number(static_cast<int>(TupItemTweener::Shear)),
                                    QString(), QString(), objectId);
        emit requested(&request);
        requestSent = true;
    }

    if (requestSent) {
        foreach (QGraphicsView * view, scene->views()) {
            foreach (QGraphicsItem *item, view->scene()->items()) {
                QString tip = item->toolTip();
                if (tip.compare("Tweens: " + tr("Shear")) == 0) {
                    item->setToolTip("");
                    item->setTransform(resetTransform);
                } else {
                    if (tip.contains(tr("Shear"))) {
                        tip = tip.replace(tr("Shear") + ",", "");
                        tip = tip.replace(tr("Shear"), "");
                        if (tip.endsWith(","))
                            tip.chop(1);
                        item->setToolTip(tip);
                        item->setTransform(resetTransform);
                    }
                }
            }
        }
        emit tweenRemoved();
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[Shear Tweener::removeTweenFromProject()] - No tween removal request was sent ->" << tweenId;
        #endif
    }
}

QTransform ShearTweener::initialStep(TupItemTweener *tween) const
{
    QTransform transform;
    if (!tween)
        return transform;

    TupTweenerStep *step = tween->stepAt(0);
    if (!step)
        return transform;

    double shearX = step->verticalShear();
    double shearY = step->horizontalShear();
    transform.shear(shearX, shearY);

    return transform;
}

void ShearTweener::removeTween(const QString &tweenId)
{
    removeTweenFromProject(tweenId);
    applyReset();

    const QString nextTweenId = configPanel->getTweenIdFromList();
    if (!nextTweenId.isEmpty())
        setCurrentTween(nextTweenId);
}

void ShearTweener::updateOriginPoint(const QPointF &point)
{
    // The Target signal currently carries event->scenePos() (the cursor),
    // not the actual item center. Preserve the item's true origin instead.
    origin = target ? target->scenePos() : point;
}

void ShearTweener::addTarget()
{
    if (target) {
        if (!target->scene() && scene)
            scene->addItem(target.data());
        return;
    }

    if (mode == TupToolPlugin::Add) {
        target = new Target(origin, baseZValue);
        connect(target, SIGNAL(positionUpdated(const QPointF &)), this, SLOT(updateOriginPoint(const QPointF &)));
        scene->addItem(target);
        target->resizeNode(realFactor);
    } else {
        if (mode == TupToolPlugin::Edit) {
            if (!objects.isEmpty()) {
                QGraphicsItem *item = objects.at(0);
                const QString selectedTweenId = configPanel->getTweenIdFromList().trimmed();
                TupScene *sceneData = scene ? scene->currentScene() : nullptr;
                TupItemTweener *tween = sceneData && !selectedTweenId.isEmpty()
                        ? sceneData->tweenById(selectedTweenId) : nullptr;
                if (tween && tween->getType() == TupItemTweener::Shear) {
                    currentTween = tween;
                    const QPointF storedOrigin = tween->transformOriginPoint();
                    origin = (qgraphicsitem_cast<QGraphicsItemGroup *>(item)
                              || qgraphicsitem_cast<TupPathItem *>(item))
                            ? storedOrigin : item->mapToParent(storedOrigin);
                    target = new Target(origin, baseZValue);
                    connect(target, SIGNAL(positionUpdated(const QPointF &)), this, SLOT(updateOriginPoint(const QPointF &)));
                    scene->addItem(target);
                    target->resizeNode(realFactor);
                } else {
                    #ifdef TUP_DEBUG
                        qDebug() << "[Shear Tweener::addTarget()] - Current tween pointer is NULL!";
                    #endif
                }
            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[Shear Tweener::addTarget()] - No objects has been selected for the current tween!";
                #endif
            }
        }
    }
}

void ShearTweener::updateMode(TupToolPlugin::Mode currentMode)
{
    mode = currentMode;

    if (mode == TupToolPlugin::Edit) {
        editMode = TupToolPlugin::Properties;

        TupScene *sceneData = scene ? scene->currentScene() : nullptr;
        const QString selectedTweenId = configPanel->getTweenIdFromList().trimmed();
        TupItemTweener *selectedTween = sceneData && !selectedTweenId.isEmpty()
                ? sceneData->tweenById(selectedTweenId) : nullptr;
        currentTween = selectedTween && selectedTween->getType() == TupItemTweener::Shear
                ? selectedTween : nullptr;
        if (currentTween) {
            initScene = currentTween->getInitScene();
            initLayer = currentTween->getInitLayer();
            initFrame = currentTween->getInitFrame();

            if (initFrame != scene->currentFrameIndex()) {
                QString selection = QString::number(initLayer) + "," + QString::number(initLayer) + ","
                                    + QString::number(initFrame) + "," + QString::number(initFrame);

                TupProjectRequest request = TupRequestBuilder::createFrameRequest(initScene, initLayer, initFrame,
                                                                                  TupProjectRequest::Select, selection);
                emit requested(&request);
            }

            if (objects.isEmpty()) {
                objects = scene->currentScene()->getItemsFromTweenId(currentTween->tweenId());
                origin = currentTween->transformOriginPoint();
            }
        } else {
            #ifdef TUP_DEBUG
                qDebug() << "[Shear Tweener::updateMode()] - Current tween pointer is NULL!";
            #endif
        }
    }
}

void ShearTweener::refreshTweenList()
{
    QList<QPair<QString, QString>> tweenList = scene->currentScene()->getTweenEntries(TupItemTweener::Shear);
    QString tweenId = configPanel->getTweenIdFromList();

    configPanel->loadTweenList(tweenList);

    if (tweenList.isEmpty()) {
        currentTween = nullptr;
        return;
    }

    TupItemTweener *selectedTween = scene->currentScene()->tweenById(tweenId);
    if (!selectedTween || selectedTween->getType() != TupItemTweener::Shear)
        tweenId = tweenList.at(0).second;

    setCurrentTween(tweenId);
}

QString ShearTweener::recoveryEditedTweenId() const
{
    if (!configPanel || configPanel->mode() != TupToolPlugin::Edit)
        return QString();

    const QString tweenId = configPanel->getTweenIdFromList().trimmed();
    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    TupItemTweener *tween = sceneData && !tweenId.isEmpty()
            ? sceneData->tweenById(tweenId) : nullptr;
    if (!tween || tween->getType() != TupItemTweener::Shear)
        return QString();

    return tweenId;
}

bool ShearTweener::restoreRecoveryEditedTween(const QString &tweenId)
{
    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    TupItemTweener *tween = sceneData && !tweenId.trimmed().isEmpty()
            ? sceneData->tweenById(tweenId) : nullptr;
    if (!configPanel || !tween || tween->getType() != TupItemTweener::Shear)
        return false;

    refreshAuthoritativeTween(tweenId);
    return true;
}

void ShearTweener::refreshAuthoritativeTween(const QString &tweenId)
{
    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    if (!sceneData || tweenId.trimmed().isEmpty())
        return;

    TupItemTweener *tween = sceneData->tweenById(tweenId);
    if (!tween || tween->getType() != TupItemTweener::Shear)
        return;

    if (target) {
        if (target->scene() == scene)
            scene->removeItem(target);
        delete target.data();
        target = nullptr;
    }

    currentTween = tween;
    initScene = tween->getInitScene();
    initLayer = tween->getInitLayer();
    initFrame = tween->getInitFrame();
    origin = tween->transformOriginPoint();
    objects = sceneData->getItemsFromTweenId(tweenId);

    // Keep authoritative zero-based indexes from being changed by
    // programmatic one-based Properties values during refresh.
    const bool signalsBlocked = configPanel->blockSignals(true);
    configPanel->setCurrentTween(currentTween);
    configPanel->notifySelection(!objects.isEmpty());
    configPanel->refreshCurrentTweenProperties(framesCount());
    configPanel->blockSignals(signalsBlocked);

    mode = TupToolPlugin::Edit;
    editMode = TupToolPlugin::Properties;
    addTarget();
}

void ShearTweener::sceneResponse(const TupSceneResponse *event)
{
    if (event->getAction() == TupProjectRequest::Remove) {
        objects.clear();
        configPanel->notifySelection(false);
        configPanel->resetUI();
    }
}

void ShearTweener::layerResponse(const TupLayerResponse *event)
{
    if (event->getAction() == TupProjectRequest::Remove)
        init(scene);
}

void ShearTweener::frameResponse(const TupFrameResponse *event)
{
    if (event->getAction() == TupProjectRequest::Reset && scene && configPanel
            && scene->currentSceneIndex() == event->getSceneIndex()) {
        // The frame remains in Undo storage, but its tweens are no longer active.
        // Rebuild the editor list and discard references to the old selection.
        clearSelection();
        currentTween = nullptr;
        configPanel->setCurrentTween(nullptr);
        init(scene);
        return;
    }

    if (configPanel && scene && scene->currentScene())
        configPanel->updateTimelineContext(framesCount(), scene->currentFrameIndex());

    if (event->getAction() == TupProjectRequest::Add
            && scene
            && scene->currentSceneIndex() == event->getSceneIndex()
            && (event->getMode() == TupProjectResponse::Undo
                || event->getMode() == TupProjectResponse::Redo
                || event->external())) {
        init(scene);
        return;
    }

    if ((event->getAction() == TupProjectRequest::Remove
            || event->getAction() == TupProjectRequest::RemoveSelection)
            && initLayer == event->getLayerIndex())
        init(scene);

    if (event->getAction() == TupProjectRequest::Select) {
        if (initLayer != event->getLayerIndex() || initScene != event->getSceneIndex())
            init(scene);
    }
}

void ShearTweener::resizeNode(qreal scaleFactor)
{
    realFactor = scaleFactor;
    if (target)
        target->resizeNode(scaleFactor);
}

void ShearTweener::updateZoomFactor(qreal scaleFactor)
{
    realFactor = scaleFactor;
}

void ShearTweener::itemResponse(const TupItemResponse *event)
{
    // The executor has already removed this tween. Release the native/SVG
    // graphic item's interaction flags and only this type's tooltip label.
    TweenItemRelease::reconcile(scene, event, TupItemTweener::Shear, tr("Shear"));

    if (event->getAction() == TupProjectRequest::RemoveTween
            && event->getMode() != TupProjectResponse::Do) {
        init(scene);
        return;
    }

        if (event->getAction() == TupProjectRequest::SetTween
            || event->getAction() == TupProjectRequest::ApplyMotionTween
            || event->getAction() == TupProjectRequest::RemoveTween) {
        // Local Set/Remove UI state is already maintained by the initiating
        // configurator path. Remote peers reconcile their visible manager or
        // the Properties panel if it is currently showing the affected tween.
        if (!event->external()) {
                // A locally originated authoritative tween apply can arrive after
            // the Apply-time UI refresh. Recreate the origin target if the
            // Properties panel is still editing the affected tween.
                if ((event->getAction() == TupProjectRequest::SetTween
                    || event->getAction() == TupProjectRequest::ApplyMotionTween)
                    && event->getMode() == TupProjectResponse::Do
                    && editMode == TupToolPlugin::Properties
                    && configPanel->mode() == TupToolPlugin::Edit) {
                QDomDocument document;
                if (document.setContent(event->getArg().toString())) {
                    const QString appliedTweenId = document.documentElement()
                            .attribute(QStringLiteral("tween_id")).trimmed();
                    // A SetTween replaces the model object before this
                    // synchronous response. currentTween may already be dead.
                    // Match using the configurator's durable tween ID instead.
                    const QString selectedTweenId =
                            configPanel->getTweenIdFromList().trimmed();
                    if (!appliedTweenId.isEmpty()
                            && selectedTweenId == appliedTweenId)
                        refreshAuthoritativeTween(appliedTweenId);
                }
            }
            return;
        }

        QString affectedTweenId;
        if (event->getAction() == TupProjectRequest::RemoveTween) {
            affectedTweenId = event->getArg().toString().trimmed();
        } else {
            QDomDocument document;
            if (document.setContent(event->getArg().toString()))
                affectedTweenId = document.documentElement()
                        .attribute(QStringLiteral("tween_id")).trimmed();
        }

        const QString selectedTweenId = configPanel->getTweenIdFromList().trimmed();
        const bool editingAffectedTween = configPanel->mode() == TupToolPlugin::Edit
                && !affectedTweenId.isEmpty()
                && selectedTweenId == affectedTweenId;

        if (editingAffectedTween) {
            if (event->getAction() != TupProjectRequest::RemoveTween) {
                refreshAuthoritativeTween(affectedTweenId);
            } else {
                currentTween = nullptr;
                init(scene);
            }
        } else {
            refreshTweenList();
        }
        return;
    }

    if (event->getAction() == TupProjectRequest::RebaseTween) {
        QDomDocument document;
        if (!document.setContent(event->getArg().toString()))
            return;

        const QString tweenId = document.documentElement()
                .attribute(QStringLiteral("tween_id")).trimmed();
        const QString selectedTweenId = configPanel->getTweenIdFromList().trimmed();
        const bool editingAffectedTween = configPanel->mode() == TupToolPlugin::Edit
                && !tweenId.isEmpty()
                && selectedTweenId == tweenId;

        if (editingAffectedTween) {
            refreshAuthoritativeTween(tweenId);
            if (event->external())
                emit rebasedFrameFollowRequested(initFrame, initLayer, initScene);
        } else if (event->external()) {
            refreshTweenList();
        }
        return;
    }
}
