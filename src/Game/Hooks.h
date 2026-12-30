#pragma once

#include "Game/Il2Cpp.h"

// Implemented by the addon and called from the hooks. Main thread only.
struct HookClient
{
    // Between BeginCamera and EndCamera the game camera has the pose of the photo studio. BeginCamera returns false when inactive.
    bool (*beginCamera)();
    void (*endCamera)();
    // The game sees no input, and player, interaction and interface updates are skipped.
    bool (*isBlocked)();
    // Runs after all updates of a frame, before the frame is drawn.
    void (*lateUpdate)();
    void (*drawGui)();
    void (*menuButtonClicked)(il2cpp::Object button);
};

// Fails when a hook is missing that is required for safe operation.
bool InstallHooks(const HookClient& client);
