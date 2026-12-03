#include "Display/Viewport.h"

#include <algorithm>
#include <cassert>

namespace dungeon {

namespace {

// The first floor index shown along one axis.
int axisOrigin(int focus, int floorSize, int viewSize)
{
    if (floorSize <= viewSize) {
        return -((viewSize - floorSize) / 2);
    }
    return std::clamp(focus - viewSize / 2, 0, floorSize - viewSize);
}

} // namespace

Viewport::Viewport(Position origin, int width, int height)
    : origin_{origin}
    , width_{width}
    , height_{height}
{
}

Viewport Viewport::centredOn(Position focus, int floorWidth, int floorHeight, int viewWidth, int viewHeight)
{
    assert(viewWidth > 0 && viewHeight > 0);
    return Viewport{
        {axisOrigin(focus.x, floorWidth, viewWidth), axisOrigin(focus.y, floorHeight, viewHeight)},
        viewWidth,
        viewHeight};
}

} // namespace dungeon
