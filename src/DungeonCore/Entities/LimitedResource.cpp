#include "Entities/LimitedResource.h"

#include <algorithm>
#include <cassert>

namespace dungeon {

void ResourcePool::grant(std::string_view id, std::string_view name, int maximum, Recharge recharge)
{
    assert(maximum >= 0);
    if (LimitedResource* existing = findMutable(id)) {
        const int change = maximum - existing->maximum;
        existing->name = std::string{name};
        existing->recharge = recharge;
        existing->maximum = maximum;
        existing->uses = std::clamp(existing->uses + change, 0, maximum);
        return;
    }
    resources_.push_back(LimitedResource{std::string{id}, std::string{name}, maximum, maximum, recharge});
}

bool ResourcePool::spend(std::string_view id, int count)
{
    assert(count >= 0);
    LimitedResource* resource = findMutable(id);
    if (resource == nullptr || resource->uses < count) {
        return false;
    }
    resource->uses -= count;
    return true;
}

int ResourcePool::restore(std::string_view id, int count)
{
    LimitedResource* resource = findMutable(id);
    if (resource == nullptr || count <= 0) {
        return 0;
    }
    const int restored = std::min(count, resource->maximum - resource->uses);
    resource->uses += restored;
    return restored;
}

int ResourcePool::usesLeft(std::string_view id) const
{
    const LimitedResource* resource = find(id);
    return resource == nullptr ? 0 : resource->uses;
}

const LimitedResource* ResourcePool::find(std::string_view id) const
{
    const auto found = std::find_if(
        resources_.begin(), resources_.end(), [&](const LimitedResource& resource) { return resource.id == id; });
    return found == resources_.end() ? nullptr : &*found;
}

LimitedResource* ResourcePool::findMutable(std::string_view id)
{
    return const_cast<LimitedResource*>(static_cast<const ResourcePool*>(this)->find(id));
}

void ResourcePool::recharge(Recharge rest)
{
    for (LimitedResource& resource : resources_) {
        if (rest == Recharge::LongRest || resource.recharge == Recharge::ShortRest) {
            resource.uses = resource.maximum;
        }
    }
}

} // namespace dungeon
