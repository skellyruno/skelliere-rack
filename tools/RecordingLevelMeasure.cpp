// Portable measurement harness, interleaved stereo float32; no recordings stored.
// g++ -std=c++17 -O2 tools/RecordingLevelMeasure.cpp -o level-measure
// level-measure input.raw sampleRate blockSize inputOffsetDb
#include "../Source/RecordingLevelLearn.h"
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <vector>
int main(int argc,char** argv){
    if(argc!=5)return 2;
    const int sr=std::atoi(argv[2]),block=std::atoi(argv[3]);
    const double db=std::atof(argv[4]);
    if(sr<8000||sr>384000||block<1||block>1048576||!std::isfinite(db)||std::abs(db)>80.)return 2;
    std::ifstream f(argv[1],std::ios::binary|std::ios::ate);if(!f||f.tellg()<=0||std::size_t(f.tellg())%8)return 3;
    const auto n=std::size_t(f.tellg())/8;f.seekg(0);
    std::vector<float> raw(std::size_t(block)*2),l(static_cast<std::size_t>(block)),r(static_cast<std::size_t>(block));
    const float gain=float(std::pow(10.,db/20.));
    skl::RecordingLevelLearn learn;learn.prepare(sr);learn.begin();
    for(std::size_t i=0;i<n;i+=std::size_t(block)){
        const auto len=std::min(std::size_t(block),n-i);
        f.read(reinterpret_cast<char*>(raw.data()),std::streamsize(len*8));if(!f)return 3;
        for(std::size_t j=0;j<len;++j){l[j]=raw[2*j]*gain;r[j]=raw[2*j+1]*gain;}
        learn.observe(l.data(),r.data(),int(len));
    }
    std::printf("%d\n",learn.result().tenths);return 0;
}
