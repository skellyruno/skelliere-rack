#include "../../Source/NativeRackEngines.h"
#include <cstdio>
#include <chrono>
#include <fstream>
using namespace skl;
int main(int argc,char** argv){if(argc!=2)return 2;std::ofstream f(argv[1],std::ios::binary);double total=0;for(int sr:{32000,44100,48000,88200,96000,192000})for(int block:{1,128,257,512,1024}){NativeFlangRack mod;mod.prepare(sr,block,2);std::vector<float> l(block),r(block);float* pp[]={l.data(),r.data()};uint32_t rng=157;int sample=0;for(int n=0;n<500;++n){float k[6]{};for(int j=0;j<6;++j)k[j]=defaultNorm(FlangNative,j);k[0]=float((n/55)%4)/3.f;if(n%43>=22){k[1]=.7f;k[2]=.27f;k[3]=.8f;k[4]=.64f;}if(n%167==0)mod.reset();for(int i=0;i<block;++i){rng=1664525u*rng+1013904223u;l[i]=.2f*std::sin(sample*.087f)+.05f*(float(rng>>8)/8388608.f-1);r[i]=.17f*std::cos(sample++*.073f);}juce::AudioBuffer<float>b(pp,2,0,block);auto start=std::chrono::steady_clock::now();mod.process(b,k,n%67<61);total+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();f.write((char*)l.data(),block*sizeof(float));f.write((char*)r.data(),block*sizeof(float));}}printf("30 cases: processing %.3f ms\n",total);}
