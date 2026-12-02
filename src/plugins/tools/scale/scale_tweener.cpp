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

#include "scale_tweener.h"
#include "taction.h"
#include "tosd.h"
#include "tupinputdeviceinformation.h"
#include "tupbrushmanager.h"
#include "tupgraphicsscene.h"
#include "tupgraphicobject.h"
#include "tweenitemrelease.h"
#include "tupsvgitem.h"
#include "tupellipseitem.h"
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

ScaleTweener::ScaleTweener() : TupToolPlugin()
{
    setupActions();

    configPanel = nullptr;
    scene = nullptr;
    initFrame = 0;
}

ScaleTweener::~ScaleTweener()
{
}

/* This method initializes the plugin */
void ScaleTweener::init(TupGraphicsScene *gScene)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Scale Tweener::init()]";
    #endif

    scene = gScene;
    objects.clear();

    mode = TupToolPlugin::View;
    editMode = TupToolPlugin::None;
    baseZValue = ZLAYER_BASE + (gScene->currentScene()->layersCount() * ZLAYER_LIMIT);
    initFrame = scene->currentFrameIndex();
    initLayer = scene->currentLayerIndex();
    initScene = scene->currentSceneIndex();

    configPanel->resetUI();

    QList<QPair<QString, QString>> tweenList = gScene->currentScene()->getTweenEntries(TupItemTweener::Scale);
    if (tweenList.size() > 0) {
        configPanel->loadTweenList(tweenList);
        setCurrentTween(tweenList.at(0).second);
    } else {
        configPanel->activeButtonsPanel(false);
    }

    int total = framesCount();
    configPanel->initStartCombo(total, initFrame);
}

void ScaleTweener::updateStartPoint(int index)
{
    if (initFrame != index && index >= 0)
        initFrame = index;
}

/* This method returns the plugin name */
QList<TAction::ActionId> ScaleTweener::keys() const
{
    return QList<TAction::ActionId>() << TAction::Scale;
}

/* This method makes an action when the mouse is pressed on the workspace 
 * depending on the active mode: Selecting an object or Creating a path  
*/

void ScaleTweener::press(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *gScene)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Scale Tweener::press()]";
    #endif

    Q_UNUSED(input)
    Q_UNUSED(brushManager)
    Q_UNUSED(gScene)
}

/* This method is executed while the mouse is pressed and on movement */

void ScaleTweener::move(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *gScene)
{
    Q_UNUSED(input)
    Q_UNUSED(brushManager)
    Q_UNUSED(gScene)
}

/* This method finishes the action started on the press method depending
 * on the active mode: Selecting an object or Creating a path
*/

