// Headless hybrid-World construction (host glue, K5w): builds the World with platform::construct_world from the installed files and a
// base dump, validates it and prints the provenance report against the base. It does not run a season (the fixtures are dump-sourced until K6).
#pragma once
#include <cstdint>
#include <string>

namespace pes::platform {

// club: Team.bin id of the user club (the base dump must be that club's creation boundary). Returns 0 when the World validates, 1 when
// it does not, 2 on unreadable input.
int run_construct(const std::string& data_dir, const std::string& base_dump, uint32_t club, uint64_t seed);

}  // namespace pes::platform
