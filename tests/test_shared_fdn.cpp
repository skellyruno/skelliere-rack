#include "../Source/Dsp.h"
#include <cassert>
#include <cstdio>
#include <chrono>
#ifdef SKELL_FDN_REFERENCE
#include SKELL_FDN_REFERENCE
using Reference=skellcore_reference::FDNReverb;
#else
using Reference=skellcore::FDNReverb;
#endif
using namespace skl;
int main(){
    for(int sr:{32000,44100,48000,88200,96000,192000}){
        SlotDelayArena arena;
        skellcore::FDNReverbStorage<SlotHistoryVector> shared[3];Reference ref[3];
        constexpr double sizes[]={1.,1.65,.55};
        {SlotDelayPreparation scope(arena);for(int j=0;j<3;++j){shared[j].prepare(sr,sizes[j]);ref[j].prepare(sr,sizes[j]);}}
        const size_t historyFloats=arena.storage->size();
        DelayLine competing[2];{SlotDelayPreparation scope(arena);for(auto& l:competing)l.prepare(int(sr*4.05)+8);}
        const size_t total=arena.storage->size();assert(total==size_t(2*(int(sr*4.05)+8)));assert(historyFloats<total);
        for(int cycle=0;cycle<4;++cycle){
            // Simulate changing effect type: unrelated histories overwrite the arena.
            for(auto& d:competing)d.clear();
            for(int i=0;i<int(historyFloats);++i){competing[0].write(.31f);competing[1].write(-.49f);}
            for(int j=0;j<3;++j){shared[j].reset();ref[j].reset();}
            for(int i=0;i<sr/2;++i){
                if(i%257==0){float d=1.f+float(i%1000)*.004f;for(int j=0;j<3;++j){shared[j].setParameters(d,.24f,float(j+1)/3);ref[j].setParameters(d,.24f,float(j+1)/3);}}
                float x=i<sr/8?float(.1*std::sin(i*.091)+.03*std::cos(i*.038)):0.f,y=-.71f*x;
                for(int j=0;j<3;++j){auto a=shared[j].processFrame(x,y),b=ref[j].processFrame(x,y);assert(a==b);}
            }
        }
        // One independently allocated plate plus three room networks now share
        // the same preallocated slot arena as the largest delay effect.
        size_t plate=0;for(double d:{.0297,.0371,.0411,.0437})plate+=std::max<size_t>(31,size_t(sr*d)|1U);
        printf("%d Hz: shared/isolated exact, 4 resets with dirty history; FDN sample storage removed per 21-slot rack: %zu bytes\n",sr,(historyFloats+plate)*sizeof(float)*21);
    }
}
