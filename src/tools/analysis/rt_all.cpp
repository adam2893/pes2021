#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include "competition/fixtures.h"
int main(int, char** argv) {
  std::ifstream f(argv[1]); std::map<unsigned, std::pair<unsigned,unsigned>> shape; std::map<unsigned,unsigned> flag;
  int bad = 0, cells = 0; std::map<unsigned,int> perid;
  std::string l;
  std::ifstream f0(argv[1]);
  while (std::getline(f0, l)) if (l.rfind("RTE ", 0) == 0) { unsigned n,id,fl,legs,size,odd; sscanf(l.c_str(), "RTE n=%u id=%u flag=%u legs=%u size=%u odd=%u", &n,&id,&fl,&legs,&size,&odd); shape[id] = {legs, size - odd}; flag[id]=fl; }
  while (std::getline(f, l)) {
    if (l.rfind("RTR ", 0)) continue;
    std::istringstream in(l.substr(4)); unsigned id, leg, row; char c; in >> id >> leg >> row >> c;
    auto [legs, teams] = shape[id];
    auto t = pes::competition::league_round_table(teams, legs, flag[id]);
    for (unsigned j = 0; ; ++j) { unsigned r, h; char comma; if (!(in >> r >> comma >> h)) break; ++cells; ++perid[id];
      if (j >= t[leg][row].size() || t[leg][row][j].round != r || t[leg][row][j].home != h) { if (bad++ < 8) std::printf("diff id %u leg %u row %u col %u: game %u,%u\n", id, leg, row, j, r, h); } }
  }
  for (auto [id, n] : perid) std::printf("id %u: %d cells (legs %u, teams %u)\n", id, n, shape[id].first, shape[id].second);
  std::printf("%d cells, %d differ\n", cells, bad);
}
