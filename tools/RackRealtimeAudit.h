#pragma once
// Diagnostic renderer only; never linked into a production VST3 callback.
#include <atomic>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <thread>
#include <cerrno>
#include <cstdlib>
#if defined(__linux__)
#include <sys/syscall.h>
#include <unistd.h>
#endif
namespace rackaudit {
using Clock=std::chrono::steady_clock;
using I64=std::int64_t;
constexpr int warmup=100;
// Fixed control is deliberately calibrated to approximate the full rack median
// on the profiling machine. This is not a universal CPU equivalence.
constexpr int controlIterationsPerSample=760;
inline I64 ns(Clock::time_point t){return std::chrono::duration_cast<std::chrono::nanoseconds>(t.time_since_epoch()).count();}
inline I64 cpuNs(){
#if JUCE_WINDOWS
    FILETIME a{},b{},k{},u{}; if(!GetThreadTimes(GetCurrentThread(),&a,&b,&k,&u))return -1;
    ULARGE_INTEGER kt{},ut{};kt.LowPart=k.dwLowDateTime;kt.HighPart=k.dwHighDateTime;ut.LowPart=u.dwLowDateTime;ut.HighPart=u.dwHighDateTime;return I64((kt.QuadPart+ut.QuadPart)*100);
#elif defined(CLOCK_THREAD_CPUTIME_ID)
    timespec t{};if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t))return -1;return I64(t.tv_sec)*1000000000+t.tv_nsec;
#else
    return -1;
