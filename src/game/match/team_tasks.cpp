#include "match/team_tasks.h"

#include <initializer_list>

namespace pes::match {
namespace {
int32_t plain_rank(int32_t task) {
  switch (task) {
    case 35: case 36: case 37: case 44: case 45: case 46: case 58: case 59: return 0;
    case 29: case 30: case 31: case 32: case 33: case 39: case 40: case 42: case 43: case 51: case 52: case 53: case 60: return 2;
    case 16: case 38: case 47: case 54: case 55: case 105: case 106: case 107: return 3;
    case 34: case 50: case 61: case 109: return 4;
    default: return 5;
  }
}
}  // namespace

int32_t rank_of(int32_t task, int32_t present, const WalkMan& man) {
  const bool sooner = task == present && ((task == Task::offers_himself && man.hurries) || (task == Task::base && man.at_once));
  const int32_t rank = plain_rank(task);
  return rank > 2 && sooner ? 2 : rank;
}
bool outranks(int32_t task, int32_t present, const WalkMan& man) { return rank_of(task, present, man) < rank_of(present, present, man); }

TaskManner manner_of(int32_t task) {
  TaskManner manner{};
  const auto set = [&](std::initializer_list<size_t> which) { for (const size_t n : which) manner[n] = 1; };
  if (task == Task::offers_himself) set({5, 6});
  else if (task >= 29 && task <= 31) set({17, 18, 20, 21, 22});
  else if (task == Task::base) set({17, 18});
  return manner;
}

void ManOrders::give(int32_t given, int32_t frame) {
  task = given;
  if (written[static_cast<size_t>(newest)].task != given) {
    if (static_cast<uint32_t>(written[static_cast<size_t>(newest)].since) < static_cast<uint32_t>(frame)) newest = (newest + 1) % 4;
    written[static_cast<size_t>(newest)] = {given, frame, frame};
  }
  manner = manner_of(given);
}
void ManOrders::clear(int32_t frame) {
  give(Task::none, frame);
  place = {}, next_task = Task::none, next_place = {}, next_648 = 0;
}

}  // namespace pes::match