void ScaleTweener::release(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *gScene)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Scale Tweener::release()]";
    #endif

    Q_UNUSED(input)
    Q_UNUSED(brushManager)

    if (gScene->currentFrameIndex() == initFrame) {
        if (editMode == TupToolPlugin::Selection) {
            #ifdef TUP_DEBUG
                qDebug() << "[Scale Tweener::release()] - Tracing selection mode";
            #endif
            if (gScene->selectedItems().size() > 0) {
                #ifdef TUP_DEBUG
                    qDebug() << "[Scale Tweener::release()] - selection size -> " << gScene->selectedItems().size();
                #endif
                objects = gScene->selectedItems();
                foreach (QGraphicsItem *item, objects) {
                    QString tip = item->toolTip();
                    if (tip.contains(tr("Scale"))) {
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
                    qDebug() << "[Scale Tweener::release()] - Notifying selection...";
                #endif
                configPanel->notifySelection(true);

                QGraphicsItem *item = objects.at(0);
                QTransform transform = item->transform();
                initialXScaleFactor = transform.m11();
                initialYScaleFactor = transform.m22();
                QRectF rect = item->sceneBoundingRect();
                origin = rect.center();
            } else {
                #ifdef TUP_DEBUG
                    qDebug() << "[Scale Tweener::release()] - Selection mode: no items selected";
                #endif
            }
        }
    }
}

/* This method returns the list of actions defined in this plugin */

QMap<TAction::ActionId, TAction *> ScaleTweener::actions() const
{
    return scaleActions;
}

TAction * ScaleTweener::getAction(TAction::ActionId toolId)
{
    return scaleActions[toolId];
}

/* This method returns the list of actions defined in this plugin */

int ScaleTweener::toolType() const
{
    return TupToolInterface::Tweener;
}

/* This method returns the tool panel associated to this plugin */

QWidget *ScaleTweener::configurator()
{
    if (!configPanel) {
        mode = TupToolPlugin::View;

        configPanel = new ScaleConfigurator;
        connect(configPanel, SIGNAL(newTweenContextRequested()),
                this, SLOT(prepareNewTweenContext()), Qt::DirectConnection);
        connect(configPanel, SIGNAL(startingPointChanged(int)), this, SLOT(updateStartPoint(int)));
        connect(configPanel, SIGNAL(clickedApplyTween()), this, SLOT(applyTween()));
        connect(configPanel, SIGNAL(clickedSelect()), this, SLOT(setSelection()));
        connect(configPanel, SIGNAL(clickedResetInterface()), this, SLOT(applyReset()));
        connect(configPanel, SIGNAL(setMode(TupToolPlugin::Mode)), this, SLOT(updateMode(TupToolPlugin::Mode)));
        connect(configPanel, SIGNAL(clickedDefineProperties()), this, SLOT(setPropertiesMode()));
        connect(configPanel, SIGNAL(getTweenData(const QString &)), this, SLOT(setCurrentTween(const QString &)));
        connect(configPanel, SIGNAL(clickedRemoveTween(const QString &)), this, SLOT(removeTween(const QString &)));

        /* SQA: This connections don't work on Windows
        connect(configPanel, &Configurator::startingPointChanged, this, &Tweener::updateStartPoint);
        connect(configPanel, &Configurator::clickedApplyTween, this, &Tweener::applyTween);
        connect(configPanel, &Configurator::clickedSelect, this, &Tweener::setSelection);
        connect(configPanel, &Configurator::clickedResetInterface, this, &Tweener::applyReset);
        connect(configPanel, &Configurator::setMode, this, &Tweener::updateMode);
        connect(configPanel, &Configurator::clickedDefineProperties, this, &Tweener::setPropertiesMode);
        connect(configPanel, &Configurator::getTweenData, this, &Tweener::setCurrentTween);
        connect(configPanel, &Configurator::clickedRemoveTween, this, &Tweener::removeTween);
        */
    }

    return configPanel;
}

/* This method is called when there's a change on/of scene */
void ScaleTweener::aboutToChangeScene(TupGraphicsScene *)
{
}

/* This method is called when this plugin is off */

void ScaleTweener::aboutToChangeTool()
{
    if (editMode == TupToolPlugin::Selection) {
        clearSelection();
        disableSelection();

        return;
    }
}

/* This method defines the actions contained in this plugin */

void ScaleTweener::setupActions()
{
    QString name = tr("Scale Tween");
    QString shortcut = tr("Shift+S");

    TAction *action = new TAction(QPixmap(ICONS_DIR + "scale_tween.png"), name, this);
    action->setCursor(QCursor(kAppProp->themeDir() + "cursors/tweener.png", 0, 0));
    action->setShortcut(QKeySequence(shortcut));
    action->setToolTip(name + " - " + shortcut);
    action->setActionId(TAction::Scale);

    scaleActions.insert(TAction::Scale, action);
}

/* This method saves the settings of this plugin */

void ScaleTweener::saveConfig()
{
}

/* This method updates the workspace when the plugin changes the scene */

void ScaleTweener::updateScene(TupGraphicsScene *gScene)
{
    if (!configPanel || !gScene || !gScene->currentScene())
        return;

    #ifdef TUP_DEBUG
        qDebug() << "[Scale Tweener::updateScene()]";
    #endif

    mode = configPanel->mode();
    configPanel->updateTimelineContext(framesCount(), gScene->currentFrameIndex());

    if (mode == TupToolPlugin::Add) {
        const int frameIndex = gScene->currentFrameIndex();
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
        initFrame = gScene->currentFrameIndex();
    }
}

void ScaleTweener::setCurrentTween(const QString &tweenId)
{
    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    if (!sceneData || !configPanel) {
        currentTween = nullptr;
        return;
    }

    currentTween = sceneData->tweenById(tweenId.trimmed());
    if (currentTween && currentTween->getType() == TupItemTweener::Scale)
        configPanel->setCurrentTween(currentTween);
    else {
        currentTween = nullptr;
        configPanel->setCurrentTween(nullptr);
    }
}

// The active layer is the source of truth at the Add Tween boundary.
void ScaleTweener::prepareNewTweenContext()
{
    if (!configPanel || !scene || !scene->currentScene())
        return;

    initScene = scene->currentSceneIndex();
    initLayer = scene->currentLayerIndex();
    initFrame = scene->currentFrameIndex();
    configPanel->updateTimelineContext(framesCount(), initFrame);
}

int ScaleTweener::framesCount()
{
    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    TupLayer *layer = sceneData ? sceneData->layerAt(scene->currentLayerIndex()) : nullptr;
    return layer ? qMax(1, layer->framesCount()) : 1;
}

/* This method clears selection */
void ScaleTweener::clearSelection()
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
void ScaleTweener::disableSelection()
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
void ScaleTweener::setSelection()
{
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

void ScaleTweener::setPropertiesMode()
{
    editMode = TupToolPlugin::Properties;
    disableSelection();
}

/* This method resets this plugin */
void ScaleTweener::applyReset()
{
    disableSelection();
    clearSelection();

    mode = TupToolPlugin::View;
    editMode = TupToolPlugin::None;

    initFrame = scene->currentFrameIndex();
    initLayer = scene->currentLayerIndex();
    initScene = scene->currentSceneIndex();
}

/* This method applies to the project, the Tween created from this plugin */
void ScaleTweener::applyTween()
{
    QApplication::setOverrideCursor(QCursor(Qt::WaitCursor));

    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    if (!sceneData || !configPanel) {
        QApplication::restoreOverrideCursor();
        return;
    }

    QString name = configPanel->currentTweenName();
    if (name.length() == 0) {
        TOsd::self()->display(TOsd::Warning, tr("Tween name is missing!"));
        QApplication::restoreOverrideCursor();
        return;
    }

    TupItemTweener *identityTween = nullptr;
    if (mode == TupToolPlugin::Edit) {
        const QString selectedTweenId = configPanel->getTweenIdFromList().trimmed();
        TupItemTweener *selectedTween = selectedTweenId.isEmpty()
                ? nullptr
                : sceneData->tweenById(selectedTweenId);
        if (selectedTween && selectedTween->getType() == TupItemTweener::Scale)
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
                qWarning() << "[Scale Tweener::applyTween()] - Existing tween is missing tween_id ->" << sourceTweenName;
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
                if (qgraphicsitem_cast<TupPathItem *>(item))
                    pos = origin;

                TupGraphicObject *graphicObject = scene->currentFrame()->graphicAt(objectIndex);
                objectId = graphicObject ? graphicObject->objectId().trimmed() : QString();
            }

            if (objectIndex < 0 || objectId.isEmpty()) {
                TOsd::self()->display(TOsd::Error, tr("Scale tween members require object identities."));
                QApplication::restoreOverrideCursor();
                return;
            }

            if (representativeObjectId.isEmpty()) {
                representativeObjectId = objectId;
                representativeObjectIndex = objectIndex;
                representativeType = type;
            }

            const QString targetTweenXml = configPanel->tweenToXml(
                        initScene, initLayer, initFrame, tweenId, pos,
                        initialXScaleFactor, initialYScaleFactor);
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
            TOsd::self()->display(TOsd::Error, tr("Scale tween apply payload is empty."));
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
        const QPointF authoritativeOrigin = currentTween->transformOriginPoint();
        const double authoritativeInitialX = currentTween->initXScaleValue();
        const double authoritativeInitialY = currentTween->initYScaleValue();

        initFrame = configPanel->startFrame();
        initLayer = previousInitLayer;
        initScene = scene->currentSceneIndex();

        if (initFrame != previousInitFrame) {
            semanticRebase = true;

            TupScene *sceneData = scene->currentScene();
            TupLayer *layer = sceneData->layerAt(previousInitLayer);
            TupFrame *sourceFrame = layer ? layer->frameAt(previousInitFrame) : nullptr;
            if (!sourceFrame) {
                TOsd::self()->display(TOsd::Error, tr("Scale tween source frame is unavailable!"));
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
                    TOsd::self()->display(TOsd::Error, tr("Scale tween member is missing object identity."));
                    QApplication::restoreOverrideCursor();
                    return;
                }

                const QString targetTweenXml = configPanel->tweenToXml(
                            initScene, initLayer, initFrame, tweenId,
                            authoritativeOrigin, authoritativeInitialX, authoritativeInitialY);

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
                TOsd::self()->display(TOsd::Error, tr("Scale tween has no members to rebase."));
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
                    TOsd::self()->display(TOsd::Error, tr("Scale tween members require object identities."));
                    QApplication::restoreOverrideCursor();
                    return;
                }

                if (representativeObjectId.isEmpty()) {
                    representativeObjectId = objectId;
                    representativeObjectIndex = objectIndex;
                    representativeType = type;
                }

                const QString targetTweenXml = configPanel->tweenToXml(
                            initScene, initLayer, initFrame, tweenId,
                            authoritativeOrigin,
                            authoritativeInitialX, authoritativeInitialY);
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
                TOsd::self()->display(TOsd::Error, tr("Scale tween apply payload is empty."));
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

void ScaleTweener::removeTweenFromProject(const QString &tweenId)
{
    #ifdef TUP_DEBUG
        qDebug() << "[Scale Tweener::removeTweenFromProject()] - name ->" << tweenId;
    #endif

    TupScene *sceneData = scene->currentScene();
    TupItemTweener *tween = sceneData->tweenById(tweenId);
    if (!tween || tween->getType() != TupItemTweener::Scale) {
        #ifdef TUP_DEBUG
            qDebug() << "[Scale Tweener::removeTweenFromProject()] - Scale tween couldn't be found ->" << tweenId;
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
            qDebug() << "[Scale Tweener::removeTweenFromProject()] - Invalid tween frame ->"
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
                    qWarning() << "[Scale Tweener::removeTweenFromProject()] - "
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
                                    QByteArray::number(static_cast<int>(TupItemTweener::Scale)),
                                    QString(), QString(), objectId);
        emit requested(&request);
        requestSent = true;
    }

    if (requestSent) {
        foreach (QGraphicsView * view, scene->views()) {
            foreach (QGraphicsItem *item, view->scene()->items()) {
                QString tip = item->toolTip();
                if (tip.compare("Tweens: " + tr("Scale")) == 0) {
                    item->setToolTip("");
                    item->setTransform(resetTransform);
                } else {
                    if (tip.contains(tr("Scale"))) {
                        tip = tip.replace(tr("Scale") + ",", "");
                        tip = tip.replace(tr("Scale"), "");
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
            qDebug() << "[Scale Tweener::removeTweenFromProject()] - No tween removal request was sent ->" << tweenId;
        #endif
    }
}

QTransform ScaleTweener::initialStep(TupItemTweener *tween) const
{
    QTransform transform;
    if (!tween)
        return transform;

    TupTweenerStep *step = tween->stepAt(0);
    if (!step)
        return transform;

    double scaleX = step->verticalScale();
    double scaleY = step->horizontalScale();
    transform.scale(scaleX, scaleY);

    return transform;
}

void ScaleTweener::removeTween(const QString &tweenId)
{
    removeTweenFromProject(tweenId);
    applyReset();

    const QString nextTweenId = configPanel->getTweenIdFromList();
    if (!nextTweenId.isEmpty())
        setCurrentTween(nextTweenId);
}

void ScaleTweener::updateOriginPoint(const QPointF &point)
{
    origin = point;
}

void ScaleTweener::updateMode(TupToolPlugin::Mode currentMode)
{
    mode = currentMode;

    if (mode == TupToolPlugin::Edit) {
        TupScene *sceneData = scene ? scene->currentScene() : nullptr;
        if (!sceneData || !configPanel) {
            currentTween = nullptr;
            return;
        }

        const QString selectedTweenId = configPanel->getTweenIdFromList().trimmed();
        TupItemTweener *selectedTween = selectedTweenId.isEmpty()
                ? nullptr
                : sceneData->tweenById(selectedTweenId);
        currentTween = (selectedTween && selectedTween->getType() == TupItemTweener::Scale)
                ? selectedTween
                : nullptr;

        if (currentTween) {
            initScene = currentTween->getInitScene();
            initLayer = currentTween->getInitLayer();
            initFrame = currentTween->getInitFrame();

            if (initFrame != scene->currentFrameIndex()) {
                QString selection = QString::number(initLayer) + "," + QString::number(initLayer) + ","
                                    + QString::number(initFrame) + "," + QString::number(initFrame);

                TupProjectRequest request = TupRequestBuilder::createFrameRequest(initScene,
                                                                                  initLayer,
                                                                                  initFrame,
                                                                                  TupProjectRequest::Select, selection);
                emit requested(&request);
            }

            if (objects.isEmpty()) {
                objects = sceneData->getItemsFromTweenId(currentTween->tweenId());
                origin = currentTween->transformOriginPoint();
            }
        } else {
            #ifdef TUP_DEBUG
                qDebug() << "[Scale Tweener::updateMode()] - Current tween pointer is NULL!";
            #endif
        }
    }
}

void ScaleTweener::refreshTweenList()
{
    QList<QPair<QString, QString>> tweenList = scene->currentScene()->getTweenEntries(TupItemTweener::Scale);
    QString tweenId = configPanel->getTweenIdFromList();

    configPanel->loadTweenList(tweenList);

    if (tweenList.isEmpty()) {
        currentTween = nullptr;
        configPanel->setCurrentTween(nullptr);
        return;
    }

    TupItemTweener *selectedTween = scene->currentScene()->tweenById(tweenId);
    if (!selectedTween || selectedTween->getType() != TupItemTweener::Scale)
        tweenId = tweenList.at(0).second;

    setCurrentTween(tweenId);
}

QString ScaleTweener::recoveryEditedTweenId() const
{
    if (!configPanel || configPanel->mode() != TupToolPlugin::Edit)
        return QString();

    const QString tweenId = configPanel->getTweenIdFromList().trimmed();
    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    TupItemTweener *tween = sceneData && !tweenId.isEmpty()
            ? sceneData->tweenById(tweenId) : nullptr;
    if (!tween || tween->getType() != TupItemTweener::Scale)
        return QString();

    return tweenId;
}

bool ScaleTweener::restoreRecoveryEditedTween(const QString &tweenId)
{
    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    TupItemTweener *tween = sceneData && !tweenId.trimmed().isEmpty()
            ? sceneData->tweenById(tweenId) : nullptr;
    if (!configPanel || !tween || tween->getType() != TupItemTweener::Scale)
        return false;

    refreshRebasedTween(tweenId);
    return true;
}

void ScaleTweener::refreshRebasedTween(const QString &tweenId)
{
    TupScene *sceneData = scene ? scene->currentScene() : nullptr;
    if (!sceneData || tweenId.trimmed().isEmpty())
        return;

    TupItemTweener *tween = sceneData->tweenById(tweenId);
    if (!tween || tween->getType() != TupItemTweener::Scale)
        return;

    currentTween = tween;
    initScene = tween->getInitScene();
    initLayer = tween->getInitLayer();
    initFrame = tween->getInitFrame();
    initialXScaleFactor = tween->initXScaleValue();
    initialYScaleFactor = tween->initYScaleValue();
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
}

void ScaleTweener::sceneResponse(const TupSceneResponse *event)
{
    if ((event->getAction() == TupProjectRequest::Remove || event->getAction() == TupProjectRequest::Reset)
        && (scene->currentSceneIndex() == event->getSceneIndex())) {
        init(scene);
    }

    if (event->getAction() == TupProjectRequest::Select)
        init(scene);
}

void ScaleTweener::layerResponse(const TupLayerResponse *event)
{
    if (event->getAction() == TupProjectRequest::Remove)
        init(scene);
}

void ScaleTweener::frameResponse(const TupFrameResponse *event)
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
            && scene->currentLayerIndex() == event->getLayerIndex())
        init(scene);

    if (event->getAction() == TupProjectRequest::Select) {
        if (initLayer != event->getLayerIndex() || initScene != event->getSceneIndex())
            init(scene);
    }
}

void ScaleTweener::itemResponse(const TupItemResponse *event)
{
    // The executor has already removed this tween. Release the native/SVG
    // graphic item's interaction flags and only this type's tooltip label.
    TweenItemRelease::reconcile(scene, event, TupItemTweener::Scale, tr("Scale"));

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
            if (event->getAction() != TupProjectRequest::RemoveTween) {
                refreshRebasedTween(affectedTweenId);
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
            refreshRebasedTween(tweenId);
            if (event->external())
                emit rebasedFrameFollowRequested(initFrame, initLayer, initScene);
        } else if (event->external()) {
            refreshTweenList();
        }
        return;
    }
}
