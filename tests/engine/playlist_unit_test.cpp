// The list of songs: what is read, and that a broken file is refused.
#include <cstdio>
#include <exception>
#include <string>

#include "formats/playlist/playlist.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

int main() {
  const std::string xml = R"(<?xml version="1.0"?>
<Playlist>
  <CueList Num="2">
    <Label CueName="A" Id="7" Title="This &amp; &quot;That&quot; > it" Artist="Somebody"/>
    <Label CueName="B" Id="9" Title="Nine" Artist=""/>
    <Label CueName="C" Id="none" Title="No number"/>
  </CueList>
  <List ListName="Menu"><Label Id="9"/><Label Id="7"/></List>
  <List ListName="Highlight"><Label Id="7"/></List>
  <Other/>
</Playlist>)";
  const auto p = pes::playlist::parse(xml);
  CHECK(p.songs.size() == 2 && p.song(7) && p.song(7)->title == "This & \"That\" > it" && p.song(7)->artist == "Somebody");
  CHECK(!p.song(8) && p.song(9)->artist.empty());
  CHECK(p.list("Menu") && p.list("Menu")->ids == std::vector<int>({9, 7}) && p.list("Highlight")->ids.size() == 1 && !p.list("menu"));
  for (const std::string& broken : {std::string(), std::string("<Playlist>"), xml.substr(0, 60), std::string("<CueList><Label Id=\"")}) {
    bool refused = false;
    try { pes::playlist::parse(broken); } catch (const std::exception&) { refused = true; }
    CHECK(refused);
  }
  std::printf("playlist: %d failures\n", fails);
  return fails != 0;
}
