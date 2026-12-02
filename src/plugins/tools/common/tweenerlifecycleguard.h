/***************************************************************************
 *   Project TupiTube Desk                                                 *
 *   Project Contact: info@tupitube.com                                    *
 *   Project Website: http://www.tupitube.com                              *
 *                                                                         *
 *   License: GPL v2 or later                                              *
 ***************************************************************************/

#ifndef TWEENERLIFECYCLEGUARD_H
#define TWEENERLIFECYCLEGUARD_H

#include "tupprojectrequest.h"
#include "tupitemtweener.h"

#include <QString>

namespace TweenerLifecycleGuard {

inline bool isFrameInvalidationAction(int action)
{
    return action == TupProjectRequest::Reset
            || action == TupProjectRequest::Remove
            || action == TupProjectRequest::RemoveSelection;
}

template <typename ConfiguratorT>
inline void clearInvalidTweenSelection(ConfiguratorT *configPanel,
                                       TupItemTweener *&currentTween,
                                       QString *currentTweenId = nullptr,
                                       bool closeProperties = true)
{
    currentTween = nullptr;
    if (currentTweenId)
        currentTweenId->clear();

    if (!configPanel)
        return;

    configPanel->setCurrentTween(nullptr);
    configPanel->notifySelection(false);

    if (closeProperties)
        configPanel->closeSettingsPanel();
}

template <typename ConfiguratorT, typename ResolveById>
inline TupItemTweener *resolveEditableTween(ConfiguratorT *configPanel,
                                            ResolveById resolveById,
                                            TupItemTweener::Type expectedType,
                                            TupItemTweener *&currentTween,
                                            QString *currentTweenId = nullptr,
                                            bool closeOnInvalid = true)
{
    if (!configPanel) {
        currentTween = nullptr;
        if (currentTweenId)
            currentTweenId->clear();
        return nullptr;
    }

    const QString selectedTweenId = configPanel->getTweenIdFromList().trimmed();
    TupItemTweener *resolvedTween = selectedTweenId.isEmpty()
            ? nullptr
            : resolveById(selectedTweenId);

    if (!resolvedTween || resolvedTween->getType() != expectedType) {
        if (closeOnInvalid) {
            clearInvalidTweenSelection(configPanel, currentTween, currentTweenId);
        } else {
            currentTween = nullptr;
            if (currentTweenId)
                currentTweenId->clear();
            configPanel->setCurrentTween(nullptr);
            configPanel->notifySelection(false);
        }
        return nullptr;
    }

    currentTween = resolvedTween;
    if (currentTweenId)
        *currentTweenId = resolvedTween->tweenId().trimmed();

    configPanel->setCurrentTween(currentTween);
    return currentTween;
}

} // namespace TweenerLifecycleGuard

#endif
