// A match report as one line of text, for the log of a session (docs/career-program.md): numbers in a fixed order, "-" for what the match did not know. A
// logged career can so be repeated with the reports it had, whoever plays the matches by then.
#pragma once
#include <string>

#include "match/match_interface.h"

namespace pes::platform {

std::string report_text(const pes::match::Report& r);
// Throws std::invalid_argument for a text that is no report, or one of another version of the format (pes::match::kReportVersion).
pes::match::Report report_from(const std::string& text);

}  // namespace pes::platform
