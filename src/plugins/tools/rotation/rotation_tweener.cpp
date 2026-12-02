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

#include "rotation_tweener.h"
#include "taction.h"
#include "tosd.h"
#include "tupinputdeviceinformation.h"
#include "tupbrushmanager.h"
#include "tupgraphicsscene.h"
#include "tupgraphicobject.h"
#include "tweenitemrelease.h"
#include "tupsvgitem.h"
#include "tuppathitem.h"
#include "tuprectitem.h"
#include "tuppixmapitem.h"
#include "tupitemtweener.h"
#include "tuprequestbuilder.h"
#include "tupprojectrequest.h"
#include "tuplibraryobject.h"
#include "tupscene.h"
#include "tuplayer.h"
#include "tweenerlifecycleguard.h"
#include "talgorithm.h"

#include <QMessageBox>

RotationTweener::RotationTweener() : TupToolPlugin()
{
    setupActions();

    configPanel = nullptr;
    scene = nullptr;
    initFrame = 0;
    target = nullptr;
}

RotationTweener::~RotationTweener()
{
}

/* This method initializes the plugin */

void RotationTweener::init(TupGraphicsScene *gScene)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Rotation Tweener::init()]";
    #endif

    scene = gScene;
    objects.clear();

    if (target) {
        scene->removeItem(target);
        target = nullptr;
    }

    mode = TupToolPlugin::View;
    editMode = TupToolPlugin::None;
    baseZValue = ZLAYER_BASE + (scene->currentScene()->layersCount() * ZLAYER_LIMIT);
    initFrame = scene->currentFrameIndex();
    initLayer = scene->currentLayerIndex();
    initScene = scene->currentSceneIndex();

    configPanel->resetUI();

    QList<QPair<QString, QString>> tweenList = scene->currentScene()->getTweenEntries(TupItemTweener::Rotation);
    if (tweenList.size() > 0) {
        configPanel->loadTweenList(tweenList);
        setCurrentTween(tweenList.at(0).second);
    } else {
        configPanel->activeButtonsPanel(false);
    }

    int total = framesCount();
    configPanel->initStartCombo(total, initFrame);
}

QString RotationTweener::recoveryEditedTweenId() const
{
    if (!configPanel || configPanel->mode() != TupToolPlugin::Edit
            || editMode != TupToolPlugin::Properties)
        return QString();

    return configPanel->getTweenIdFromList().trimmed();
}

bool RotationTweener::restoreRecoveryEditedTween(const QString &tweenId)
{
    if (!scene || !scene->currentScene() || !configPanel || tweenId.isEmpty())
        return false;

    TupItemTweener *tween = scene->currentScene()->tweenById(tweenId);
    if (!tween || tween->getType() != TupItemTweener::Rotation)
        return false;

    if (scene->currentScene()->getItemsFromTweenId(tweenId).isEmpty())
        return false;

    // Resolve the freshly reconstructed tween and graphics items by identity.
    // refreshRebasedTween also restores the Properties form and editing target.
    refreshRebasedTween(tweenId);
    return true;
}

void RotationTweener::updateStartPoint(int index)
{
     if (initFrame != index && index >= 0)
         initFrame = index;
}

/* This method returns the plugin name */

QList<TAction::ActionId> RotationTweener::keys() const
{
    return QList<TAction::ActionId>() << TAction::Rotation;
}

/* This method makes an action when the mouse is pressed on the workspace 
 * depending on the active mode: Selecting an object or Creating a path  
*/

void RotationTweener::press(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *gScene)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Rotation Tweener::press()]";
    #endif

    Q_UNUSED(input)
    Q_UNUSED(brushManager)
    Q_UNUSED(gScene)
}

/* This method is executed while the mouse is pressed and on movement */

void RotationTweener::move(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *gScene)
{
    Q_UNUSED(input)
    Q_UNUSED(brushManager)
    Q_UNUSED(gScene)
}

