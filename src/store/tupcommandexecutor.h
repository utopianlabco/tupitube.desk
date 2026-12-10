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

#ifndef TUPCOMMANDEXECUTOR_H
#define TUPCOMMANDEXECUTOR_H

#include "tglobal.h"
#include "tupscene.h"

#include <QObject>

class TupProject;
class TupFrame;
class TupProjectRequest;
class TupFrameResponse;
class TupItemResponse;
class TupSceneResponse;
class TupLayerResponse;
class TupProjectResponse;
class TupLibraryResponse;

class TUPITUBE_EXPORT TupCommandExecutor : public QObject
{
    Q_OBJECT

    public:
        TupCommandExecutor(TupProject *project);
        ~TupCommandExecutor();

        void getScenes(TupSceneResponse *response);
        bool createScene(TupSceneResponse *response);
        bool duplicateScene(TupSceneResponse *response);
        bool createLayer(TupLayerResponse *response);
        bool duplicateLayer(TupLayerResponse *response);
        bool addLipSync(TupLayerResponse *response);
        bool createFrame(TupFrameResponse *response);
        // bool restoreFrameSelection(TupFrameResponse *response);
        
        bool createItem(TupItemResponse *response);
        bool createRasterPath(TupItemResponse *response);
        bool clearRasterCanvas(TupItemResponse *response);

        bool updateLipSync(TupLayerResponse *response);
        
        bool convertItem(TupItemResponse *response);
        bool transformItem(TupItemResponse *response);
        bool setPathItem(TupItemResponse *response);

        bool setBrush(TupItemResponse *response);
        bool setPen(TupItemResponse *response);
        bool setTextColor(TupItemResponse *response);

        bool removeScene(TupSceneResponse *response);
        bool removeLayer(TupLayerResponse *response);
        bool removeLipSync(TupLayerResponse *response);
        bool removeFrame(TupFrameResponse *response);
        bool removeFrameSelection(TupFrameResponse *response);

        bool resetFrame(TupFrameResponse *response);
        
        bool removeItem(TupItemResponse *response);
        bool moveItem(TupItemResponse *response);
        
        bool groupItems(TupItemResponse *response);
        bool ungroupItems(TupItemResponse *response);
        
        bool moveScene(TupSceneResponse *response);
        bool moveLayer(TupLayerResponse *response);
        bool moveFrame(TupFrameResponse *response);
        bool exchangeFrame(TupFrameResponse *response);
        
        bool lockScene(TupSceneResponse *response);
        bool lockLayer(TupLayerResponse *response);
        // bool lockFrame(TupFrameResponse *response);
        
        bool renameScene(TupSceneResponse *response);
        bool renameLayer(TupLayerResponse *response);
        bool renameFrame(TupFrameResponse *response);
        
        void selectScene(TupSceneResponse *response);
        bool selectLayer(TupLayerResponse *response);
        bool selectFrame(TupFrameResponse *response);
        
        bool setFrameVisibility(TupFrameResponse *response);
        bool setLayerVisibility(TupLayerResponse *response);
        bool setSceneVisibility(TupSceneResponse *response);
        
        bool createSymbol(TupLibraryResponse *response);
        bool removeSymbol(TupLibraryResponse *response);
        bool renameSymbol(TupLibraryResponse *response);
        bool moveSymbol(TupLibraryResponse *response);
        bool insertSymbolIntoFrame(TupLibraryResponse *response);
        bool removeSymbolFromFrame(TupLibraryResponse *response);
        
        bool setTween(TupItemResponse *response);
        bool rebaseTween(TupItemResponse *response);
        bool applyMotionTween(TupItemResponse *response);
        bool removeTween(TupItemResponse *response);
        bool updateTweenPath(TupItemResponse *response);
        bool extendFrame(TupFrameResponse *response);
        bool copyFrameSelection(TupFrameResponse *response);
        // bool pasteFrame(TupFrameResponse *response);
        bool pasteFrameSelection(TupFrameResponse *response);
        bool reverseFrameSelection(TupFrameResponse *response);
        bool resetScene(TupSceneResponse *response);

        void setBgColor(TupSceneResponse *response);
        void setFps(TupSceneResponse *response);
        bool setLayerOpacity(TupLayerResponse *response);

    signals:
        void responsed(TupProjectResponse *response);

    private:
        bool validateIndices(int sceneIdx, int layerIdx = -1, int frameIdx = -1, int itemIdx = -1);
        int resolveItemIndex(TupFrame *frame, TupItemResponse *response) const;

        TupProject *project;
        QList<QString> selectionFramesCopy;
        QStringList copyParams;
};

#endif
