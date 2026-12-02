#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace dungeon {

// Which rest refills a limited-use resource. A long rest refills both kinds.
enum class Recharge {
    ShortRest, // e.g. Second Wind, Action Surge, Channel Divinity
    LongRest,  // e.g. spell slots, Arcane Recovery
};

// A named pool of uses that rests refill: "Second Wind 1/1 (short rest)".
struct LimitedResource {
    std::string id;   // what features refer to it by ("second_wind")
    std::string name; // what the player sees ("Second Wind")
    int uses = 0;     // left now, 0..maximum
    int maximum = 0;
    Recharge recharge = Recharge::LongRest;
};

// The player's limited-use resources. Class features register theirs with grant() (at creation
// or on level-up) and pay with spend(); the rests (Entities/Rest.h) call recharge(), so a
// feature never touches rest code.
class ResourcePool {
public:
    // Registers resource `id` with `maximum` uses, full. Granting an id that exists updates its
    // name, recharge and maximum; the uses change by as much as the maximum did (a feature that
    // scales up gains the new uses at once), kept within 0..maximum.
    void grant(std::string_view id, std::string_view name, int maximum, Recharge recharge);

    // Spends `count` uses of `id`. Returns false, spending nothing, if it has fewer left or
    // there is no such resource.
    bool spend(std::string_view id, int count = 1);

    // Gives back up to `count` uses of `id` (never past its maximum), e.g. a partial recovery.
    // Returns how many were restored (0 for an unknown id).
    int restore(std::string_view id, int count);

    // Uses left (0 for an unknown id).
    int usesLeft(std::string_view id) const;
    bool has(std::string_view id) const { return find(id) != nullptr; }
    const LimitedResource* find(std::string_view id) const;

    // A rest: every resource of kind `rest` is refilled; a long rest refills every resource.
    void recharge(Recharge rest);

    // Every resource, in the order granted.
    const std::vector<LimitedResource>& all() const { return resources_; }

private:
    LimitedResource* findMutable(std::string_view id);

    std::vector<LimitedResource> resources_;
};

} // namespace dungeon
