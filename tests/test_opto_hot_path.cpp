#include "../Source/ProgramOptoCore.h"
#include "ProgramOptoReference.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
static void check(bool b){if(!b){std::fputs("Opto old/new mismatch\n",stderr);std::exit(1);}}
int main(){unsigned long long frames=0;for(int sr:{8000,44100,48000,96000,192000,384000})for(bool candidate:{false,true})for(bool stereo:{false,true}){
    skl::ProgramOptoCore a(candidate);skl::ProgramOptoReference b(candidate);a.prepare(sr);b.prepare(sr);
    for(int n=0;n<sr*2;++n){if(n%std::max(1,sr/10)==0){int j=n/std::max(1,sr/10);float t=-60.f+3.f*j,ratio=1.f+.4f*j,attack=.5f+2*j,release=40.f+40*j,sc=20.f+19*j,make=-12.f+1.5f*j;a.configure(t,ratio,attack,release,sc,make);b.configure(t,ratio,attack,release,sc,make);}
        float x=(n%sr<sr/4?0.f:n%sr<sr/2?.0001f:n%sr<3*sr/4?.03f:.8f)*std::sin(n*.031f),y=.7f*x;
        if(n%997==0)x=std::numeric_limits<float>::infinity();
        if(n%1987==0)y=std::numeric_limits<float>::quiet_NaN();
        float l,r,u,v;a.processPair(x,y,stereo,l,r);b.processPair(x,y,stereo,u,v);check(std::memcmp(&l,&u,4)==0&&std::memcmp(&r,&v,4)==0&&a.gainReductionDb()==b.gainReductionDb());++frames;
        if(n==sr){a.reset();b.reset();}
    }}std::printf("Opto legacy/optimized: %llu bit-identical frames, 24 rate/mode/channel cases\n",frames);}
