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

#ifndef SHEARTWEENER_H
#define SHEARTWEENER_H

#include "tglobal.h"
#include "tuptoolplugin.h"
#include "shear_settings.h"
#include "tupprojectresponse.h"
#include "shear_configurator.h"
#include "target.h"

#include <QPointF>
#include <QKeySequence>
#include <QGraphicsView>
#include <QDomDocument>
#include <QPointer>

/**
 * @author Gustav Gonzalez 
 * 
*/

class TUPITUBE_PLUGIN ShearTweener : public TupToolPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "co.utopianlab.tupi.TupToolInterface" FILE "sheartool.json")

    public:
        ShearTweener();
        virtual ~ShearTweener();

        virtual void init(TupGraphicsScene *scene);

        virtual QList<TAction::ActionId> keys() const;
        virtual void press(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *scene);
        virtual void move(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *scene);
        virtual void release(const TupInputDeviceInformation *input, TupBrushManager *brushManager, TupGraphicsScene *scene);

        virtual QMap<TAction::ActionId, TAction *>actions() const;
        TAction * getAction(TAction::ActionId toolId);
        int toolType() const;
        virtual QWidget *configurator();

        void aboutToChangeScene(TupGraphicsScene *scene);
        virtual void aboutToChangeTool();

        virtual void updateScene(TupGraphicsScene *scene);
        virtual void saveConfig();

        virtual void sceneResponse(const TupSceneResponse *event);
        virtual void layerResponse(const TupLayerResponse *event);
        virtual void frameResponse(const TupFrameResponse *event);
        virtual void itemResponse(const TupItemResponse *event);

        void resizeNode(qreal scaleFactor);
        void updateZoomFactor(qreal scaleFactor);

        Q_INVOKABLE QString recoveryEditedTweenId() const;
        Q_INVOKABLE bool restoreRecoveryEditedTween(const QString &tweenId);

    signals:
        void tweenRemoved();
        void rebasedFrameFollowRequested(int frameIndex, int layerIndex, int sceneIndex);

    private slots:
        void prepareNewTweenContext();
        void setSelection();
        void setPropertiesMode();
        void updateMode(TupToolPlugin::Mode mode);
        void applyReset();
        void applyTween();
        void removeTween(const QString &tweenId);
        void updateInitFrame(int index);
        void setCurrentTween(const QString &tweenId);
        void updateOriginPoint(const QPointF &point);

    private:
        void setupActions();
        int framesCount();
        void clearSelection();
        void disableSelection();
        void addTarget();
        void removeTweenFromProject(const QString &tweenId);
        QTransform initialStep(TupItemTweener *tween) const;
        void refreshTweenList();
        void refreshAuthoritativeTween(const QString &tweenId);

        QMap<TAction::ActionId, TAction *> shearActions;
        ShearConfigurator *configPanel;

        TupGraphicsScene *scene;
        QList<QGraphicsItem *> objects;

        TupItemTweener *currentTween;
        int initFrame;
        int initLayer;
        int initScene;
        int framesTotal;

        QPointF origin;
        QPointer<Target> target;
        qreal realFactor;

        TupToolPlugin::Mode mode;
        TupToolPlugin::EditMode editMode;

        int baseZValue;
};

#endif
