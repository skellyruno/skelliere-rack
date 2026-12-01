#include "../Source/NewColorModules.h"
#include "../Source/RackModuleFactory.h"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace skl;
static std::vector<float> render(double sr,const std::vector<float>& in,const float* k,bool corrected,int block,bool active=true){
    NewColorModule m(SkellDope,corrected);m.prepare(sr,block,2);
    auto out=in;for(size_t pos=0;pos<in.size()/2;pos+=block){int n=int(std::min<size_t>(block,in.size()/2-pos));juce::AudioBuffer<float> b(2,n);for(int i=0;i<n;++i){b.getWritePointer(0)[i]=in[2*(pos+i)];b.getWritePointer(1)[i]=in[2*(pos+i)+1];}m.process(b,k,active);for(int i=0;i<n;++i)for(int c=0;c<2;++c){const float x=b.getWritePointer(c)[i];assert(std::isfinite(x));out[2*(pos+i)+c]=x;}}return out;
}
static double gain(const std::vector<float>& in,const std::vector<float>& out){double a=0,b=0;for(size_t i=in.size()/2;i<in.size();++i){a+=double(in[i])*in[i];b+=double(out[i])*out[i];}return 10*std::log10(std::max(b,1.e-30)/a);}
static std::vector<float> tone(int sr,float hz,float amp){std::vector<float> x(2*sr);for(int i=0;i<sr;++i){x[2*i]=amp*std::sin(2*kPi*hz*i/sr);x[2*i+1]=-x[2*i];}return x;}
int main(){for(int sr:{32000,44100,48000,88200,96000,192000})for(int mode:{0,1}){
    float k[kMaxKnobs]{};k[0]=float(mode);k[1]=0;k[2]=1;k[3]=1;k[4]=.5f;
    auto low=tone(sr,180,.01f),quiet=tone(sr,10000,.01f),loud=tone(sr,10000,.4f);
    const auto a=render(sr,low,k,true,257),b=render(sr,quiet,k,true,257),c=render(sr,loud,k,true,257);
    const double lo=gain(low,a),hi=gain(quiet,b),hot=gain(loud,c),legacy=gain(low,render(sr,low,k,false,257));
    assert(std::abs(lo)<.15&&hi>hot+.6&&hi>1&&hot<hi);
    assert(b==render(sr,quiet,k,true,31));for(size_t i=0;i<b.size();i+=2)assert(std::abs(b[i]+b[i+1])<1e-7f);
    k[3]=0;auto off=render(sr,quiet,k,true,257);if(mode==1)assert(off==b);else assert(std::abs(gain(quiet,off))<.001);
    k[1]=1;k[2]=0;assert(render(sr,quiet,k,true,257)==quiet);k[4]=1;assert(std::abs(gain(quiet,render(sr,quiet,k,true,257))-12)<.001);
    assert(render(sr,quiet,k,true,257,false)==quiet);
    k[1]=0;k[2]=0;auto mute=render(sr,quiet,k,true,257);for(auto v:mute)assert(v==0);
    // The default production factory keeps legacy behavior in a normal build.
    float d[kMaxKnobs]{};d[0]=float(mode);d[2]=1;d[3]=1;d[4]=.5f;auto m=makeRackModule(SkellDope);m->prepare(sr,257,2);juce::AudioBuffer<float> z(2,257);for(int i=0;i<257;++i){z.getWritePointer(0)[i]=quiet[2*i];z.getWritePointer(1)[i]=quiet[2*i+1];}m->process(z,d,true);
#if defined(SKELLIERE_CORRECTED_DOPE) && SKELLIERE_CORRECTED_DOPE
    auto expected=render(sr,quiet,d,true,257);
#else
    auto expected=render(sr,quiet,d,false,257);
#endif
    for(int i=0;i<257;++i)for(int ch=0;ch<2;++ch)assert(z.getWritePointer(ch)[i]==expected[2*i+ch]);
    printf("%d mode %d low legacy %.3f corrected %.3f dB; quiet high %.3f loud high %.3f dB\n",sr,mode,legacy,lo,hi,hot);
}puts("Corrected Dope module: 12 profiles, exact dry/bypass/trim, stereo, block partition and factory selection passed");}
