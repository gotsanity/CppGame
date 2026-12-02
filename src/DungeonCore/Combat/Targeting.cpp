#include "Combat/Targeting.h"

#include "World/LineOfSight.h"

#include <algorithm>

namespace dungeon {

std::vector<int> validTargets(const TargetingRequest& request, Position from, std::span<const TargetCandidate> candidates,
    const Floor& floor, const RevealMap& revealed)
{
    std::vector<TargetCandidate> valid;
    for (const TargetCandidate& candidate : candidates) {
        const int distance = gridDistance(from, candidate.position);
        if (revealed.isRevealed(candidate.position) && distance <= request.range
            && (distance <= 1 || hasLineOfSight(floor, from, candidate.position))) {
            valid.push_back(candidate);
        }
    }
    std::sort(valid.begin(), valid.end(), [&](const TargetCandidate& a, const TargetCandidate& b) {
        const int distanceA = gridDistance(from, a.position);
        const int distanceB = gridDistance(from, b.position);
        return distanceA != distanceB ? distanceA < distanceB : a.id < b.id;
    });
    std::vector<int> ids;
    ids.reserve(valid.size());
    for (const TargetCandidate& candidate : valid) {
        ids.push_back(candidate.id);
    }
    return ids;
}

std::vector<Position> areaOfEffect(const Floor& floor, Position center, int radius)
{
    std::vector<Position> squares;
    if (radius <= 0) {
        return squares;
    }
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            const Position square{center.x + dx, center.y + dy};
            if (floor.isWalkable(square)) {
                squares.push_back(square);
            }
        }
    }
    return squares;
}

} // namespace dungeon
