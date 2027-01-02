// "Save Team Data": the club of a career, kept in a file of its own, for the matches outside it. Evidence: FINDINGS 2027-01-02.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "storage/storage.h"

namespace pes::ml {

// The team files beside the careers, as slots of their own for ml/save_slots.h.
// shortcut: such a file holds the whole career, of which only the club is read; write the club alone when files are to be exchanged with others.
class TeamFiles : public storage::Storage {
 public:
  explicit TeamFiles(storage::Storage& all) : all_(all) {}
  std::vector<std::string> names() override;
  std::optional<std::vector<uint8_t>> read(const std::string& name) override { return all_.read(kPrefix + name); }
  void write(const std::string& name, const std::vector<uint8_t>& bytes) override { all_.write(kPrefix + name, bytes); }
  void remove(const std::string& name) override { all_.remove(kPrefix + name); }

 private:
  static inline const std::string kPrefix = "team_";
  storage::Storage& all_;
};

// The manager's club, or the national team he has without one, as a further team at the end of `w` with players of its own: as they are in his career,
// but rested, in usual form and without injuries.
struct BroughtTeam {
  enum class Refused : uint8_t { no, unknown_team, too_few } refused = Refused::no;
  uint32_t team = 0;                                  // its handle in `w`
  bool strangers = false;                             // somebody is not in this database
};
BroughtTeam bring_team(World& w, const World& career);

}  // namespace pes::ml
