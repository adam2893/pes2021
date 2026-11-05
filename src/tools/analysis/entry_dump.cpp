// usage: entry_dump <CompetitionEntry*.bin>  -> team \t row \t comp \t slot
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include "formats/pesdb/pesdb.h"
int main(int, char** argv) {
  std::ifstream f(argv[1], std::ios::binary);
  std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)), {});
  for (auto& e : pes::pesdb::parse_entries(b.data(), b.size())) std::printf("%u\t%u\t%u\t%u\n", e.team_id, e.row_id, e.comp_id, e.slot);
}
