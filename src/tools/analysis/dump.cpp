#include <cstdio>
#include "vfs/vfs.h"
#include "formats/pesdb/pesdb.h"
int main(int,char**a){pes::vfs::Vfs v;v.mount_game(a[1]);auto b=v.read("common/etc/pesdb/Competition.bin");
auto c=pes::pesdb::parse_competitions(b.data(),b.size());
for(auto&x:c){for(int i=0;i<8;i++)printf("%02x ",x.raw[i]);printf("%s\n",x.code.c_str());}}
