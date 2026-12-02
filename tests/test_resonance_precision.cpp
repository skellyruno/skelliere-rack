#include "ResonanceCandidate.h"
#include <cstdio>
#include <cassert>
using namespace skl;
int main(){double delta=0,maxLoss=0;int cases=0,improved=0;for(int sr:{32000,44100,48000,96000,192000})for(float focus:{650.f,2500.f,5500.f})for(float q:{3.f,6.f,8.f})for(float off:{-.45f,-.25f,0.f,.25f,.45f}){
    float freqs[]={focus*.45f,focus*std::exp2(off*.25f),focus*1.65f};const double amp[]={.025,.20,.025};double measured[2][3]{};
    for(int mode=0;mode<2;++mode){ResonanceCandidate r;r.prepare(sr);r.set(1,10,focus,q,100,1);r.setPrecision(mode);double a[3]{},b[3]{};for(int i=0;i<sr*2;++i){float x=0;for(int j=0;j<3;++j)x+=float(amp[j]*std::sin(2*kPi*freqs[j]*i/sr));float y=r.process(x,-x)[0];assert(std::isfinite(y));if(i>=sr)for(int j=0;j<3;++j){a[j]+=y*std::cos(2*kPi*freqs[j]*i/sr);b[j]+=y*std::sin(2*kPi*freqs[j]*i/sr);}}for(int j=0;j<3;++j)measured[mode][j]=20*std::log10(2*std::hypot(a[j],b[j])/(sr*amp[j]));}
    double gain=measured[0][1]-measured[1][1];delta+=gain;++cases;improved+=gain>.05;maxLoss=std::max(maxLoss,std::max(std::abs(measured[1][0]),std::abs(measured[1][2])));assert(gain>=-.5);if(gain<-.5)printf("REGRESS sr=%d focus=%f q=%f off=%f cut %f->%f\n",sr,focus,q,off,measured[0][1],measured[1][1]);if(sr==48000&&focus==2500&&q==6)printf("offset %.2f: %.3f -> %.3f dB, neighbours %.3f/%.3f\n",off,measured[0][1],measured[1][1],measured[1][0],measured[1][2]);
 }assert(delta/cases>.5&&maxLoss<.8);printf("%d cases, %d improved, average extra cut %.3f dB, max collateral %.3f dB\n",cases,improved,delta/cases,maxLoss);}
