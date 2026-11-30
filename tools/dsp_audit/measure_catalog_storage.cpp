// Portable catalog allocation audit: same prepare pattern as processor, no JUCE host.
#include "../../Source/RackModuleFactory.h"
#include <cstdio>
#include <cstdlib>
#if defined(__linux__)
#include <malloc.h>
#endif
using namespace skl;
int main(int argc,char** argv){int sr=argc>1?std::atoi(argv[1]):48000,instances=argc>2?std::atoi(argv[2]):1;
#if defined(__linux__)
    auto bytes=[](){auto m=mallinfo2();return size_t(m.uordblks)+size_t(m.hblkhd);};
    const auto before=bytes();
#endif
    using Catalog=std::array<std::array<std::unique_ptr<ModuleBase>,kNumRackTypes>,kNumSlots>;
    std::vector<std::unique_ptr<Catalog>> racks;std::vector<std::unique_ptr<ModuleBase>> tunes;
    size_t arenaFloats=0;
    for(int i=0;i<instances;++i){auto rack=std::make_unique<Catalog>();for(auto& slot:*rack){SlotDelayArena arena;for(int t=Eq;t<kNumRackTypes;++t){if(t==Tune)continue;slot[t]=makeRackModule(t);SlotDelayPreparation scope(arena);slot[t]->prepare(sr,512,2);}arena.storage->shrink_to_fit();arenaFloats+=arena.storage->size();}racks.push_back(std::move(rack));auto tune=makeRackModule(Tune);tune->prepare(sr,512,2);tunes.push_back(std::move(tune));}
    printf("rate=%d instances=%d slot_arena_bytes=%zu",sr,instances,arenaFloats*sizeof(float));
#if defined(__linux__)
    printf(" live_allocator_delta_bytes=%zu",bytes()-before);
#endif
    puts("");
}
