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

#ifndef TUPNETPROJECTMANAGERHANDLER_H
#define TUPNETPROJECTMANAGERHANDLER_H

#include "tglobal.h"
#include "tupabstractprojectmanagerhandler.h"
#include "tupstoryboard.h"

#include "tupnetprojectmanagerparams.h"
#include "tupprojectresponse.h"
#include "tosd.h"
#include "tupprojectcommand.h"
#include "tupcommandexecutor.h"
#include "tupnetsocket.h"
#include "tupprojectrequest.h"
#include "tupnewprojectpackage.h"
#include "tupconnectpackage.h"
#include "tupimageexportpackage.h"
#include "tupvideoexportpackage.h"
#include "tupstoryboardupdatepackage.h"
#include "tupstoryboardexportpackage.h"
#include "tupstoryboardparser.h"
#include "tupnetfilemanager.h"
#include "tupopenpackage.h"
#include "tupchatpackage.h"
#include "tupclipboardsyncpackage.h"
#include "tupnotificationparser.h"
#include "tupprojectlistparser.h"
#include "tupprojectparser.h"
#include "tuprequestparser.h"
#include "tupackparser.h"
#include "tupcommunicationparser.h"
#include "tuprequestbuilder.h"
#include "tupproject.h"
#include "tupprojectlistdialog.h"
#include "tupchat.h"
#include "tupnotice.h"
#include "tupcollaboratorslist.h"
#include "tupcommandresultparser.h"
#include "tupcommandtracker.h"

#include <QDomDocument>
#include <QTabWidget>
#include <QTemporaryFile>
#include <QTabWidget>
#include <QDesktopWidget>
#include <QMessageBox>
#include <QSplitter>
#include <QTimer>
#include <QSet>
#include <QHash>
#include <QPointF>

class TupNetSocket;

class TUPITUBE_EXPORT TupNetProjectManagerHandler : public TupAbstractProjectHandler
{
    Q_OBJECT

    public:
        TupNetProjectManagerHandler(QObject *parent = nullptr);
        ~TupNetProjectManagerHandler();

        virtual void initialize(TupProjectManagerParams *params);
        virtual bool setupNewProject(TupProjectManagerParams *params);
        virtual bool closeProject();

        virtual void handleProjectRequest(const TupProjectRequest* event);
        virtual bool commandExecuted(TupProjectResponse *response);
        virtual bool saveProject(const QString &fileName, TupProject *project);
        virtual bool loadProject(const QString &fileName, TupProject *project);

        void handlePackage(const QString &root, const QString &package);
        virtual bool isValid() const;
        void sendPackage(const QDomDocument &doc);

        QTabWidget *communicationWidget();
        QWidget *communicationPanel();
        void updateCollaboratorStatus(const QString &login, int state);
        void setCollaborators(const QStringList &users);
        void closeConnection();
        int pendingCommandCount();

