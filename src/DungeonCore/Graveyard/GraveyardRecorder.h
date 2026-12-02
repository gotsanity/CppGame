#pragma once

#include "Game/Snapshot.h"

#include <filesystem>
#include <utility>

namespace dungeon {

// Writes one run to the graveyard file exactly once: the first time it is shown a snapshot whose
// run has finished (Snapshot::finishedRun). Game itself does no file I/O; the executable makes
// one recorder per run and shows it every snapshot.
class GraveyardRecorder {
public:
    explicit GraveyardRecorder(std::filesystem::path path)
        : path_{std::move(path)}
    {
    }

    // Appends the finished run if `snapshot` has one and this recorder hasn't written it yet.
    // Returns true if it wrote the record. Throws std::runtime_error if the file can't be written
    // (and then tries again next time).
    bool recordIfFinished(const Snapshot& snapshot);

    bool recorded() const { return recorded_; }

private:
    std::filesystem::path path_;
    bool recorded_ = false;
};

} // namespace dungeon