/* This method finishes the action started on the press method depending
 * on the active mode: Selecting an object or Creating a path
*/

void RotationTweener::release(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *gScene)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Rotation Tweener::release()]";
    #endif

    Q_UNUSED(input)
    Q_UNUSED(brushManager)

    if (gScene->currentFrameIndex() == initFrame) {
        if (editMode == TupToolPlugin::Selection) {
            #ifdef TUP_DEBUG
                qDebug() << "[Rotation Tweener::release()] - Tracing selection mode";
            #endif
            if (gScene->selectedItems().size() > 0) {
                #ifdef TUP_DEBUG
                    qDebug() << "[Rotation Tweener::release()] - selection size -> " << gScene->selectedItems().size();
                #endif
                objects = gScene->selectedItems();
                foreach (QGraphicsItem *item, objects) {
                    QString tip = item->toolTip();
                    if (tip.contains(tr("Rotation"))) {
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
                    qDebug() << "[Rotation Tweener::release()] - Notifying selection...";
                #endif
                configPanel->notifySelection(true);
                QGraphicsItem *item = objects.at(0);
                QRectF rect = item->sceneBoundingRect();
                origin = rect.center();
            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[Rotation Tweener::release()] - Selection mode: no items selected";
                #endif
            }
        }
    }
}

/* This method returns the list of actions defined in this plugin */

QMap<TAction::ActionId, TAction *> RotationTweener::actions() const
{
    return rotateActions;
}

TAction * RotationTweener::getAction(TAction::ActionId toolId)
{
    return rotateActions[toolId];
}

/* This method returns the list of actions defined in this plugin */

int RotationTweener::toolType() const
{
    return TupToolInterface::Tweener;
}

/* This method returns the tool panel associated to this plugin */

QWidget * RotationTweener::configurator()
{
    if (!configPanel) {
        mode = TupToolPlugin::View;

        configPanel = new RotationConfigurator;
        connect(configPanel, SIGNAL(newTweenContextRequested()),
                this, SLOT(prepareNewTweenContext()), Qt::DirectConnection);
        connect(configPanel, SIGNAL(startingPointChanged(int)), this, SLOT(updateStartPoint(int)));
        connect(configPanel, SIGNAL(clickedApplyTween()), this, SLOT(applyTween()));
        connect(configPanel, SIGNAL(clickedSelect()), this, SLOT(setSelection()));
        connect(configPanel, SIGNAL(clickedResetInterface()), this, SLOT(applyReset()));
        connect(configPanel, SIGNAL(setMode(TupToolPlugin::Mode)), this, SLOT(updateMode(TupToolPlugin::Mode)));
        connect(configPanel, SIGNAL(clickedDefineAngle()), this, SLOT(setPropertiesMode()));
        connect(configPanel, SIGNAL(getTweenData(const QString &)), this, SLOT(setCurrentTween(const QString &)));
        connect(configPanel, SIGNAL(clickedRemoveTween(const QString &)), this, SLOT(removeTween(const QString &)));
    } 

    return configPanel;
}

/* This method is called when there's a change on/of scene */
void RotationTweener::aboutToChangeScene(TupGraphicsScene *)
{
}

/* This method is called when this plugin is off */

void RotationTweener::aboutToChangeTool()
{
    if (editMode == TupToolPlugin::Selection) {
        clearSelection();
        disableSelection();

        return;
    }

    if (editMode == TupToolPlugin::Properties) {
        scene->removeItem(target);
        target = nullptr;
    }
}

/* This method defines the actions contained in this plugin */

void RotationTweener::setupActions()
{
    realFactor = 1;
    QString name = tr("Rotation Tween");
    QString shortcut = tr("Shift+R");

    TAction *action = new TAction(QPixmap(ICONS_DIR + "rotation_tween.png"), name, this);
    action->setCursor(QCursor(kAppProp->themeDir() + "cursors/tweener.png", 0, 0));
    action->setShortcut(QKeySequence(shortcut));
    action->setToolTip(name + " - " + shortcut);
    action->setActionId(TAction::Rotation);

    rotateActions.insert(TAction::Rotation, action);
}

/* This method saves the settings of this plugin */

void RotationTweener::saveConfig()
{
}

/* This method updates the workspace when the plugin changes the scene */

void RotationTweener::updateScene(TupGraphicsScene *scene)
{
    if (!configPanel || !scene || !scene->currentScene())
        return;

    mode = configPanel->mode();
    configPanel->updateTimelineContext(framesCount(), scene->currentFrameIndex());

    if (mode == TupToolPlugin::Edit) {
        int tweenLimit = initFrame + (configPanel->totalSteps() - 1);
        if (scene->currentFrameIndex() >= initFrame && scene->currentFrameIndex() <= tweenLimit)
            scene->addItem(target);

    } else if (mode == TupToolPlugin::Add) {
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

void RotationTweener::setCurrentTween(const QString &tweenId)
{
    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    if (!sceneData || !configPanel) {
        currentTween = nullptr;
        return;
    }

    currentTween = sceneData->tweenById(tweenId.trimmed());
    if (currentTween && currentTween->getType() == TupItemTweener::Rotation)
        configPanel->setCurrentTween(currentTween);
    else
        TweenerLifecycleGuard::clearInvalidTweenSelection(configPanel, currentTween);
}

// The active layer is the source of truth at the Add Tween boundary.
void RotationTweener::prepareNewTweenContext()
{
    if (!configPanel || !scene || !scene->currentScene())
        return;

    initScene = scene->currentSceneIndex();
    initLayer = scene->currentLayerIndex();
    initFrame = scene->currentFrameIndex();
    configPanel->updateTimelineContext(framesCount(), initFrame);
}

int RotationTweener::framesCount()
{
    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    TupLayer *layer = sceneData ? sceneData->layerAt(scene->currentLayerIndex()) : nullptr;
    return layer ? qMax(1, layer->framesCount()) : 1;
}

/* This method clears selection */

void RotationTweener::clearSelection()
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

void RotationTweener::disableSelection()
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

void RotationTweener::setSelection()
{
    if (editMode == TupToolPlugin::Properties)
        scene->removeItem(target);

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

void RotationTweener::setPropertiesMode()
{
    editMode = TupToolPlugin::Properties;
    disableSelection();

    addTarget();
}

/* This method resets this plugin */

void RotationTweener::applyReset()
{
    if ((mode == TupToolPlugin::Edit || mode == TupToolPlugin::Add) && editMode == TupToolPlugin::Properties) {
        scene->removeItem(target);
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

void RotationTweener::applyTween()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Rotation Tweener::applyTween()]";
    #endif

    QApplication::setOverrideCursor(QCursor(Qt::WaitCursor));

    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    if (!sceneData || !configPanel) {
        QApplication::restoreOverrideCursor();
        return;
    }

    QString name = configPanel->currentTweenName();
    if (name.length() == 0) {
        TOsd::self()->display(TOsd::Error, tr("Tween name is missing!"));
        QApplication::restoreOverrideCursor();
        return;
    }

    TupItemTweener *identityTween = nullptr;
    if (mode == TupToolPlugin::Edit) {
        const QString selectedTweenId = configPanel->getTweenIdFromList().trimmed();
        TupItemTweener *selectedTween = selectedTweenId.isEmpty()
                ? nullptr
                : sceneData->tweenById(selectedTweenId);
        if (selectedTween && selectedTween->getType() == TupItemTweener::Rotation)
            identityTween = selectedTween;
    }

    const bool tweenAlreadyExists = identityTween != nullptr;
    const QString sourceTweenName = tweenAlreadyExists ? identityTween->getTweenName() : name;
    QString tweenId;
    if (tweenAlreadyExists) {
        currentTween = identityTween;
        tweenId = currentTween->tweenId().trimmed();
        if (tweenId.isEmpty()) {
            #ifdef TUP_DEBUG
                qWarning() << "[Rotation Tweener::applyTween()] - Existing tween is missing tween_id ->" << sourceTweenName;
            #endif
            QApplication::restoreOverrideCursor();
            return;
        }
    } else {
        tweenId = TupItemTweener::createTweenId();
    }

    bool semanticRebase = false;

    // Tween is new
    if (!tweenAlreadyExists) {
        #ifdef TUP_DEBUG
            qDebug() << "[Rotation Tweener::applyTween()] - Adding new tween...";
        #endif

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
            int objectIndex = -1;
            QPointF pos = item->mapFromParent(origin);
            QString objectId;

            if (TupSvgItem *svg = qgraphicsitem_cast<TupSvgItem *>(item)) {
                type = TupLibraryObject::Svg;
                objectIndex = scene->currentFrame()->indexOf(svg);
                objectId = svg->objectId().trimmed();
            } else {
                objectIndex = scene->currentFrame()->indexOf(item);
                if (qgraphicsitem_cast<QGraphicsItemGroup *>(item)
                        || qgraphicsitem_cast<TupPathItem *>(item)) {
                    pos = origin;
                }

                TupGraphicObject *graphicObject =
                        scene->currentFrame()->graphicAt(objectIndex);
                objectId = graphicObject ? graphicObject->objectId().trimmed() : QString();
            }

            #ifdef TUP_DEBUG
                qDebug() << "[Rotation Tweener::applyTween()] - pivot pos -> " << pos;
            #endif

            if (objectIndex < 0 || objectId.isEmpty()) {
                TOsd::self()->display(TOsd::Error, tr("Rotation tween members require object identities."));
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
            TOsd::self()->display(TOsd::Error, tr("Rotation tween apply payload is empty."));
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
        #ifdef TUP_DEBUG
            qDebug() << "[Rotation Tweener::applyTween()] - Updating existing tween...";
        #endif

        const int previousInitFrame = currentTween->getInitFrame();
        const int previousInitLayer = currentTween->getInitLayer();

        initFrame = configPanel->startFrame();
        initLayer = previousInitLayer;
        initScene = scene->currentSceneIndex();

        if (initFrame != previousInitFrame) {
            semanticRebase = true;
            TupLayer *layer = sceneData->layerAt(previousInitLayer);
            TupFrame *sourceFrame = layer ? layer->frameAt(previousInitFrame) : nullptr;
            if (!sourceFrame) {
                TOsd::self()->display(TOsd::Error, tr("Rotation tween source frame is unavailable!"));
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
                QPointF pos = item->mapFromParent(origin);
                QString objectId;

                if (TupSvgItem *svg = qgraphicsitem_cast<TupSvgItem *>(item)) {
                    type = TupLibraryObject::Svg;
                    sourceIndex = sourceFrame->indexOf(svg);
                    objectId = svg->objectId().trimmed();
                } else {
                    if (qgraphicsitem_cast<QGraphicsItemGroup *>(item)
                            || qgraphicsitem_cast<TupPathItem *>(item)) {
                        pos = origin;
                    }
                    TupGraphicObject *graphicObject =
                            sourceIndex >= 0 ? sourceFrame->graphicAt(sourceIndex) : nullptr;
                    objectId = graphicObject ? graphicObject->objectId().trimmed() : QString();
                }

                if (sourceIndex < 0 || objectId.isEmpty()) {
                    TOsd::self()->display(TOsd::Error, tr("Rotation tween member is missing object identity."));
                    QApplication::restoreOverrideCursor();
                    return;
                }

                const QString targetTweenXml = configPanel->tweenToXml(
                            initScene, initLayer, initFrame, tweenId, pos);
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
                TOsd::self()->display(TOsd::Error, tr("Rotation tween has no members to rebase."));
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
                QPointF pos = item->mapFromParent(origin);
                QString objectId;

                if (TupSvgItem *svg = qgraphicsitem_cast<TupSvgItem *>(item)) {
                    type = TupLibraryObject::Svg;
                    objectIndex = frame->indexOf(svg);
                    objectId = svg->objectId().trimmed();
                } else {
                    if (qgraphicsitem_cast<QGraphicsItemGroup *>(item)
                            || qgraphicsitem_cast<TupPathItem *>(item)) {
                        pos = origin;
                    }
                    TupGraphicObject *graphicObject = frame->graphicAt(objectIndex);
                    objectId = graphicObject ? graphicObject->objectId().trimmed() : QString();
                }

                if (objectIndex < 0 || objectId.isEmpty()) {
                    TOsd::self()->display(TOsd::Error, tr("Rotation tween members require object identities."));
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
                TOsd::self()->display(TOsd::Error, tr("Rotation tween apply payload is empty."));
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
    setCurrentTween(tweenId);
    TOsd::self()->display(TOsd::Info, tr("Tween %1 applied!").arg(name));

    QApplication::restoreOverrideCursor();
}

void RotationTweener::removeTweenFromProject(const QString &tweenId)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Rotation Tweener::removeTweenFromProject()] - name ->" << tweenId;
    #endif

    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    if (!sceneData)
        return;

    TupItemTweener *tween = sceneData->tweenById(tweenId);
    if (!tween || tween->getType() != TupItemTweener::Rotation) {
        #ifdef TUP_DEBUG
            qDebug() << "[Rotation Tweener::removeTweenFromProject()] - Rotation tween couldn't be found ->" << tweenId;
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
            qDebug() << "[Rotation Tweener::removeTweenFromProject()] - Invalid tween frame ->"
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
                    qWarning() << "[Rotation Tweener::removeTweenFromProject()] - "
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
                                    QByteArray::number(static_cast<int>(TupItemTweener::Rotation)),
                                    QString(), QString(), objectId);
        emit requested(&request);
        requestSent = true;
    }

    if (requestSent) {
        foreach (QGraphicsView * view, scene->views()) {
            foreach (QGraphicsItem *item, view->scene()->items()) {
                QString tip = item->toolTip();
                if (tip.compare("Tweens: " + tr("Rotation")) == 0) {
                    item->setToolTip("");
                    item->setRotation(0);
                } else {
                    if (tip.contains(tr("Rotation"))) {
                        tip = tip.replace(tr("Rotation") + ",", "");
                        tip = tip.replace(tr("Rotation"), "");
                        if (tip.endsWith(","))
                            tip.chop(1);
                        item->setToolTip(tip);
                        item->setRotation(0);
                    }
                }
            }
        }
        emit tweenRemoved();
    } else {
        #ifdef TUP_DEBUG
            qDebug() << "[Rotation Tweener::removeTweenFromProject()] - No tween removal request was sent ->" << tweenId;
        #endif
    }
}

void RotationTweener::removeTween(const QString &tweenId)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Rotation Tweener::removeTween()] - tween_id -> " << tweenId;
    #endif

    removeTweenFromProject(tweenId);
    applyReset();

    const QString nextTweenId = configPanel->getTweenIdFromList();
    if (!nextTweenId.isEmpty())
        setCurrentTween(nextTweenId);
}

void RotationTweener::updateOriginPoint(const QPointF &point)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Rotation Tweener::updateOriginPoint()] - point -> " << point;
    #endif

    origin = point;
}

void RotationTweener::addTarget()
{
    #ifdef TUP_DEBUG
        qDebug() << "[Rotation Tweener::addTarget()]";
    #endif

    if (mode == TupToolPlugin::Add) {
        target = new Target(origin, baseZValue);
        connect(target, SIGNAL(positionUpdated(const QPointF &)), this, SLOT(updateOriginPoint(const QPointF &)));
        scene->addItem(target);
        target->resizeNode(realFactor);
    } else if (mode == TupToolPlugin::Edit) {
        TupScene *sceneData = scene ? scene->currentScene() : nullptr;
        TupItemTweener *selectedTween = nullptr;
        if (sceneData && configPanel) {
            const QString selectedTweenId = configPanel->getTweenIdFromList().trimmed();
            selectedTween = selectedTweenId.isEmpty()
                    ? nullptr
                    : sceneData->tweenById(selectedTweenId);
        }
        currentTween = (selectedTween && selectedTween->getType() == TupItemTweener::Rotation)
                ? selectedTween
                : nullptr;

        if (!objects.isEmpty()) {
            QGraphicsItem *item = objects.at(0);
            if (currentTween) {
                QPointF point = currentTween->transformOriginPoint();
                if (qgraphicsitem_cast<QGraphicsItemGroup *>(item))
                    origin = point;
                else
                    origin = item->mapToParent(point);

                target = new Target(origin, baseZValue);
                connect(target, SIGNAL(positionUpdated(const QPointF &)), this, SLOT(updateOriginPoint(const QPointF &)));
                scene->addItem(target);
                target->resizeNode(realFactor);
            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[Rotation Tweener::addTarget()] - Current tween pointer is NULL!";
                #endif
            }
        } else {
            #ifdef TUP_DEBUG
                qDebug() << "[Rotation Tweener::addTarget()] - No objects has been selected for the current tween!";
            #endif
        }
    }
}

void RotationTweener::updateMode(TupToolPlugin::Mode currentMode)
{
    mode = currentMode;

    if (mode == TupToolPlugin::Edit) {
        editMode = TupToolPlugin::Properties;

        TupScene *sceneData = scene ? scene->currentScene() : nullptr;
        if (!sceneData || !configPanel) {
            currentTween = nullptr;
            return;
        }

        const QString selectedTweenId = configPanel->getTweenIdFromList().trimmed();
        TupItemTweener *selectedTween = selectedTweenId.isEmpty()
                ? nullptr
                : sceneData->tweenById(selectedTweenId);
        currentTween = (selectedTween && selectedTween->getType() == TupItemTweener::Rotation)
                ? selectedTween
                : nullptr;

        if (currentTween) {
            initScene = currentTween->getInitScene();
            initLayer = currentTween->getInitLayer();
            initFrame = currentTween->getInitFrame();

            if (initFrame != scene->currentFrameIndex() || initLayer != scene->currentLayerIndex()) {
                QString selection = QString::number(initLayer) + "," + QString::number(initLayer) + ","
                                    + QString::number(initFrame) + "," + QString::number(initFrame);

                TupProjectRequest request = TupRequestBuilder::createFrameRequest(initScene, initLayer, initFrame,
                                                                                  TupProjectRequest::Select, selection);
                emit requested(&request);
            }

            if (objects.isEmpty()) {
                objects = sceneData->getItemsFromTweenId(currentTween->tweenId());
                origin = currentTween->transformOriginPoint();
            }
        } else {
            #ifdef TUP_DEBUG
                qDebug() << "[Rotation Tweener::updateMode()] - Current tween pointer is NULL!";
            #endif
        }
    }
}

void RotationTweener::refreshTweenList()
{
    QList<QPair<QString, QString>> tweenList = scene->currentScene()->getTweenEntries(TupItemTweener::Rotation);
    QString tweenId = configPanel->getTweenIdFromList();

    configPanel->loadTweenList(tweenList);

    if (tweenList.isEmpty()) {
        TweenerLifecycleGuard::clearInvalidTweenSelection(configPanel, currentTween);
        return;
    }

    TupItemTweener *selectedTween = scene->currentScene()->tweenById(tweenId);
    if (!selectedTween || selectedTween->getType() != TupItemTweener::Rotation)
        tweenId = tweenList.at(0).second;

    setCurrentTween(tweenId);
}

void RotationTweener::refreshRebasedTween(const QString &tweenId)
{
    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    if (!sceneData || tweenId.trimmed().isEmpty())
        return;

    TupItemTweener *tween = sceneData->tweenById(tweenId);
    if (!tween || tween->getType() != TupItemTweener::Rotation)
        return;

    currentTween = tween;
    initScene = tween->getInitScene();
    initLayer = tween->getInitLayer();
    initFrame = tween->getInitFrame();

    objects = sceneData->getItemsFromTweenId(tweenId);
    origin = tween->transformOriginPoint();

    if (target) {
        scene->removeItem(target);
        delete target;
        target = nullptr;
    }

    // Keep authoritative zero-based indexes from being changed by
    // programmatic one-based Properties values during refresh.
    const bool signalsBlocked = configPanel->blockSignals(true);
    configPanel->setCurrentTween(currentTween);
    configPanel->notifySelection(!objects.isEmpty());
    configPanel->setStartFrame(initFrame);

    configPanel->refreshCurrentTweenProperties(framesCount());
    configPanel->blockSignals(signalsBlocked);
    mode = TupToolPlugin::Edit;
    editMode = TupToolPlugin::Properties;

    addTarget();
}

void RotationTweener::sceneResponse(const TupSceneResponse *event)
{
    if ((event->getAction() == TupProjectRequest::Remove || event->getAction() == TupProjectRequest::Reset)
        && (scene->currentSceneIndex() == event->getSceneIndex()))
        init(scene);

    if (event->getAction() == TupProjectRequest::Select)
        init(scene);
}

void RotationTweener::layerResponse(const TupLayerResponse *event)
{
    if (event->getAction() == TupProjectRequest::Remove)
        init(scene);
}

void RotationTweener::frameResponse(const TupFrameResponse *event)
{
    if (event->getAction() == TupProjectRequest::Reset && scene && configPanel
            && scene->currentSceneIndex() == event->getSceneIndex()) {
        // The frame remains in Undo storage, but its tweens are no longer active.
        // Rebuild the editor list and discard references to the old selection.
        clearSelection();
        TweenerLifecycleGuard::clearInvalidTweenSelection(configPanel, currentTween);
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

    if (TweenerLifecycleGuard::isFrameInvalidationAction(event->getAction())
            && event->getAction() != TupProjectRequest::Reset
            && initLayer == event->getLayerIndex())
        init(scene);

    if (event->getAction() == TupProjectRequest::Select)
        if (initLayer != event->getLayerIndex() || initScene != event->getSceneIndex())
            init(scene);
}

TupToolPlugin::Mode RotationTweener::currentMode()
{
    return mode;
}

TupToolPlugin::EditMode RotationTweener::currentEditMode()
{
    return editMode;
}

void RotationTweener::resizeNode(qreal scaleFactor)
{
    realFactor = scaleFactor;
    if (target)
        target->resizeNode(scaleFactor);
}

void RotationTweener::updateZoomFactor(qreal scaleFactor)
{
    realFactor = scaleFactor;
}

void RotationTweener::itemResponse(const TupItemResponse *event)
{
    // The executor has already removed this tween. Release the native/SVG
    // graphic item's interaction flags and only this type's tooltip label.
    TweenItemRelease::reconcile(scene, event, TupItemTweener::Rotation, tr("Rotation"));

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
        if (!event->external())
            return;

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
            if (event->getAction() != TupProjectRequest::RemoveTween)
                refreshRebasedTween(affectedTweenId);
            else {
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
            refreshRebasedTween(tweenId);
            if (event->external())
                emit rebasedFrameFollowRequested(initFrame, initLayer, initScene);
        } else if (event->external()) {
            refreshTweenList();
        }
        return;
    }
}
