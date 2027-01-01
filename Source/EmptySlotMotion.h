#pragma once
#include <algorithm>
#include <cmath>
namespace skl::ui {
// Message-thread-only lid animation. Finite time steps, no heap allocation,
// no continuous animation at rest, and no work for hidden slots.
class EmptySlotMotion {
public:
    bool advance(float seconds,bool visible,bool open) noexcept {
        if(!visible){const bool changed=position!=0.f;position=0.f;return changed;}
        if(!std::isfinite(seconds)||seconds<=0.f)return false;
        const float old=position;
        const float dt=std::min(seconds,.05f);
        const float target=open?1.f:0.f;
        const float k=open?9.0f:11.0f;
        position+=(target-position)*(1.f-std::exp(-k*dt));
        if(std::fabs(target-position)<0.002f)position=target;
        return position!=old;
    }
    float amount()const noexcept {return position;}
    void reset()noexcept{position=0.f;}
private:float position=0.f;
};
}
