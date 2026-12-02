// Private-audio portable measurement tool; does not include any recordings.
// Build with the same sources/flags as tests/test_recording_level.cpp.
// render input.raw output.raw rate block factoryIndex inputDb limiterDeltaDb [cal]
// Interleaved stereo float32, latency-aligned, 120 BPM, recording peak guard.
// Optional SKELL_STAGE_TRACE_PREFIX writes raw interleaved stage output before
// latency removal and output guard. Offline only; no plugin audio-thread I/O.
// SKELL_TRY_VOCAL_COMP=1 substitutes Vocal Comp for Program Opto, with the
// same real-unit controls. Research comparison only; factory states unchanged.
#include "../Source/RackModuleFactory.h"
#include "../Source/RackPresets.h"
#include "../Source/OutputPeakGuard.h"
#include "../Source/RecordingCalibration.h"
#include <fstream>
#include <cstdlib>
#include <iostream>
using namespace skl;
int main(int argc,char**argv){
    if(argc!=8&&argc!=9)return 2;
    const bool calibrate=argc==9;
    int sr=atoi(argv[3]),block=atoi(argv[4]),preset=atoi(argv[5]);float input=atof(argv[6]),delta=atof(argv[7]);
    if(sr<32000||sr>192000||block<1||preset<7||preset>=int(factory().size())||!std::isfinite(input)||!std::isfinite(delta))return 2;
    std::ifstream f(argv[1],std::ios::binary|std::ios::ate);if(!f||f.tellg()<=0||size_t(f.tellg())%8)return 3;
    std::vector<float> raw(size_t(f.tellg())/4);f.seekg(0);f.read((char*)raw.data(),raw.size()*4);if(!f)return 3;
    std::vector<std::unique_ptr<ModuleBase>> mods;std::vector<std::array<float,6>> settings;int lat=0;auto& p=factory().at(preset);
    const auto* experiment=std::getenv("SKELL_TRY_VOCAL_COMP");
    const bool tryVocal=experiment&&std::string(experiment)=="1";
    for(auto& s:p.slots){const int actual=tryVocal&&s.type==ProgramOpto?VocalComp:s.type;auto m=makeRackModule(actual);m->prepare(sr,block,2);m->reset();lat+=m->latency();std::array<float,6> k{};for(int j=0;j<info(s.type).numKnobs;j++)k[j]=defaultNorm(actual,j);for(auto [j,v]:s.set)k[j]=toNorm(info(actual).knobs[j],v+(s.type==Limiter&&j==0?delta:0.f));if(s.type==Tune){k[5]=.5f;static_cast<SkellyTune*>(m.get())->setReferenceA(440.f);}m->setTempo(120.);mods.push_back(std::move(m));settings.push_back(k);}
    std::vector<std::ofstream> traces;
    if(const char* prefix=std::getenv("SKELL_STAGE_TRACE_PREFIX")){
        for(size_t j=0;j<p.slots.size();++j){traces.emplace_back(std::string(prefix)+"-"+std::to_string(j)+"-"+std::to_string(p.slots[j].type)+".raw",std::ios::binary);if(!traces.back())return 5;}
    }
    std::vector<float> traceBuffer(size_t(block)*2);
    size_t n=raw.size()/2;std::vector<float> l(n+lat),r(n+lat);float g=db2g(input);for(size_t i=0;i<n;i++){l[i]=raw[2*i]*g;r[i]=raw[2*i+1]*g;}
    float* ptr[]={l.data(),r.data()};OutputPeakGuard guard;guard.prepare(sr); RecordingCalibration cal;cal.prepare(sr);std::vector<float> outTrim(l.size(),1.f);if(calibrate)for(size_t i=0;i<l.size();++i){auto g=cal.input(l[i],r[i],true);l[i]*=g;r[i]*=g;outTrim[i]=cal.output();}
    for(size_t i=0;i<l.size();i+=block){int len=std::min<size_t>(block,l.size()-i);juce::AudioBuffer<float> b(ptr,2,i,len);for(size_t j=0;j<mods.size();j++){
        mods[j]->process(b,settings[j].data(),p.slots[j].on);
        if(!traces.empty()){for(int k=0;k<len;++k){traceBuffer[2*k]=l[i+k];traceBuffer[2*k+1]=r[i+k];}traces[j].write(reinterpret_cast<const char*>(traceBuffer.data()),std::streamsize(len*2*sizeof(float)));if(!traces[j])return 5;}
    }for(int k=0;k<len;k++){auto at=i+k;l[at]*=outTrim[at];r[at]*=outTrim[at];guard.process(l[at],r[at],true);if(!std::isfinite(l[at])||!std::isfinite(r[at]))return 4;}}
    std::ofstream o(argv[2],std::ios::binary);for(size_t i=lat;i<l.size();i++){o.write((char*)&l[i],4);o.write((char*)&r[i],4);}std::cout<<"latency "<<lat<<" frames "<<n<<"\n";return !o;
}
