#pragma once

#include "tournament.h"
#include <filesystem>

namespace tournament {

/// storage for one tournament
class TournamentStore {
public:
    explicit TournamentStore(std::filesystem::path path) : path_(std::move(path)) {}
    /// return an empty tournament if the file is missing
    Tournament load() const;
    /// save in one transaction
    void save(const Tournament& cup) const;
private:
    std::filesystem::path path_;
};

inline Tournament load(const std::filesystem::path& path) {
    return TournamentStore(path).load();
}

inline void save(const std::filesystem::path& path, const Tournament& cup) {
    TournamentStore(path).save(cup);
}

} // namespace tournament
