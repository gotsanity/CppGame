#include "World/StarterRoom.h"

namespace dungeon {

Floor makeStarterRoom()
{
    constexpr int width = 30;
    constexpr int height = 12;

    Floor floor{width, height, Tile::Wall};
    for (int y = 1; y < height - 1; ++y) {
        for (int x = 1; x < width - 1; ++x) {
            floor.setTile({x, y}, Tile::Floor);
        }
    }
    return floor;
}

} // namespace dungeon
