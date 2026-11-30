#include "../Source/CryptSpectrum.h"
#include <cassert>
#include <cstdio>
using namespace skl;
int main(){for(int sr:{32000,44100,48000,88200,96000,192000}){
    CryptSpectrum p;CryptSpectrum::Result r;
    std::vector<float> l(sr),right(sr);for(int i=0;i<sr;++i){l[i]=.1f*std::sin(2*kPi*1000*i/sr);right[i]=-l[i];}
    p.begin(1,2,sr);for(int i=0;i<sr;i+=257)p.feed(l.data()+i,right.data()+i,std::min(257,sr-i));assert(p.read(1,2,r));
    assert(std::abs(r.lufs+20.f)<.15f);assert(std::abs(r.bands[1]+23.0103f)<.05f);assert(r.bands[0]<-55&&r.bands[2]<-55&&r.bands[3]<-55);
    const float stereo=r.lufs;p.begin(3,2,sr);p.feed(l.data(),nullptr,sr);assert(p.read(3,2,r));assert(std::abs(stereo-r.lufs-3.0103f)<.01f);
    p.begin(4,2,sr);p.feed(l.data(),nullptr,sr);assert(!p.read(3,2,r));p.begin(5,3,sr);p.feed(l.data(),nullptr,sr);assert(p.read(5,3,r));
    std::printf("%d Hz K-weighted stereo %.3f LUFS-M, mono %.3f LUFS-M, 1k band %.3f dBFS\n",sr,stereo,r.lufs,r.bands[1]);
}}
