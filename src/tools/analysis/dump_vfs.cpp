#include <cstdio>
#include "vfs/vfs.h"
int main(int c,char**v){pes::vfs::Vfs f;f.mount_game(v[1]);for(int i=2;i<c;i+=2){auto b=f.read(v[i]);printf("%s from %s %zu\n",v[i],f.source(v[i]).c_str(),b.size());FILE*o=fopen(v[i+1],"wb");fwrite(b.data(),1,b.size(),o);fclose(o);}}