    signals:
        void projectPathChanged();
        void soundPathsChanged();
        void savingSuccessful();
        void savingFailed();
        void postOperationDone();
        void connectionHasBeenLost(DisconnectReason reason = DisconnectReason::UnknownDisconnectReason);
        void collaborationRecoveryStarted();
        void collaborationTransportLost();
        void recoverySnapshotAboutToLoad();
        void recoverySnapshotUiReady();
        void collaborationRecoveryFinished();
        void authoritativeModifiedStateChanged(bool modified);
        void pendingCommandCountChanged(int pendingCount);
        void authenticationFailed();
        void newMessageReceived(int messageType);
        void commandResultReceived(const QString &commandId,
                                   const QString &status,
                                   const QString &errorCode,
                                   const QString &message);
        void convertRestoreStackAdvanceRequested(const QString &commandId, bool undoRestore);
        void convertRestoreRequestFinished(const QString &commandId);
        void editNodesRestoreStackAdvanceRequested(const QString &commandId, bool undoRestore);
        void editNodesRestoreRequestFinished(const QString &commandId);
        void setTweenRestoreStackAdvanceRequested(const QString &commandId, bool undoRestore);
        void setTweenRestoreRequestFinished(const QString &commandId);
        void transformRestoreStackAdvanceRequested(const QString &commandId, bool undoRestore);
        void transformRestoreRequestFinished(const QString &commandId);
        void applyMotionTweenRestoreStackAdvanceRequested(const QString &commandId, bool undoRestore);
        void applyMotionTweenRestoreRequestFinished(const QString &commandId);
        void rebaseTweenRestoreStackAdvanceRequested(const QString &commandId, bool undoRestore);
        void rebaseTweenRestoreRequestFinished(const QString &commandId);
        void updateTweenPathRestoreStackAdvanceRequested(const QString &commandId, bool undoRestore);
        void updateTweenPathRestoreRequestFinished(const QString &commandId);
        void removeRestoreStackAdvanceRequested(const QString &commandId, bool undoRestore);
        void removeRestoreRequestFinished(const QString &commandId);
        void groupRestoreStackAdvanceRequested(const QString &commandId, bool undoRestore);
        void groupRestoreRequestFinished(const QString &commandId);
        void authoritativeRestoreConflict(const QString &commandId, bool undoRestore);
        void authoritativeCreatedObjectIdAssigned(const QString &commandId, const QString &objectId);

    public slots:
        void requestAuthoritativeConvertRestore(const QString &commandId, bool undoRestore);
        void requestAuthoritativeEditNodesRestore(const QString &commandId, bool undoRestore);
        void requestAuthoritativeSetTweenRestore(const QString &commandId, bool undoRestore);
        void requestAuthoritativeTransformRestore(const QString &commandId, bool undoRestore);
        void requestAuthoritativeApplyMotionTweenRestore(const QString &commandId, bool undoRestore);
        void requestAuthoritativeRebaseTweenRestore(const QString &commandId, bool undoRestore);
        void requestAuthoritativeUpdateTweenPathRestore(const QString &commandId, bool undoRestore);
        void requestAuthoritativeRemoveRestore(const QString &commandId, bool undoRestore);
        void requestAuthoritativeGroupRestore(const QString &commandId, bool undoRestore);
        void sendExportImageRequest(int frameIndex, int sceneIndex, const QString &title, const QString &topics, const QString &description);
        void updateStoryboardRequest(TupStoryboard *storyboard, int sceneIndex);
        void postStoryboardRequest(int sceneIndex);
        void sendVideoRequest(const QString &title, const QString &topics, const QString &description, int fps, const QList<int> sceneIndexes);

    private slots:
        void sendChatMessage(const QString &message);
        void sendClipboardSync(int sceneIndex, int firstLayer, int lastLayer,
                               int firstFrame, int lastFrame);
        void connectionLost();
        void retryTimedOutCommands();
        void attemptReconnect();
        void connectionRestored();
        void heartbeatTick();
        void recoveryWatchdogExpired();

    private:
        struct ConvertRestoreContext
        {
            int sceneIndex = -1;
            int layerIndex = -1;
            int frameIndex = -1;
            int itemIndex = -1;
            QPointF position;
            int spaceMode = 0;
            int itemType = 0;
            QString objectId;
        };

        struct PendingConvertContext
        {
            int sceneIndex = -1;
            int layerIndex = -1;
            int frameIndex = -1;
            int itemIndex = -1;
            QPointF position;
            int spaceMode = 0;
            int itemType = 0;
            QString objectId;
            QString sourceRepresentation;
            QString targetRepresentation;
        };

        struct PendingGroupContext
        {
            int sceneIndex = -1;
            int layerIndex = -1;
            int frameIndex = -1;
            int itemIndex = -1;
            QPointF position;
            int spaceMode = 0;
            int itemType = 0;
            QString groupObjectId;
            QByteArray memberObjectIds;
        };


        struct PendingUngroupContext
        {
            int sceneIndex = -1;
            int layerIndex = -1;
            int frameIndex = -1;
            int itemIndex = -1;
            QPointF position;
            int spaceMode = 0;
            int itemType = 0;
            QString groupObjectId;
            QString memberObjectIds;
        };

