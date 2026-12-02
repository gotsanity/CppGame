#include "Graveyard/GraveyardRecorder.h"

#include "Graveyard/Graveyard.h"

namespace dungeon {

bool GraveyardRecorder::recordIfFinished(const Snapshot& snapshot)
{
    if (recorded_ || !snapshot.finishedRun) {
        return false;
    }
    appendRecord(path_, *snapshot.finishedRun);
    recorded_ = true;
    return true;
}

} // namespace dungeon
