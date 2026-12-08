// Compile against baseline and candidate include trees; compare raw outputs.
// Optional private WAV-derived interleaved float input is read locally only.
#include "AdvancedRackModule.h"
#include <cstdio>
#include <fstream>
#include <vector>
using namespace skl;
int main(int argc,char** argv){if(argc!=3)return 2;std::ifstream in(argv[1],std::ios::binary);std::vector<float> input;float v;while(in.read(reinterpret_cast<char*>(&v),4))input.push_back(v);if(input.size()<2||input.size()%2)return 3;std::ofstream out(argv[2],std::ios::binary);if(!out)return 3;
for(int sr:{32000,44100,48000,88200,96000,192000})for(int ch:{1,2})for(bool adv:{false,true})for(bool automate:{false,true}){
 AdvancedRackModule m(Multiband);m.prepare(sr,257,ch);auto ext=advancedDefaults();ext[advMode]=adv?1:0;m.setExtended(ext);float k[6];for(int i=0;i<6;++i)k[i]=defaultNorm(Multiband,i);
 std::vector<float>x(sr),y(sr);for(int i=0;i<sr;++i){x[i]=input[(2*size_t(i))%input.size()];y[i]=input[(2*size_t(i)+1)%input.size()];}float* p[]={x.data(),y.data()};
 for(int i=0;i<sr;i+=257){if(automate&&i%1028==0){k[0]=float((i/1028)%9)/8;ext[advCross+1]=float((i/1028)%11)/10;m.setExtended(ext);}juce::AudioBuffer<float>b(p,ch,i,std::min(257,sr-i));m.process(b,k,true);}for(int i=0;i<sr;++i){if(!std::isfinite(x[i])||!std::isfinite(y[i]))return 4;out.write(reinterpret_cast<char*>(&x[i]),4);if(ch==2)out.write(reinterpret_cast<char*>(&y[i]),4);}printf("rate=%d channels=%d advanced=%d automation=%d\n",sr,ch,adv,automate);
}return !out;}
