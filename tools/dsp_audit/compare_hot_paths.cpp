// Compile with the two original headers extracted from 0eaadc8 (see audit).
// Optional argument: private 44.1 kHz stereo interleaved float32 file.
// No audio or baseline source copies are distributed with this tool.
#include "VocalCompressor.h"
#include "CryptBlend.h"
#define VocalCompressor BaselineVocalCompressor
#include "BaselineVocalCompressor.h"
#undef VocalCompressor
#define CryptBlend BaselineCryptBlend
#include "BaselineCryptBlend.h"
#undef CryptBlend
#include <chrono>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
using namespace skl;
using Clock=std::chrono::steady_clock;
struct Result{std::vector<float> l,r;double elapsed;};
template<class Comp,class Blend> Result run(int sr,int block,int channels,bool automated,int stages,int frames,const std::vector<float>* source=nullptr){
 std::vector<Comp> comps(stages);std::vector<Blend> blends(stages);
 for(int j=0;j<stages;++j){comps[j].prepare(sr,block,channels);blends[j].prepare(sr,block,256);}
 Result result;result.l.resize(frames);if(channels==2)result.r.resize(frames);
 for(int i=0;i<frames;++i){float s=float(.20*std::sin(2*kPi*173*i/sr)+.07*std::sin(2*kPi*5300*i/sr));if(i/(sr/10)%5==3)s=0;result.l[i]=s;if(channels==2)result.r[i]=-.67f*s;}
 if(source){for(int i=0;i<frames;++i){result.l[i]=(*source)[2*i];if(channels==2)result.r[i]=(*source)[2*i+1];}}
 float knobs[6];for(int j=0;j<6;++j)knobs[j]=defaultNorm(VocalComp,j);
 float* data[]={result.l.data(),channels==2?result.r.data():nullptr};
 auto t=Clock::now();for(int i=0;i<frames;i+=block){int n=std::min(block,frames-i);juce::AudioBuffer<float> b(data,channels,i,n);
  for(int j=0;j<stages;++j){bool active=!automated||i/(sr/7)%4!=2;float mix=automated?float((i/(sr/11)+j)%3)*.5f:.65f;float db=automated?float((i/(sr/13)+j)%3-1)*3.f:-.1f;
    if(automated)for(int k=0;k<6;++k)knobs[k]=float(.15+.12*((i/(sr/12)+j+k)%6));
    auto* l=b.getWritePointer(0);auto* r=channels==2?b.getWritePointer(1):nullptr;
    blends[j].begin(l,r,n,0,mix,db,active);comps[j].process(b,knobs,active);blends[j].finish(l,r,n);
  }}result.elapsed=std::chrono::duration<double,std::milli>(Clock::now()-t).count();return result;
}
static bool same(const std::vector<float>& a,const std::vector<float>& b){return a.size()==b.size()&&(a.empty()||std::memcmp(a.data(),b.data(),a.size()*sizeof(float))==0);}
static bool same(const Result& a,const Result& b){return same(a.l,b.l)&&same(a.r,b.r);}
int main(int argc,char** argv){int checked=0;for(int sr:{32000,44100,48000,88200,96000,192000})for(int block:{1,257,1024})for(int channels:{1,2})for(bool automated:{false,true}){int frames=sr/2+17;auto a=run<BaselineVocalCompressor,BaselineCryptBlend>(sr,block,channels,automated,1,frames);auto b=run<VocalCompressor,CryptBlend>(sr,block,channels,automated,1,frames);assert(same(a,b));++checked;}
 printf("%d exact mono/stereo automated/static cases passed\n",checked);fflush(stdout);
 for(int sr:{48000,96000,192000})for(bool aut:{false,true}){double t0=1e9,t1=1e9;for(int rep=0;rep<3;++rep){auto a=run<BaselineVocalCompressor,BaselineCryptBlend>(sr,257,2,aut,21,sr);auto b=run<VocalCompressor,CryptBlend>(sr,257,2,aut,21,sr);assert(same(a,b));t0=std::min(t0,a.elapsed);t1=std::min(t1,b.elapsed);}printf("%d Hz automation=%d 21 stages: %.3f -> %.3f ms (%.2f%% less)\n",sr,aut,t0,t1,100*(1-t1/t0));fflush(stdout);}
 if(argc>1){std::ifstream f(argv[1],std::ios::binary|std::ios::ate);if(!f||f.tellg()<=0||size_t(f.tellg())%8)return 2;
    std::vector<float> x(size_t(f.tellg())/4);f.seekg(0);f.read(reinterpret_cast<char*>(x.data()),x.size()*4);if(!f)return 2;
    for(int block:{257,1024})for(bool aut:{false,true}){
        auto a=run<BaselineVocalCompressor,BaselineCryptBlend>(44100,block,2,aut,4,int(x.size()/2),&x);
        auto b=run<VocalCompressor,CryptBlend>(44100,block,2,aut,4,int(x.size()/2),&x);
        assert(same(a,b));float peak=0;for(float y:b.l){assert(std::isfinite(y));peak=std::max(peak,std::abs(y));}for(float y:b.r){assert(std::isfinite(y));peak=std::max(peak,std::abs(y));}
        printf("Real dry vocal: %zu frames, block %d, automated=%d, exact bytes, sample peak %.6f\n",x.size()/2,block,aut,peak);
    }
 }

}
