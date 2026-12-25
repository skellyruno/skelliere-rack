#include <SkellCore/backends/tune/RealtimeTuner.hpp>
#include <chrono>
#include <cstdio>
#include <vector>
#include <fstream>
#include <algorithm>
#include <ctime>
static double cpuUs(){timespec t{};clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec*1.e6+t.tv_nsec*.001;}
int main(int argc,char**argv){if(argc<2)return 2;std::ofstream out(argv[1],std::ios::binary);if(!out)return 2;
for(int sr:{32000,44100,48000,88200,96000,192000}){skelly::CausalPitchTracker pitch;pitch.prepare(sr);pitch.setFastVocalAcquisitionEnabled(true);std::vector<float> source(sr*3);for(size_t i=0;i<source.size();++i){double t=double(i)/sr,f=t<.75?110.:t<1.5?250.:t<2.25?83.:320.;source[i]=(t>.6&&t<.75)||(t>1.35&&t<1.5)?0.f:float(.18*std::sin(2*skelly::kPi*f*t)+.04*std::sin(2*skelly::kPi*f*2*t)+.005*std::sin(2*skelly::kPi*8000*t));}
std::vector<double> times;times.reserve(source.size()/64+64);skelly::PitchEstimate e;double start=cpuUs();for(size_t offset=0;offset<source.size();offset+=128){const double t=cpuUs();for(size_t i=offset;i<std::min(source.size(),offset+128);++i)if(pitch.push(source[i],e)){out.write(reinterpret_cast<char*>(&e.hertz),sizeof(float));out.write(reinterpret_cast<char*>(&e.confidence),sizeof(float));const unsigned char valid=e.valid;out.write(reinterpret_cast<const char*>(&valid),1);}times.push_back(cpuUs()-t);}const double total=cpuUs()-start;std::sort(times.begin(),times.end());printf("rate=%d blocks=%zu cpu_ms=%.3f p99_us=%.3f worst_us=%.3f\n",sr,times.size(),total*.001,times[times.size()*99/100],times.back());}
}
