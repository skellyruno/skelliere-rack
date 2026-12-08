#include "../Source/CryptSpectrum.h"
#include <cassert>
#include <cstdio>
using namespace skl;
int main(){for(int sr:{32000,44100,48000,88200,96000,192000}){
    CryptSpectrum p;CryptSpectrum::Result r;
    std::vector<float> l(sr),right(sr);for(int i=0;i<sr;++i){l[i]=.1f*std::sin(2*kPi*1000*i/sr);right[i]=-l[i];}
    p.begin(1,2,sr);for(int i=0;i<sr;i+=257)p.feed(l.data()+i,right.data()+i,std::min(257,sr-i));assert(p.read(1,2,r));
    assert(std::abs(r.lufs+20.f)<.15f);assert(std::abs(r.bands[1]+23.0103f)<.05f);assert(r.bands[0]<-55&&r.bands[2]<-55&&r.bands[3]<-55);
    assert(std::abs(r.integrated-r.lufs)<.01f);const auto peak=std::max_element(r.graph.begin(),r.graph.end());assert(peak-r.graph.begin()>=17&&peak-r.graph.begin()<=19);
    // Same session, continued input at 10 Hz publication. A low section below
    // the relative gate must not drag the integrated measurement down.
    for(int j=0;j<20;++j){p.feed(l.data(),right.data(),sr/10);p.read(1,2,r);}
    const float sustained=r.integrated;for(auto& v:l)v*=.001f;for(auto& v:right)v*=.001f;
    for(int j=0;j<20;++j){p.feed(l.data(),right.data(),sr/10);p.read(1,2,r);}assert(r.lufs<-70.f);assert(std::abs(r.integrated-sustained)<.6f);
    for(auto& v:l)v*=1000.f;
    for(auto& v:right)v*=1000.f;
    const float stereo=sustained;p.begin(3,2,sr);p.feed(l.data(),nullptr,sr);assert(p.read(3,2,r));assert(std::abs(stereo-r.lufs-3.0103f)<.01f);
    p.begin(4,2,sr);p.feed(l.data(),nullptr,sr);assert(!p.read(3,2,r));p.begin(5,3,sr);p.feed(l.data(),nullptr,sr);assert(p.read(5,3,r));
    std::printf("%d Hz K-weighted stereo %.3f LUFS-M, mono %.3f LUFS-M, 1k band %.3f dBFS\n",sr,stereo,r.lufs,r.bands[1]);
}}
