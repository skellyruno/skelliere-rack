#include "../Source/RecordingLevelLearn.h"
#include <cassert>
#include <cstdio>
#include <limits>
#include <vector>
#include <chrono>
#include <thread>
using Learn=skl::RecordingLevelLearn;
static void feed(Learn& c,int sr,int block,double seconds,float amplitude){
    std::vector<float> l(std::size_t(block),amplitude),r(std::size_t(block),-amplitude*.7f);
    int n=int(sr*seconds);for(int i=0;i<n;i+=block)c.observe(l.data(),r.data(),std::min(block,n-i));
}
int main(){
    for(int sr:{32000,44100,48000,88200,96000,192000}){
        Learn c;c.prepare(sr);assert(c.result().tenths==Learn::inactive);
        c.begin();feed(c,sr,257,4,0.f);assert(c.result().tenths==Learn::waiting);
        feed(c,sr,257,3,.08f);auto first=c.result();assert(first.tenths>=79&&first.tenths<=82);
        c.begin();assert(c.result().tenths==Learn::waiting);assert(c.consume(first)<0);
        feed(c,sr,1,4,.08f);assert(c.result().tenths==first.tenths);
        c.cancel();assert(c.result().tenths==Learn::inactive);
        // Late peak after quiet learn must lower the recommendation. A stale
        // menu with the earlier recommendation cannot apply the old gain.
        c.begin();feed(c,sr,1024,3,.02f);auto quiet=c.result();assert(quiet.tenths==120);
        float hot=.8f;c.observe(&hot,nullptr,1);auto revised=c.result();assert(revised.tenths==9);
        assert(c.consume(quiet)<0);assert(c.consume(revised)==9);assert(c.result().tenths==Learn::inactive);
        c.begin();feed(c,sr,257,4,.08f);hot=1.f;c.observe(&hot,nullptr,1);assert(c.result().tenths==Learn::invalid);
        c.begin();hot=std::numeric_limits<float>::quiet_NaN();c.observe(&hot,nullptr,1);assert(c.result().tenths==Learn::invalid);
        c.begin();feed(c,sr,257,2,.08f);assert(c.result().tenths==Learn::waiting);c.prepare(sr);assert(c.result().tenths==Learn::inactive);
        c.begin();feed(c,sr,257,4,.00001f);assert(c.result().tenths==Learn::waiting);
        c.begin();feed(c,sr,257,4,.08f);auto a=c.result();c.begin();feed(c,sr,1024,4,.08f);assert(c.result().tenths==a.tenths);
        c.begin();feed(c,sr,1024,121,0.f);assert(c.result().tenths==Learn::invalid);
    }
    // Race a real large callback containing a late peak against the previous
    // menu value. Wait until the callback has reserved or published its result.
    // Both interleavings must reject the obsolete recommendation.
    Learn concurrent;concurrent.prepare(192000);concurrent.begin();feed(concurrent,192000,1024,3,.02f);
    const auto before=concurrent.result();assert(before.tenths==120);
    std::vector<float> block(4000000,.02f);block.back()=.8f;
    std::atomic<bool> done{false};
    std::thread callback([&]{concurrent.observe(block.data(),nullptr,int(block.size()));done.store(true,std::memory_order_release);});
    bool reserved=false;
    while(!done.load(std::memory_order_acquire)){
        if(concurrent.result().updating){reserved=true;break;}
        std::this_thread::yield();
    }
    const int rejected=concurrent.consume(before);callback.join();
    assert(rejected<0&&concurrent.result().tenths==9&&!concurrent.result().updating);
    std::printf("Late-peak concurrent apply rejected (%s)\n",reserved?"in flight observed":"callback completed");
    std::puts("Recording learn: six rates, stale generations, late peak, invalid input, duration, cancellation and block invariance passed");
}