        struct RemoveRestoreContext
        {
            int sceneIndex = -1;
            int layerIndex = -1;
            int frameIndex = -1;
            int itemIndex = -1;
            QPointF position;
            int spaceMode = 0;
            int itemType = 0;
            QString objectId;
        };

        struct PendingRemoveRestoreRequest
        {
            QString originalCommandId;
            bool undoRestore = false;
        };

        struct GroupRestoreContext
        {
            int sceneIndex = -1;
            int layerIndex = -1;
            int frameIndex = -1;
            int itemIndex = -1;
            QPointF position;
            int spaceMode = 0;
            int itemType = 0;
            int originalAction = 0;
            QString groupObjectId;
            QByteArray memberObjectIds;
        };

        struct PendingGroupRestoreRequest
        {
            QString originalCommandId;
            bool undoRestore = false;
        };

        struct EditNodesRestoreContext
        {
            int sceneIndex = -1;
            int layerIndex = -1;
            int frameIndex = -1;
            int itemIndex = -1;
            QPointF position;
            int spaceMode = 0;
            int itemType = 0;
            QString objectId;
        };

        struct SetTweenRestoreContext
        {
            int sceneIndex = -1;
            int layerIndex = -1;
            int frameIndex = -1;
            int itemIndex = -1;
            QPointF position;
            int spaceMode = 0;
            int itemType = 0;
            QString objectId;
        };

        struct TransformRestoreContext
        {
            int sceneIndex = -1; int layerIndex = -1; int frameIndex = -1; int itemIndex = -1;
            QPointF position; int spaceMode = 0; int itemType = 0; QString objectId;
        };

        struct ApplyMotionTweenRestoreContext
        {
            int sceneIndex = -1;
            int layerIndex = -1;
            int frameIndex = -1;
            int itemIndex = -1;
            QPointF position;
            int spaceMode = 0;
            int itemType = 0;
            QString objectId;
        };

        struct RebaseTweenRestoreContext
        {
            int sceneIndex = -1;
            int layerIndex = -1;
            int frameIndex = -1;
            int itemIndex = -1;
            QPointF position;
            int spaceMode = 0;
            int itemType = 0;
            QString objectId;
        };

        struct UpdateTweenPathRestoreContext
        {
            int sceneIndex = -1;
            int layerIndex = -1;
            int frameIndex = -1;
            int itemIndex = -1;
            QPointF position;
            int spaceMode = 0;
            int itemType = 0;
            QString objectId;
        };

        enum class CollaborationState
        {
            Disconnected,
            Connected,
            Recovering,
            Closing
        };

        void loadProjectFromServer(const QString &projectID, const QString &owner);
        void emitRequest(TupProjectRequest *request, bool toStack);
        bool prepareCollaborativeCommand(TupProjectRequest *request);
        void setProject(TupProject *project);
        void resumePendingCommands();
        bool reapplyPendingCommandAfterSnapshot(
            const QString &commandId,
            const QString &authoritativePayload = QString());
        bool reconcileAuthoritativeCreatedObjectId(
            const QString &commandId,
            const QString &authoritativePayload);
        bool applyAuthoritativeConvertResult(
            const QString &commandId,
            const QString &authoritativePayload);
        bool reconcileRejectedOptimisticConvert(
            const QString &commandId,
            const QString &authoritativePayload);
        bool reconcileRejectedOptimisticGroup(const QString &commandId);
        bool reconcileRejectedOptimisticUngroup(
            const QString &commandId);
        bool applyAuthoritativeSetTweenResult(
            const QString &commandId,
            const QString &authoritativePayload);
        bool applyAuthoritativeEditNodesResult(
            const QString &commandId,
            const QString &authoritativePayload);
        bool applyAuthoritativeTransformResult(
            const QString &commandId,
            const QString &authoritativePayload);
        bool applyAuthoritativeApplyMotionTweenResult(
            const QString &commandId,
            const QString &authoritativePayload);
        bool applyAuthoritativeRebaseTweenResult(
            const QString &commandId,
            const QString &authoritativePayload);
        bool applyAuthoritativeUpdateTweenPathResult(
            const QString &commandId,
            const QString &authoritativePayload);
        bool applyAuthoritativeRemoveRestoreResult(
            const QString &commandId,
            const QString &authoritativePayload);
        bool applyAuthoritativeGroupRestoreResult(
            const QString &commandId,
            const QString &authoritativePayload);
        void updateGroupRestoreContextFromPayload(
            const QString &commandId,
            const QString &authoritativePayload);
        void handleProjectEvent(const QString &package);
        void beginAuthoritativeCommandResultRecovery(
            const QString &commandId,
            const QString &status);
        void beginProjectEventGapRecovery();
        void requestProjectSync(bool forceSnapshot = false);
        void handleProjectSyncResponse(const QString &package);
        void finishCollaborationRecovery();
        void updateAuthoritativeModifiedState();
        void notifyPendingCommandCountChanged();
        void startHeartbeat();
        void stopHeartbeat();
        void scheduleReconnect(int delayMs);

