#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include "competition/fixtures.h"
int main(int, char** argv) {
  auto t = pes::competition::league_round_table(20, 2, false);
  std::ifstream f(argv[1]); int bad = 0, cells = 0;
  for (std::string l; std::getline(f, l);) {
    if (l.rfind("RTR ", 0)) continue;
    std::istringstream in(l.substr(4)); unsigned leg, row; char c; in >> leg >> row >> c;
    for (unsigned j = 0; j < 20; ++j) { unsigned r, h; char comma; in >> r >> comma >> h; ++cells;
      if (t[leg][row][j].round != r || t[leg][row][j].home != h) { if (bad++ < 10) std::printf("diff leg %u row %u col %u: game %u,%u port %u,%u\n", leg, row, j, r, h, t[leg][row][j].round, t[leg][row][j].home); } }
  }
  std::printf("%d cells, %d differ\n", cells, bad);
}