#endif
}
inline I64 cycles(){
#if JUCE_WINDOWS
    ULONG64 value=0;return QueryThreadCycleTime(GetCurrentThread(),&value)?I64(value):-1;
#else
    return -1;
#endif
}
inline I64 tid(){
#if JUCE_WINDOWS
    return GetCurrentThreadId();
#elif defined(__linux__)
    return syscall(SYS_gettid);
#else
    return -1;
#endif
}
inline I64 pid(){
#if JUCE_WINDOWS
    return GetCurrentProcessId();
#elif defined(__linux__)
    return getpid();
#else
    return -1;
#endif
}
inline I64 qpc(){
#if JUCE_WINDOWS
    LARGE_INTEGER c{};return QueryPerformanceCounter(&c)?c.QuadPart:-1;
#else
    return -1;
#endif
}
inline I64 qpcFrequency(){
#if JUCE_WINDOWS
    LARGE_INTEGER c{};return QueryPerformanceFrequency(&c)?c.QuadPart:-1;
#else
    return -1;
#endif
}
inline I64 delta(I64 a,I64 b){return a>=0&&b>=a?b-a:-1;}
inline bool number(const char* s,int lo,int hi,int& out){char* end=nullptr;errno=0;long n=std::strtol(s,&end,10);if(errno||end==s||*end||n<lo||n>hi)return false;out=int(n);return true;}
struct Config{int rate=0,block=0,instances=0,windows=0,monitor=0,omit=-1;std::string mode,workload;};
struct Row{I64 start=0,scheduled=-1,wall=0,dsp=0,cpu=-1,cycle=-1,qpcStart=-1,host=-1,thread=-1;int frames=0;bool finite=true;};
class Probe final:public juce::AudioIODeviceCallback {
public:
    explicit Probe(Config config):c(std::move(config)),rows(size_t(c.windows+warmup)),signal(8192),buffers{juce::AudioBuffer<float>(2,c.block),juce::AudioBuffer<float>(2,c.block)}{for(size_t i=0;i<signal.size();++i)signal[i]=.12f*std::sin(float(i)*.057595865f)+.04f*std::sin(float(i)*.211f);}
    bool prepare(){
        if(c.workload=="control")return true;
        const int types[]={skl::Tune,skl::Eq,skl::FastComp,skl::VocalComp,skl::Resonance,skl::Multiband,skl::Doubler,skl::Exciter,skl::FlangNative,skl::RoomUnified,skl::EchoUnified,skl::SkellRubyQ,skl::SkellMixHead,skl::ClipUnified,skl::DeEsserUnified,skl::NoiseGateUnified,skl::StereoUnified,skl::LevelUnified,skl::ProgramOpto,skl::Trim,skl::Limiter};
        static_assert(std::size(types)==skl::kNumSlots,"audit chain must cover rack");
        for(int k=0;k<c.instances;++k){auto p=std::make_unique<SkellierProcessor>();p->clearRack();for(int i=0;i<skl::kNumSlots;++i){if(i==c.omit)continue;if(!p->addModule(types[i],i))return false;if(skl::hasAdvancedEngine(types[i]))p->apvts.getParameter(p->advancedId(i,skl::advMode))->setValueNotifyingHost(1.f);}p->setCompCharacter(3,skl::VocalComp,1);p->setResonanceEngine(4,skl::Resonance,2);p->setRateAndBufferSizeDetails(c.rate,c.block);p->prepareToPlay(c.rate,c.block);if(c.monitor)p->monitorSpectrum(20);else p->monitorCrypt(-1);processors[size_t(k)]=std::move(p);}return true;
    }
    void process(int n,I64 scheduled=-1,I64 host=-1,float* const* output=nullptr,int channels=0){
        const auto start=Clock::now();const auto q=qpc(),cpu0=cpuNs(),cyc0=cycles();
        for(int ch=0;ch<channels;++ch)if(output[ch])juce::FloatVectorOperations::clear(output[ch],n); // silent hardware output
        const auto i=completed.load(std::memory_order_relaxed);if(i>=rows.size()||failure.load(std::memory_order_relaxed))return;
        if(n!=c.block){failure.store(true,std::memory_order_release);return;}
        auto& r=rows[i];r.start=ns(start);r.scheduled=scheduled;r.host=host;r.qpcStart=q;r.thread=tid();r.frames=n;
        if(c.workload=="rack"){
            for(int k=0;k<c.instances;++k)for(int j=0;j<n;++j){const auto x=signal[(i*size_t(n)+size_t(j))%signal.size()];buffers[k].setSample(0,j,x);buffers[k].setSample(1,j,.77f*x);}
            const auto dsp0=Clock::now();for(int k=0;k<c.instances;++k)processors[k]->processBlock(buffers[k],midi);r.dsp=ns(Clock::now())-ns(dsp0);
            for(int k=0;k<c.instances;++k)for(int ch=0;ch<2;++ch){const auto* p=buffers[k].getReadPointer(ch);for(int j=0;j<n;++j)r.finite=r.finite&&std::isfinite(p[j]);}
        }else{const auto dsp0=Clock::now();auto v=workState;for(int j=0;j<n*c.instances*controlIterationsPerSample;++j){v^=v<<13;v^=v>>17;v^=v<<5;}workState=v;r.dsp=ns(Clock::now())-ns(dsp0);}
        r.cycle=delta(cyc0,cycles());r.cpu=delta(cpu0,cpuNs());r.wall=ns(Clock::now())-r.start;
        if(!r.finite)failure.store(true,std::memory_order_release);
        completed.store(i+1,std::memory_order_release);
    }
    void serviceMonitor(){if(c.monitor&&c.workload=="rack")for(int k=0;k<c.instances;++k){skl::CryptSpectrum::Result result;processors[k]->readCryptSpectrum(result);}}
    void audioDeviceIOCallbackWithContext(const float* const*,int,float* const* out,int channels,int n,const juce::AudioIODeviceCallbackContext& ctx)override{process(n,-1,ctx.hostTimeNs?I64(*ctx.hostTimeNs):-1,out,channels);}
    void audioDeviceAboutToStart(juce::AudioIODevice* dev)override{if(started.exchange(true)||!dev||dev->getCurrentSampleRate()!=c.rate||dev->getCurrentBufferSizeSamples()!=c.block)failure.store(true,std::memory_order_release);}
    void audioDeviceStopped()override{if(completed.load(std::memory_order_acquire)<rows.size())failure.store(true,std::memory_order_release);}
    void audioDeviceError(const juce::String&)override{failure.store(true,std::memory_order_release);}
    void release(){for(auto& p:processors)if(p)p->releaseResources();}
    bool save(const std::string& path,int x0,int x1){std::ofstream f(path);if(!f)return false;const auto frequency=qpcFrequency(),processId=pid();
        f<<"mode,workload,rate,block,instances,monitor,index,start_ns,scheduled_ns,wall_ns,dsp_ns,cpu_ns,thread_cycles,qpc_start,qpc_frequency,host_time_ns,process_id,thread_id,frames,finite,device_xruns_before,device_xruns_after,omitted_slot\n";
        const auto count=completed.load(std::memory_order_acquire);for(size_t i=warmup;i<count;++i){const auto& r=rows[i];f<<c.mode<<','<<c.workload<<','<<c.rate<<','<<c.block<<','<<c.instances<<','<<c.monitor<<','<<i-warmup<<','<<r.start<<','<<r.scheduled<<','<<r.wall<<','<<r.dsp<<','<<r.cpu<<','<<r.cycle<<','<<r.qpcStart<<','<<frequency<<','<<r.host<<','<<processId<<','<<r.thread<<','<<r.frames<<','<<r.finite<<','<<x0<<','<<x1<<','<<c.omit<<'\n';}return bool(f);}
    const Config c;std::vector<Row> rows;std::atomic<size_t> completed{0};std::atomic<bool> failure{false},started{false};std::uint32_t workState=0x4d595df4u;
private:
    std::vector<float> signal;std::array<juce::AudioBuffer<float>,2> buffers;std::array<std::unique_ptr<SkellierProcessor>,2> processors;juce::MidiBuffer midi;
};
inline int run(int argc,char** argv){
    Config c;if((argc!=10&&argc!=11)||!number(argv[3],32000,192000,c.rate)||!number(argv[4],64,1024,c.block)||!number(argv[5],1,2,c.instances)||!number(argv[6],100,100000,c.windows)||!number(argv[9],0,1,c.monitor)){std::fprintf(stderr,"Usage: --rt-audit output.csv rate block instances windows burst|paced|device rack|control monitor(0|1) [omit zero-based slot]\n");return 2;}
    if(argc==11&&!number(argv[10],0,skl::kNumSlots-1,c.omit)){std::fprintf(stderr,"Invalid omitted slot\n");return 2;}
    c.mode=argv[7];c.workload=argv[8];if((c.mode!="burst"&&c.mode!="paced"&&c.mode!="device")||(c.workload!="rack"&&c.workload!="control")||(c.workload=="control"&&c.monitor)){std::fprintf(stderr,"Invalid mode/workload/monitor\n");return 2;}
    juce::ScopedJuceInitialiser_GUI gui;Probe p(c);if(!p.prepare())return 3;int x0=-1,x1=-1;
    if(c.mode=="device"){
        juce::AudioDeviceManager dm;juce::AudioDeviceManager::AudioDeviceSetup setup;setup.sampleRate=c.rate;setup.bufferSize=c.block;setup.useDefaultInputChannels=false;
        const auto err=dm.initialise(0,2,nullptr,false,{},&setup);auto* dev=dm.getCurrentAudioDevice();
        if(err.isNotEmpty()||!dev||!dev->isOpen()||dev->getCurrentSampleRate()!=c.rate||dev->getCurrentBufferSizeSamples()!=c.block||dev->getActiveOutputChannels().countNumberOfSetBits()<2||!dev->getActiveInputChannels().isZero()){std::fprintf(stderr,"Device unavailable or requested rate/buffer/channels not honored: %s\n",err.toRawUTF8());p.release();return 4;}
        std::printf("Device: %s / %s, actual rate %.0f, block %d; silent output, no input\n",dm.getCurrentAudioDeviceType().toRawUTF8(),dev->getName().toRawUTF8(),dev->getCurrentSampleRate(),dev->getCurrentBufferSizeSamples());fflush(stdout);
        x0=dev->getXRunCount();dm.addAudioCallback(&p);const auto stop=Clock::now()+std::chrono::seconds(10)+std::chrono::milliseconds(I64(2000.*p.rows.size()*c.block/c.rate));
        while(p.completed.load(std::memory_order_acquire)<p.rows.size()&&!p.failure.load(std::memory_order_acquire)&&Clock::now()<stop){p.serviceMonitor();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
        dm.removeAudioCallback(&p);if(auto* current=dm.getCurrentAudioDevice())x1=current->getXRunCount();dm.closeAudioDevice();
    }else{
        // Match the real monitor architecture: FFT consumer runs outside the
        // synthetic audio thread. No FFT is scheduled between its releases.
        std::atomic<bool> stopMonitor{false};std::thread monitor;
        if(c.monitor)monitor=std::thread([&]{while(!stopMonitor.load(std::memory_order_acquire)){p.serviceMonitor();std::this_thread::sleep_for(std::chrono::milliseconds(16));}});
        const auto epoch=Clock::now();for(size_t i=0;i<p.rows.size()&&!p.failure.load();++i){I64 scheduled=-1;if(c.mode=="paced"){auto due=epoch+std::chrono::nanoseconds(I64(double(i)*c.block*1e9/c.rate));std::this_thread::sleep_until(due);scheduled=ns(due);}p.process(c.block,scheduled);}
        stopMonitor.store(true,std::memory_order_release);if(monitor.joinable())monitor.join();
    }
    p.release();const bool saved=p.save(argv[2],x0,x1);std::printf("audit mode=%s workload=%s callbacks=%zu/%zu complete=%d finite=%d control_checksum=%u\n",c.mode.c_str(),c.workload.c_str(),p.completed.load(),p.rows.size(),p.completed.load()==p.rows.size(),!p.failure.load(),unsigned(p.workState));return saved&&!p.failure.load()&&p.completed.load()==p.rows.size()?0:5;
}
} // namespace rackaudit