        TupNetProjectManagerParams *params;
        TupNetSocket *socket;
        TupCommandTracker *commandTracker;
        QTimer *commandRetryTimer;
        QTimer *reconnectTimer;
        QTimer *heartbeatTimer;
        QTimer *recoveryWatchdogTimer;
        QString projectName;
        QString username;
        TupProject *project;

        QString sign;
        bool ownPackage;
        bool doAction;

        QTabWidget *communicationModule;
        TupChat *chat;
        TupNotice *notices;
        TupCollaboratorsList *collaboratorsList;
        QSplitter *communicationContainer;

        bool projectIsOpen;
        bool dialogIsOpen;
        bool intentionalClose;
        bool reconnecting;
        int reconnectAttempts;
        int reconnectDelayMs;
        int missedHeartbeats;
        CollaborationState collaborationState;
        QString currentProjectId;
        QString currentProjectOwner;
        qint64 lastObservedProjectRevision;
        qint64 lastSavedProjectRevision;
        int lastObservedEventIndex;
        bool recoverySnapshotLoaded;
        bool authoritativeSnapshotRecoveryRequired;
        qint64 snapshotRecoveryRevision;
        QSet<QString> snapshotReconciliationCommands;
        QSet<QString> exhaustedCommandAckIds;
        bool hasLastForwardedSelectSignature;
        QString lastForwardedSelectSignature;
        QHash<QString, QString> provisionalCreatedObjectIds;
        QHash<QString, ConvertRestoreContext> convertRestoreContexts;
        QHash<QString, PendingConvertContext> pendingConvertContexts;
        QHash<QString, PendingGroupContext> pendingGroupContexts;
        QHash<QString, PendingUngroupContext> pendingUngroupContexts;
        QHash<QString, GroupRestoreContext> groupRestoreContexts;
        QHash<QString, PendingGroupRestoreRequest> pendingGroupRestoreRequests;
        QHash<QString, EditNodesRestoreContext> editNodesRestoreContexts;
        QHash<QString, SetTweenRestoreContext> setTweenRestoreContexts;
        QHash<QString, TransformRestoreContext> transformRestoreContexts;
        QHash<QString, ApplyMotionTweenRestoreContext> applyMotionTweenRestoreContexts;
        QHash<QString, RebaseTweenRestoreContext> rebaseTweenRestoreContexts;
        QHash<QString, UpdateTweenPathRestoreContext> updateTweenPathRestoreContexts;
        QHash<QString, RemoveRestoreContext> removeRestoreContexts;
        QHash<QString, PendingRemoveRestoreRequest> pendingRemoveRestoreRequests;
        TupProjectListDialog *dialog;
        DisconnectReason m_disconnectReason = DisconnectReason::UnknownDisconnectReason;
};

#endif
