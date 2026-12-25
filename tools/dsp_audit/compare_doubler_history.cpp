#include "AdvancedColorSpace.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <vector>
#include <ctime>
using namespace skl;
static double cpu(){timespec ts{};clock_gettime(CLOCK_THREAD_CPUTIME_ID,&ts);return ts.tv_sec*1000.+ts.tv_nsec*1e-6;}
int main(int argc,char** argv){if(argc!=3)return 2;std::ifstream in(argv[1],std::ios::binary);std::vector<float>x;float v;while(in.read((char*)&v,4))x.push_back(v);if(x.size()<2)return 3;std::ofstream out(argv[2],std::ios::binary);for(int sr:{32000,44100,48000,88200,96000,192000})for(int ch:{1,2})for(int mode:{0,1}){PitchDoublerCandidate d;d.prepare(sr);std::vector<float> y(sr*2);double t=cpu();for(int i=0;i<sr;++i){if(mode&&i%(sr/8)==0){float k=float(i/(sr/8));d.set(8+k*6,4+k*3,.8f,.1f*k);if(i==sr/2)d.reset();}const auto r=d.process(x[(i*2)%x.size()],x[(i*2+1)%x.size()],ch);if(!std::isfinite(r[0])||!std::isfinite(r[1]))return 4;y[i*2]=r[0];y[i*2+1]=r[1];}printf("rate=%d ch=%d mode=%d ms=%.4f\n",sr,ch,mode,cpu()-t);out.write((char*)y.data(),y.size()*4);}return !out;}
