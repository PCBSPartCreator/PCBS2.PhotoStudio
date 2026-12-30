#include "Core/Session.h"

#include <algorithm>

using namespace studio;

namespace
{
    bool InsertPathPoint(size_t index, const Pose& pose)
    {
        if (g_points.size() >= kMaximumPathPoints)
        {
            Notify("A camera path can have %d points", static_cast<int>(kMaximumPathPoints));
            return false;
        }
        g_points.insert(g_points.begin() + index, { pose });
        g_selectedPoint = index;
        return true;
    }
}

namespace studio
{
    CameraPath BuildPath() { return { g_points, g_pathDuration }; }

    bool PathComplete()
    {
        if (g_points.size() > 1)
            return true;
        Notify("A camera path needs at least two points");
        return false;
    }

    void AddPathPoint()
    {
        if (!InsertPathPoint(g_points.size(), g_camera.Current()))
            return;
        g_movePoint = false;
        Notify("Point %d added", static_cast<int>(g_points.size()));
    }

    void InsertBetweenPoints()
    {
        if (!PathComplete())
            return;
        const size_t previous = std::min(g_selectedPoint, g_points.size() - 2);
        const float curve = g_points[previous + 1].curve;
        if (!InsertPathPoint(previous + 1, BuildPath().Between(static_cast<float>(previous) + 0.5f)))
            return;
        g_points[g_selectedPoint].curve = curve;
        g_movePoint = true;
    }

    void PlayPath()
    {
        if (g_photoCountdown || !PathComplete())
            return;
        g_path = BuildPath();
        g_pathTime = 0;
        g_playing = true;
    }
}
