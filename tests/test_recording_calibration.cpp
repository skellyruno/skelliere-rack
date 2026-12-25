#include "../Source/RecordingCalibration.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <limits>
#include <vector>
using skl::RecordingCalibration;
int main(){
    for(double sr:{32000.,44100.,48000.,88200.,96000.,192000.}){
        RecordingCalibration cal;cal.prepare(sr);
        // Match the optimized rack path: skip disabled settled blocks, but
        // keep detector and output gain active throughout disable transitions.
        RecordingCalibration scalar,fast;scalar.prepare(sr);fast.prepare(sr);
        for(int cycle=0;cycle<6;++cycle){
            const bool enabled=cycle%2==0;
            const int n=int(sr*1.5);
            for(int at=0;at<n;at+=257){const bool use=enabled||!fast.idle();
                for(int i=at;i<std::min(n,at+257);++i){const float x=(cycle==2?.9f:.06f)*std::sin(float(i*.037));
                    const auto a=scalar.input(x,-x*.8f,enabled),b=use?fast.input(x,-x*.8f,enabled):1.f;
                    assert(a==b&&scalar.output()==(use?fast.output():1.f));}
                assert(fast.idle()==scalar.idle());
            }
        }
        for(int i=0;i<int(sr*2);++i)assert(cal.input(0,0,true)==1.f);
        for(int i=0;i<int(sr);++i)assert(cal.input(.0001f,-.0001f,true)==1.f);
        for(int i=0;i<int(sr*6);++i){const auto g=cal.input(.08f,-.04f,true);assert(g>=1.f&&g<=3.981072f);assert(cal.output()>=1.f&&cal.output()<=1.122019f);}
        assert(cal.gain()>3.9f);
        const float held=cal.gain();for(int i=0;i<int(sr);++i)cal.input(0,0,true);assert(cal.gain()>=held&&cal.gain()<=3.981072f);
        const auto loud=cal.input(.95f,-.475f,true);assert(loud*.95f<=1.000001f&&loud>=1.f);
        for(int i=0;i<int(sr);++i){cal.input(.95f,-.475f,true);}
        assert(cal.gain()==1.f);
        cal.reset();for(int i=0;i<int(sr*6);++i)cal.input(.08f,-.04f,true);assert(cal.gain()>3.9f);
        for(int i=0;i<int(sr);++i){cal.input(.08f,-.04f,false);}
        assert(cal.gain()==1.f&&cal.output()==1.f);
        assert(cal.input(std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity(),false)==1.f);
        // Quiet takes converge substantially faster, but stronger takes retain slow learning.
        cal.reset();for(int i=0;i<int(sr*.9);++i){cal.input(.08f,-.04f,true);}
        assert(cal.gain()>3.4f);
        assert(cal.output()<=1.045f);
        cal.reset();for(int i=0;i<int(sr*.25);++i){cal.input(.3f,-.15f,true);}
        assert(cal.gain()==1.f);
        // Alternate quiet and hot takes, including silence, independent stereo peaks,
        // reset and re-enable. Never add clipping to an in-range input.
        for(int cycle=0;cycle<3;++cycle){
            for(int i=0;i<int(sr*1.5);++i){const auto g=cal.input(.06f,-.09f,true);assert(g>=1.f&&g<=3.981072f);}
            for(int i=0;i<int(sr*.2);++i){const auto g=cal.input(0.f,0.f,true);assert(std::isfinite(g));}
            for(int i=0;i<int(sr*.15);++i){const auto g=cal.input(.15f,-.98f,true);assert(g*.98f<=1.000001f);}
            cal.reset();assert(cal.gain()==1.f&&cal.output()==1.f);
        }
        // A single unqualified transient can leave a held peak after a full
        // inactive detector frame. Turning calibration OFF must clear it.
        RecordingCalibration fresh;fresh.prepare(sr);cal.reset();
        const int frame=std::max(1,int(sr*.05));
        assert(cal.input(.20f,0.f,true)==1.f);
        for(int i=1;i<frame;++i){assert(cal.input(0.f,0.f,true)==1.f);}
        assert(cal.input(0.f,0.f,false)==1.f);
        for(int i=0;i<int(sr*1.5);++i){
            assert(cal.input(.08f,-.04f,true)==fresh.input(.08f,-.04f,true));
            assert(cal.output()==fresh.output());
        }
        // Both enabled hot onsets and disable/solo transitions must protect
        // combined input and output trim on a newly loud take.
        for(bool enabled:{false,true})for(float hot:{.26f,.5f,.95f,1.f,1.25f}){
            cal.reset();for(int i=0;i<int(sr*2);++i){cal.input(.08f,-.04f,true);}
            assert(cal.gain()>3.9f);
            const float g=cal.input(.04f,-hot,enabled);
            assert(g>=1.f&&hot*g*cal.output()<=std::max(1.f,hot)+1.e-6f);
            for(int i=0;i<int(sr*.05);++i){
                const float remaining=cal.input(.04f,-hot,enabled);
                assert(hot*remaining*cal.output()<=std::max(1.f,hot)+1.e-6f);
            }
        }
        // Skipping a disabled, settled detector must not affect its next
        // enabled sample, even across odd blocks and rapid toggles.
        for(int block:{1,63,257,1024}){
            RecordingCalibration reference,fast;reference.prepare(sr);fast.prepare(sr);
            const int n=int(sr*4);
            for(int start=0;start<n;start+=block){
                const bool enabled=(start/int(sr*.7))%3==1;
                const bool skip=!enabled&&fast.idle();
                for(int i=start;i<std::min(n,start+block);++i){
                    const float x=(i%1024<1000?.08f:.95f)*std::sin(float(i*.073));
                    const float y=-.7f*x;
                    const float old=reference.input(x,y,enabled);
                    const float now=skip?1.f:fast.input(x,y,enabled);
                    assert(old==now&&reference.output()==fast.output());
                }
            }
            assert(reference.idle()==fast.idle());
        }
        // Same fixed-time detector at awkward host boundaries.
        auto render=[&](int block){RecordingCalibration c;c.prepare(sr);std::vector<float> v;const int n=int(sr*2);for(int a=0;a<n;a+=block)for(int i=a;i<std::min(n,a+block);++i){float x=.07f*std::sin(float(i*6.2831853*180/sr));v.push_back(c.input(x,x*.7f,true));v.push_back(c.output());}return v;};
        assert(render(1)==render(257)&&render(257)==render(1024));
    }
    RecordingCalibration cal;cal.prepare(48000);volatile float sink=0;auto begin=std::chrono::steady_clock::now();for(int i=0;i<4800000;++i){float x=(i%256-128)*.0005f;sink+=cal.input(x,-x*.8f,true)*cal.output();}auto secs=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();std::printf("Recording calibration: six rates, silence, bounds, hot onset, disable, block invariance passed; %.3f ns/sample (detector only)\n",secs/4800000*1e9);(void)sink;
}
