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
        const float step=std::min(seconds,.05f)*(open?5.5f:6.5f);
        position=open?std::min(1.f,position+step):std::max(0.f,position-step);
        return position!=old;
    }
    float amount()const noexcept {return position*position*(3.f-2.f*position);}
    void reset()noexcept{position=0.f;}
private:float position=0.f;
};
}
