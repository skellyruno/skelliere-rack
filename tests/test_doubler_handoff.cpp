#include "AdvancedColorSpace.h"
#include <cstdio>
#include <cstdlib>
using namespace skl;
static void check(bool b,const char* msg){if(!b){std::fprintf(stderr,"FAIL: %s\n",msg);std::exit(1);}}
int main(){
 for(int sr:{8000,44100,48000,96000,192000,384000}){
  PitchDoublerCandidate p(true);p.prepare(sr);p.setVoices({PitchDoublerCandidate::Voice{20,0,-1,1},PitchDoublerCandidate::Voice{30,0,1,1}},1);
  const int n=sr/4,dl=sr/50,dr=sr*3/100;std::vector<float> x(n),y(n);double err=0;
  for(int i=0;i<n;++i){x[i]=.3f*std::sin(2*kPi*173*i/sr)+.1f*std::sin(2*kPi*3171*i/sr);y[i]=.2f*std::sin(2*kPi*293*i/sr);auto z=p.process(x[i],y[i]);err=std::max({err,double(std::abs(z[0]-(i>=dl?x[i-dl]:0.f))),double(std::abs(z[1]-(i>=dr?y[i-dr]:0.f)))});}
  check(err<2e-6,"zero-detune stationary delay mismatch");
  p.reset();p.setVoices({PitchDoublerCandidate::Voice{18,35,-1,1},PitchDoublerCandidate::Voice{18,-35,1,1}},1);PitchDoublerCandidate mono(true),stereo(true);mono.prepare(sr);stereo.prepare(sr);double peak=0,fold=0,step=0;float old=0;
  for(int i=0;i<sr*2;++i){if(i==sr/2||i==sr||i==sr*3/2){float c=i==sr/2?0.f:i==sr?-35.f:35.f;std::array<PitchDoublerCandidate::Voice,2>v{{{18,c,-1,1},{18,-c,1,1}}};p.setVoices(v,1);mono.setVoices(v,1);stereo.setVoices(v,1);}const float a=.25f*std::sin(2*kPi*113*i/sr)+.08f*std::sin(2*kPi*1327*i/sr);auto z=p.process(a,-a);auto m=mono.process(a,0,1),s=stereo.process(a,a,2);fold=std::max(fold,double(std::abs(m[0]-.5f*(s[0]+s[1]))));for(float v:z){check(std::isfinite(v),"nonfinite automation");peak=std::max(peak,double(std::abs(v)));}step=std::max(step,double(std::abs(z[0]-old)));old=z[0];}
  check(fold<2e-6,"mono fold-down mismatch");check(peak<.5,"automation headroom");
  p.reset();p.setVoices({PitchDoublerCandidate::Voice{18,35,-1,1},PitchDoublerCandidate::Voice{18,-35,1,1}},1);
  double hotPeak=0;for(int i=0;i<sr;++i){float v=1.4f*std::sin(2*kPi*233*i/sr);auto z=p.process(v,v);for(float x:z){check(std::isfinite(x),"hot wet nonfinite");hotPeak=std::max(hotPeak,double(std::abs(x)));}}
  check(hotPeak<=.988554,"wet-only safety peak exceeded");std::printf("%d Hz hot full-wet peak %.8f\n",sr,hotPeak);
  p.reset();p.set(18,20,.8f,0);for(int i=0;i<sr/10;++i){float a=.4f*std::sin(2*kPi*221*i/sr);auto z=p.process(a,-a);check(z[0]==a&&z[1]==-a,"zero-wet exact bypass");}
  std::printf("%d Hz stationary max error %.9g; mono fold %.9g; automated peak %.5f; max sample step %.5f\n",sr,err,fold,peak,step);
 }
 // The narrowed handoff must retain actual nonzero detuning on both voices.
 PitchDoublerCandidate p(true);p.prepare(48000);p.setVoices({PitchDoublerCandidate::Voice{18,35,-1,1},PitchDoublerCandidate::Voice{18,-35,1,1}},1);
 // Periodic dual-head modulation creates a narrow sideband comb; test the
 // dominant frequency in a band, not one exact coherent FFT bin.
 std::vector<float> l(48000*4),r(l.size());for(int i=0;i<48000*5;++i){const float x=.3f*std::sin(2*kPi*440*i/48000);auto z=p.process(x,x);if(i>=48000){l[i-48000]=z[0];r[i-48000]=z[1];}}
 auto mag=[](const std::vector<float>& x,double f){double a=0,b=0;const double angle=2*kPi*f/48000;const double c=std::cos(angle),s=std::sin(angle);double u=1,v=0;for(float z:x){a+=z*u;b+=z*v;const double t=u*c-v*s;v=v*c+u*s;u=t;}return std::hypot(a,b)*2/x.size();};
 for(int c=0;c<2;++c){const auto& x=c?r:l;const double expected=440*std::exp2((c?-35.:35.)/1200);double best=0,freq=0;for(double f=expected-1.5;f<=expected+1.5;f+=.25){double a=mag(x,f);if(a>best){best=a;freq=f;}}const double dry=mag(x,440);std::printf("Voice %d expected %.3f Hz dominant %.3f Hz amplitude %.5f; unshifted %.5f\n",c,expected,freq,best,dry);check(best>.1&&best>3*dry,"detune lost");
     double total=0;for(float v:x)total+=double(v)*v;total/=x.size();const double fundamental=mag(x,expected);const double residual=std::max(1e-20,total-.5*fundamental*fundamental);const double sidebandDb=10*std::log10(residual/std::max(1e-20,.5*fundamental*fundamental));
     std::printf("Voice %d unmodeled tone energy %.3f dBc (includes finite-window leakage)\n",c,sidebandDb);check(sidebandDb<-24,"pitch-synchronous handoff sideband regression");}
}
