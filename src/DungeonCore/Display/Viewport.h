#pragma once

#include "World/Position.h"

namespace dungeon {

// The window of floor squares the map view shows. Pure layout maths, no drawing: the
// executable asks which floor square belongs in each screen cell of its map area.
//
// Per axis: when the floor is larger than the view, the view is centred on the focus and
// clamped so it never shows past the floor's edges. When the floor fits inside the view,
// the floor is centred and the leftover cells are padding (the origin is negative).
class Viewport {
public:
    static Viewport centredOn(Position focus, int floorWidth, int floorHeight, int viewWidth, int viewHeight);

    // The floor square shown in the view's top-left cell (off the floor when padding).
    Position origin() const { return origin_; }
    int width() const { return width_; }
    int height() const { return height_; }

    // Floor square -> view cell (relative to the view's top-left), and back.
    Position toScreen(Position floorSquare) const { return {floorSquare.x - origin_.x, floorSquare.y - origin_.y}; }
    Position toFloor(Position screenCell) const { return screenCell + origin_; }

private:
    Viewport(Position origin, int width, int height);

    Position origin_;
    int width_;
    int height_;
};

} // namespace dungeon
