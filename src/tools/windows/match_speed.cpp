// Times of each part of a frame, without a window. match_speed <Data> <start file> <seconds> <still|play> <W> <H> [near] [free] [no=shadow,stadium,players,clear,sticker]: times of each part of a frame, offscreen
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <string>
#include <vector>
#include "sdl/gpu.h"
#include "sdl/menu_renderer.h"
#include "sdl/scene_renderer.h"
#include "match_scene.h"
#include "match_cli.h"
#include "practice.h"
using namespace pes; using namespace pes::platform;
static double ms(){ return SDL_GetTicksNS()/1e6; }
int main(int c,char**v){ SDL_Init(SDL_INIT_VIDEO); double t0=ms(); auto d=menu_device(); const std::string data=v[1];
 const double secs=atof(v[3]); const bool still=!strcmp(v[4],"still"); const uint32_t W=atoi(v[5]),H=atoi(v[6]); bool near=false,free_=false,quiet=false,pipe=false; std::vector<SDL_GPUFence*> fl; std::string no,ground="st002";
 for(int i=7;i<c;++i){ if(!strcmp(v[i],"near"))near=true; if(!strcmp(v[i],"free"))free_=true; if(!strcmp(v[i],"pipe"))pipe=free_=true; if(!strcmp(v[i],"quiet"))quiet=true; if(!strncmp(v[i],"no=",3))no=v[i]+3; if(!strncmp(v[i],"at=",3))ground=v[i]+3; }
 auto has=[&](const char*w){return no.find(w)!=std::string::npos;};
 Controlled start=parse_control(v[2]); Practice p(data,start.traits,start.seed); set_up(p,start); double t1=ms();
 auto match=std::make_unique<MatchScene>(data,"",ground); double t2=ms();
 SceneRenderer r(d,SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
 SDL_GPUTextureCreateInfo ti{}; ti.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM; ti.usage=SDL_GPU_TEXTUREUSAGE_COLOR_TARGET|SDL_GPU_TEXTUREUSAGE_SAMPLER; ti.width=W;ti.height=H;ti.layer_count_or_depth=ti.num_levels=1; auto*target=SDL_CreateGPUTexture(d,&ti);
 if(!quiet) printf("device+match %.0f ms, models %.0f ms\n",t1-t0,t2-t1);
 struct R{double at,sim,of,draw,submit,wait;}; std::vector<R> rows; double begin=ms(); double due=begin; int fr=0;
 while(ms()-begin<secs*1000){ R x{}; double a=ms(); x.at=(a-begin)/1000; if(!still||fr==0) p.frame(Pad{}); double b=ms(); const scene::Scene& all=match->of(p,near); scene::Scene s; const scene::Scene* use=&all;
  if(!no.empty()){ s=all; if(has("stadium")) s.instances.erase(s.instances.begin(),s.instances.end()-std::min<size_t>(22,s.instances.size())); if(has("players")) s.instances.resize(s.instances.size()-22); if(fr==0) for(auto&i:s.instances) for(auto&q:const_cast<scene::Model&>(*i.model).parts){ if(has("shadow")) q.surface.casts=false; if(has("clear")&&q.surface.shading.layer==scene::Layer::clear) q.surface.seen=false; if(has("sticker")&&q.surface.shading.layer==scene::Layer::sticker) q.surface.seen=false; if(has("solid")&&q.surface.shading.layer==scene::Layer::solid) q.surface.seen=false; } use=&s; }
  double e=ms(); auto*cmd=SDL_AcquireGPUCommandBuffer(d); r.draw(cmd,*use,target,W,H); double f=ms(); auto*fence=SDL_SubmitGPUCommandBufferAndAcquireFence(cmd); double g=ms(); if(pipe){ fl.push_back(fence); if(fl.size()>=2){ SDL_WaitForGPUFences(d,true,&fl[0],1); SDL_ReleaseGPUFence(d,fl[0]); fl.erase(fl.begin()); } } else { SDL_WaitForGPUFences(d,true,&fence,1); SDL_ReleaseGPUFence(d,fence); } double h=ms();
  x.sim=b-a;x.of=e-b;x.draw=f-e;x.submit=g-f;x.wait=h-g; rows.push_back(x); ++fr; if(!free_){ due=std::max(due+1000/60.,ms()-20); if(due>ms()) SDL_DelayPrecise(Uint64((due-ms())*1e6)); } }
 auto q=[&](auto get,size_t lo,size_t hi,double k){ std::vector<double> a; for(size_t i=lo;i<hi;++i)a.push_back(get(rows[i])); std::ranges::sort(a); return a.empty()?0.:a[std::min(a.size()-1,size_t(a.size()*k))]; };
 if(!quiet){ for(size_t i=0;i<std::min<size_t>(rows.size(),4);++i) printf("frame %zu: sim %.1f scene %.1f draw %.1f submit %.1f gpu %.1f\n",i,rows[i].sim,rows[i].of,rows[i].draw,rows[i].submit,rows[i].wait);
 for(double s=0;s<secs;){ double w=s<2?.5:s<6?1:5; size_t lo=0; while(lo<rows.size()&&rows[lo].at<s)++lo; size_t hi=lo; while(hi<rows.size()&&rows[hi].at<s+w)++hi; if(hi>lo) printf("%5.1fs n%4zu sim %5.2f/%5.2f scene %5.2f draw %5.2f/%5.2f submit %5.2f gpu %6.2f p95 %6.2f max %6.2f\n",s,hi-lo,q([](R&r){return r.sim;},lo,hi,.5),q([](R&r){return r.sim;},lo,hi,.95),q([](R&r){return r.of;},lo,hi,.5),q([](R&r){return r.draw;},lo,hi,.5),q([](R&r){return r.draw;},lo,hi,.95),q([](R&r){return r.submit;},lo,hi,.5),q([](R&r){return r.wait;},lo,hi,.5),q([](R&r){return r.wait;},lo,hi,.95),q([](R&r){return r.wait;},lo,hi,1)); s+=w; } }
 size_t lo=rows.size()/3,hi=rows.size(); printf("%.1f fps ",(hi-lo)/(rows[hi-1].at-rows[lo].at)); printf("last two thirds: %ux%u %s no=%s sim %.2f scene %.2f draw %.2f submit %.2f gpu med %.2f p95 %.2f min %.2f\n",W,H,still?"still":"play",no.c_str(),q([](R&r){return r.sim;},lo,hi,.5),q([](R&r){return r.of;},lo,hi,.5),q([](R&r){return r.draw;},lo,hi,.5),q([](R&r){return r.submit;},lo,hi,.5),q([](R&r){return r.wait;},lo,hi,.5),q([](R&r){return r.wait;},lo,hi,.95),q([](R&r){return r.wait;},lo,hi,0)); }

