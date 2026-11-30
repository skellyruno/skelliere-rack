#include "RackModuleFactory.h"
#define ConsolidatedModule OldConsolidatedModule
#include "BaselineConsolidatedModules.h"
#undef ConsolidatedModule
#define ResonanceCandidate OldResonanceCandidate
#include "BaselineResonanceCandidate.h"
#undef ResonanceCandidate
#define ConsolidatedModule OldConsolidatedModule
#define ResonanceCandidate OldResonanceCandidate
#define AdvancedRackModule OldAdvancedRackModule
#include "BaselineAdvancedRackModule.h"
#undef AdvancedRackModule
#undef ResonanceCandidate
#undef ConsolidatedModule
#include <cassert>
#include <chrono>
#include <cstdio>
#include <fstream>
using namespace skl;
using Clock=std::chrono::steady_clock;
static constexpr int ts[]={VoxRider,DynamicEQ,Multiband,Resonance,Doubler,Exciter,AirUnified,DeEsserUnified,EchoUnified,RoomUnified,DriveUnified,ClipUnified,StereoUnified,LevelUnified};
struct R{std::vector<float> l,r;double ms;};
static R run(int type,bool old,bool adv,int rate,int block,int ch,bool aut,const std::vector<float>& data){
 std::unique_ptr<ModuleBase> m;if(adv){if(old){auto a=std::make_unique<OldAdvancedRackModule>(type);auto k=advancedDefaults();k[advMode]=1;a->setExtended(k);m=std::move(a);}else{auto a=std::make_unique<AdvancedRackModule>(type);auto k=advancedDefaults();k[advMode]=1;a->setExtended(k);m=std::move(a);}}else if(old)m=std::make_unique<OldConsolidatedModule>(type);else m=std::make_unique<ConsolidatedModule>(type);m->prepare(rate,block,ch);
 R out;out.l=data;if(ch==2){out.r=data;for(auto& x:out.r)x*=.7f;}float* p[]={out.l.data(),out.r.data()};auto begin=Clock::now();
 for(int i=0;i<int(data.size());i+=block){float k[6]{};for(int j=0;j<info(type).numKnobs;++j)k[j]=aut?.1f+.16f*float((i/(rate/13)+j)%6):defaultNorm(type,j);juce::AudioBuffer<float> b(p,ch,i,std::min(block,int(data.size())-i));m->process(b,k,!aut||i/(rate/9)%4!=2);}out.ms=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();return out;
}
int main(){int count=0;for(int sr:{32000,44100,48000,88200,96000,192000}){std::vector<float> input(sr/3+17);for(int i=0;i<int(input.size());++i)input[i]=float(.12*std::sin(2*kPi*173*i/sr)+.08*std::sin(2*kPi*2710*i/sr))*(i/(sr/25)%3?1.f:0.f);for(int type:ts)for(bool adv:{false,true}){if(adv&&!hasAdvancedEngine(type))continue;for(bool aut:{false,true})for(int ch:{1,2}){auto a=run(type,true,adv,sr,257,ch,aut,input),b=run(type,false,adv,sr,257,ch,aut,input);if(a.l!=b.l||a.r!=b.r){printf("FAIL %d %d %d %d %d\n",sr,type,adv,aut,ch);return 1;}++count;}}}printf("%d exact cases across all consolidated and advanced identities\n",count);
 for(int type:ts){std::vector<float> input(192000);for(int i=0;i<int(input.size());++i)input[i]=.15f*std::sin(2*kPi*173*i/192000)+.1f*std::sin(2*kPi*2710*i/192000);for(bool adv:{false,true}){if(adv&&!hasAdvancedEngine(type))continue;double before=1e9,after=1e9;for(int rep=0;rep<3;++rep){auto a=run(type,true,adv,192000,257,2,false,input),b=run(type,false,adv,192000,257,2,false,input);assert(a.l==b.l&&a.r==b.r);before=std::min(before,a.ms);after=std::min(after,b.ms);}printf("%s adv=%d %.3f -> %.3f ms (%.1f%%)\n",displayName(type),adv,before,after,100*(1-after/before));}}}
