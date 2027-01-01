// Screenshots and checks use the real plugin editor, not a reconstruction.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/AdvancedPanel.h"
#include "../Source/NativePanel.h"

#include <SkellCore/HeadlessUIRenderer.h>
#include <cstdio>
#include <chrono>
#include <ctime>
#if defined(__linux__)
#include <sys/resource.h>
#endif
#include <fstream>
#include "RackCaptureArgs.h"
#if JUCE_WINDOWS
#include <windows.h>
#include <psapi.h>
// Windows headers may define function-like macros even after JUCE headers.
#undef min
#undef max
#endif
#include "../tests/ProcessorRegression.h"
#include "RackRealtimeAudit.h"
#include "../Source/KeyFileAnalysis.h"

static void visit(juce::Component& component, const std::function<void(juce::Component&)>& action) {
    action(component);
    for (int i = 0; i < component.getNumChildComponents(); ++i)
        visit(*component.getChildComponent(i), action);
}

#include "../tests/ManagedPresetUiRegression.h"
#include "../tests/LifecycleRegression.h"
#include "RackInteractionFilm.h"
#include "RackPerformanceCampaign.h"

// Private audio audit mode for the actual native processor. Same raw format
// and alignment as RecordingPresetRender; this is not a DAW wrapper test.
static int renderHostVocal(const char* input,const char* output,int preset,const char* rackPath=nullptr) {
    if(!rackPath&&(preset<0||preset>=int(skl::factory().size())))return 2;
    std::ifstream f(input,std::ios::binary|std::ios::ate);if(!f||f.tellg()<=0||size_t(f.tellg())%8)return 3;
    std::vector<float> raw(size_t(f.tellg())/sizeof(float));f.seekg(0);f.read(reinterpret_cast<char*>(raw.data()),std::streamsize(raw.size()*sizeof(float)));if(!f)return 3;
    juce::ScopedJuceInitialiser_GUI gui;
    auto processorStorage=std::make_unique<SkellierProcessor>();auto& processor=*processorStorage;if(rackPath){if(!processor.loadRackPreset(juce::File(juce::String::fromUTF8(rackPath))))return 5;}else processor.applyFactory(preset);processor.prepareToPlay(44100,512);
    const size_t frames=raw.size()/2,latency=size_t(processor.rackLatency());
    juce::MidiBuffer midi;std::ofstream out(output,std::ios::binary);if(!out)return 3;
    for(size_t start=0;start<frames+latency;start+=512){
        const int len=int(std::min<size_t>(512,frames+latency-start));juce::AudioBuffer<float> b(2,len);
        for(int i=0;i<len;++i)for(int ch=0;ch<2;++ch)b.setSample(ch,i,start+i<frames?raw[(start+i)*2+ch]:0.f);
        processor.processBlock(b,midi);
        for(int i=0;i<len;++i)if(start+i>=latency){float pair[]={b.getSample(0,i),b.getSample(1,i)};if(!std::isfinite(pair[0])||!std::isfinite(pair[1]))return 4;out.write(reinterpret_cast<const char*>(pair),sizeof(pair));}
    }
    processor.releaseResources();std::printf("Actual processor factory %d latency %zu frames %zu\n",preset,latency,frames);return !out;
}
// Opt-in actual processor capacity stress; no private audio or DAW claims.
static int benchmarkCrypts() {
    using Clock=std::chrono::steady_clock;
    juce::ScopedJuceInitialiser_GUI gui;
    const int types[]={skl::Eq,skl::FastComp,skl::ProgramOpto,skl::DeEsserUnified,skl::SkellRubyQ,skl::NoiseGateUnified,skl::SkellMixHead,skl::FlangNative,skl::EchoUnified,skl::RoomUnified,skl::StereoUnified,skl::Limiter};
    for(int sr:{48000,96000,192000}){
        auto processorStorage=std::make_unique<SkellierProcessor>();auto& p=*processorStorage;auto start=Clock::now();p.prepareToPlay(sr,512);
        const auto prepareMs=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        for(int count:{skl::kPreviousSlots,skl::kNumSlots}){
            p.clearRack();for(int i=0;i<count;++i)if(!p.addModule(types[i%12],i))return 2;
            for(int monitor:{0,1,2}){
                if(monitor==2)p.monitorSpectrum(count-1);else p.monitorCrypt(monitor?count-1:-1);juce::AudioBuffer<float> b(2,512);juce::MidiBuffer midi;
                std::vector<double> times;float peak=0.f;int misses=0;
                for(int i=0;i<400;++i){
                    for(int j=0;j<512;++j){const float x=.1f*std::sin(float((i*512+j)*.057595865));b.setSample(0,j,x);b.setSample(1,j,.77f*x);}
                    start=Clock::now();p.processBlock(b,midi);
                    const auto ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
                    if(i>=32){times.push_back(ms);misses+=ms>512000./sr;}
                    for(int c=0;c<2;++c)for(int j=0;j<512;++j){const float x=b.getSample(c,j);if(!std::isfinite(x))return 3;peak=std::max(peak,std::abs(x));}
                }
                if(monitor==2){skl::CryptSpectrum::Result spectrum;p.readCryptSpectrum(spectrum);}
                if(monitor){skl::CryptLevelProbe::Result result;if(!p.readCryptLevels(result)||result.slot!=count-1)return 4;}
                std::sort(times.begin(),times.end());std::printf("rate=%d crypts=%d monitor=%d prepare_ms=%.2f p50_ms=%.4f p95_ms=%.4f worst_ms=%.4f deadline_misses=%d/%zu peak=%.5f\n",sr,count,int(monitor),prepareMs,times[times.size()/2],times[size_t(.95*(times.size()-1))],times.back(),misses,times.size(),peak);
            }
        }
        p.releaseResources();
    }
    return 0;
}
// Thread CPU clock excludes preemption; wall time includes it. Measurements
// are diagnostic only and do not run in the plugin callback itself.
static double threadCpuMs(){
#if JUCE_WINDOWS
    // GetThreadTimes can advance in 15.625 ms increments. It cannot classify
    // sub-millisecond CPU misses. Use --rt-audit for raw thread cycle telemetry.
    return -1.;
#elif defined(CLOCK_THREAD_CPUTIME_ID)
    timespec t{};if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)!=0)return -1.;return t.tv_sec*1000.+t.tv_nsec*1e-6;
#else
    return -1.;
#endif
}
// Serial actual-processor stress, not a DAW scheduler or hardware guarantee.
static int benchmarkMulti(){
    using Clock=std::chrono::steady_clock;juce::ScopedJuceInitialiser_GUI gui;
    const int types[]={skl::Tune,skl::Eq,skl::FastComp,skl::VocalComp,skl::Resonance,skl::Multiband,skl::Doubler,skl::Exciter,skl::FlangNative,skl::RoomUnified,skl::EchoUnified,skl::SkellRubyQ,skl::SkellMixHead,skl::ClipUnified,skl::DeEsserUnified,skl::NoiseGateUnified,skl::StereoUnified,skl::LevelUnified,skl::ProgramOpto,skl::Trim,skl::Limiter};
    for(int sr:{48000,96000,192000}){
        std::array<std::unique_ptr<SkellierProcessor>,2> ps;
        for(auto& p:ps){p=std::make_unique<SkellierProcessor>();p->clearRack();for(int i=0;i<21;++i){if(!p->addModule(types[i],i))return 2;if(skl::hasAdvancedEngine(types[i]))p->apvts.getParameter(p->advancedId(i,skl::advMode))->setValueNotifyingHost(1.f);}p->setCompCharacter(3,skl::VocalComp,1);p->setResonanceEngine(4,skl::Resonance,2);p->prepareToPlay(sr,512);}
        for(int block:{128,257,512})for(int count:{1,2})for(int monitor:{0,1}){
            std::array<juce::AudioBuffer<float>,2> b{juce::AudioBuffer<float>(2,block),juce::AudioBuffer<float>(2,block)};juce::MidiBuffer midi;
            for(auto& p:ps){if(monitor)p->monitorSpectrum(20);else p->monitorCrypt(-1);}
            std::vector<double> times,cpuTimes;times.reserve(500);cpuTimes.reserve(500);int misses=0,cpuMisses=0,wallOnly=0;float peak=0;
            for(int i=0;i<600;++i){for(int k=0;k<count;++k)for(int j=0;j<block;++j){float x=.12f*std::sin(float((i*block+j)*.057595865))+.04f*std::sin(float((i*block+j)*.211));b[k].setSample(0,j,x);b[k].setSample(1,j,.77f*x);}
                const double cpuStart=threadCpuMs();auto start=Clock::now();for(int k=0;k<count;++k)ps[k]->processBlock(b[k],midi);double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();const double cpuEnd=threadCpuMs(),cpu=cpuStart>=0&&cpuEnd>=cpuStart?cpuEnd-cpuStart:-1.;if(i>=100){times.push_back(ms);misses+=ms>1000.*block/sr;if(cpu>=0){cpuTimes.push_back(cpu);cpuMisses+=cpu>1000.*block/sr;wallOnly+=ms>1000.*block/sr&&cpu<=1000.*block/sr;}}
                for(int k=0;k<count;++k){for(int c=0;c<2;++c)for(int j=0;j<block;++j){float x=b[k].getSample(c,j);if(!std::isfinite(x))return 3;peak=std::max(peak,std::abs(x));}if(monitor&&i%16==0){skl::CryptSpectrum::Result result;ps[k]->readCryptSpectrum(result);}}
            }
            std::sort(times.begin(),times.end());printf("rate=%d block=%d instances=%d spectrum=%d p50_ms=%.4f p95_ms=%.4f p99_ms=%.4f worst_ms=%.4f misses=%d/%zu peak=%.5f\n",sr,block,count,monitor,times[249],times[474],times[494],times.back(),misses,times.size(),peak);if(!cpuTimes.empty()){std::sort(cpuTimes.begin(),cpuTimes.end());printf("CPU rate=%d block=%d instances=%d spectrum=%d p50_ms=%.4f p99_ms=%.4f worst_ms=%.4f cpu_misses=%d wall_only=%d/%zu\n",sr,block,count,monitor,cpuTimes[cpuTimes.size()/2],cpuTimes[cpuTimes.size()*99/100],cpuTimes.back(),cpuMisses,wallOnly,cpuTimes.size());}fflush(stdout);
        }for(auto& p:ps)p->releaseResources();
    }return 0;
}
// Rapid effect switching with two actual processors, excluding UI edit overhead.
static int benchmarkSwitch(){
    using Clock=std::chrono::steady_clock;juce::ScopedJuceInitialiser_GUI gui;
    const int chain[]={skl::Tune,skl::Eq,skl::FastComp,skl::VocalComp,skl::Resonance,skl::Multiband,skl::Doubler,skl::Exciter,skl::FlangNative,skl::RoomUnified,skl::EchoUnified,skl::SkellRubyQ,skl::SkellMixHead,skl::ClipUnified,skl::DeEsserUnified,skl::NoiseGateUnified,skl::StereoUnified,skl::LevelUnified,skl::ProgramOpto,skl::Trim,skl::Limiter};
    const int choices[]={skl::EchoUnified,skl::RoomUnified,skl::Doubler,skl::FlangNative,skl::UpwardComp,skl::PhraseRider};
    for(int sr:{48000,96000,192000}){
        std::array<std::unique_ptr<SkellierProcessor>,2> ps;for(auto& p:ps){p=std::make_unique<SkellierProcessor>();p->clearRack();for(int j=0;j<21;++j)if(!p->addModule(chain[j],j))return 2;p->prepareToPlay(sr,128);}
        std::array<juce::AudioBuffer<float>,2> b{juce::AudioBuffer<float>(2,128),juce::AudioBuffer<float>(2,128)};juce::MidiBuffer midi;int misses=0,cpuMisses=0,switches=0,switchMisses=0;double worst=0;float peak=0;
        for(int i=0;i<1100;++i){const bool change=i%16==0;if(change){for(auto& p:ps)if(!p->replaceModule(choices[(i/16)%6],10))return 4;if(i>=100)++switches;}
            for(auto& a:b)for(int j=0;j<128;++j){float x=.1f*std::sin(float(i*128+j)*.057595865f);a.setSample(0,j,x);a.setSample(1,j,.7f*x);}
            const double c0=threadCpuMs();auto t=Clock::now();for(int k=0;k<2;++k)ps[k]->processBlock(b[k],midi);double ms=std::chrono::duration<double,std::milli>(Clock::now()-t).count(),c1=threadCpuMs();if(i>=100){bool miss=ms>128000./sr;misses+=miss;switchMisses+=change&&miss;cpuMisses+=c0>=0&&c1-c0>128000./sr;worst=std::max(worst,ms);}
            for(auto& a:b)for(int ch=0;ch<2;++ch)for(int j=0;j<128;++j){const float x=a.getSample(ch,j);if(!std::isfinite(x))return 3;peak=std::max(peak,std::abs(x));}}
        printf("switch rate=%d instances=2 block=128 misses=%d/1000 cpu_misses=%d switch_misses=%d/%d worst_ms=%.4f peak=%.5f\n",sr,misses,cpuMisses,switchMisses,switches,worst,peak);fflush(stdout);for(auto& p:ps)p->releaseResources();
    }return 0;
}
// Exercise the real asynchronous file-analysis path and capture its actual menu.
static int keyUiTest(const char* input,const char* output){
    juce::ScopedJuceInitialiser_GUI gui;
    auto storage=std::make_unique<SkellierProcessor>();auto& p=*storage;
    if(!p.addModule(skl::Tune,0))return 1;
    SkellierEditor editor(p);skl::ui::RackStrip* rack=nullptr;skl::ui::RackUI* ui=nullptr;
    visit(editor,[&](juce::Component& c){if(auto* r=dynamic_cast<skl::ui::RackStrip*>(&c))rack=r;if(auto* u=dynamic_cast<skl::ui::RackUI*>(&c))ui=u;});if(!rack||!ui)return 1;
    auto& slot=*rack->slots[0];slot.rebuild();ui->refreshLiveState();ui->revealSlot(0);
    auto* root=p.apvts.getParameter(p.knobId(0,3));auto* scale=p.apvts.getParameter(p.knobId(0,4));root->setValueNotifyingHost(5.f/11.f);scale->setValueNotifyingHost(1.f);
    const auto file=juce::File(juce::String::fromUTF8(input));if(!slot.beginKeyAnalysis(file)||slot.beginKeyAnalysis(file))return 1;
    // No automatic tuning; wait for the actual suggestion menu in the editor.
    bool found=false;for(int i=0;i<300&&!found;++i){juce::Thread::sleep(10);slot.syncTransientState();visit(editor,[&](juce::Component& c){if(c.getName()=="menu"&&c.isVisible()&&c.getNumChildComponents()>=4)found=true;});}
    if(!found||std::abs(root->getValue()-5.f/11.f)>1.e-6f||scale->getValue()!=1.f)return 1;
    auto image=editor.createComponentSnapshot(editor.getLocalBounds(),true,1.f);auto dest=juce::File(juce::String::fromUTF8(output));dest.deleteFile();if(!skellcore::ui::headless::writePng(image,dest))return 1;
    juce::PopupMenu::dismissAllActiveMenus();
    if(!slot.beginKeyAnalysis(file))return 1;root->setValueNotifyingHost(9.f/11.f);
    for(int i=0;i<300;++i){juce::Thread::sleep(5);slot.syncTransientState();}
    bool stale=false;visit(editor,[&](juce::Component& c){if(c.getName()=="menu"&&c.isVisible())stale=true;});
    if(stale||std::abs(root->getValue()-9.f/11.f)>1.e-6f)return 1;
    // A replacement invalidates in-flight analysis; destruction must be safe.
    if(!slot.beginKeyAnalysis(file))return 1;p.removeSlot(0);slot.rebuild();slot.syncTransientState();
    std::puts("Real key analysis popup, no automatic tuning, duplicate rejection and stale result protection passed");return 0;
}
// Focused native screenshot path: same production editor, no unrelated QA scenes.
static int captureSkellay(const char* directory) {
    juce::ScopedJuceInitialiser_GUI gui;
    auto p=std::make_unique<SkellierProcessor>();p->prepareToPlay(48000,512);p->clearRack();
    if(!p->addModule(skl::Skellay,0)||!p->addModule(skl::EchoUnified,1)||!p->addModule(skl::NoiseGateUnified,2)||!p->addModule(skl::Trim,3))return 1;
    SkellierEditor editor(*p);
    skl::ui::RackUI* ui=nullptr;skl::ui::SlotComponent* slot=nullptr;
    visit(editor,[&](juce::Component& c){if(auto* r=dynamic_cast<skl::ui::RackUI*>(&c))ui=r;if(auto* s=dynamic_cast<skl::ui::SlotComponent*>(&c);s&&s->currentType()==skl::Skellay)slot=s;});
    if(!ui||!slot)return 2;
    auto output=juce::File::getCurrentWorkingDirectory().getChildFile(juce::String(directory));if(output.createDirectory().failed())return 3;
    struct Scene{const char* filename;float scale;int mode;bool edit;};
    for(const auto& scene:std::array<Scene,5>{{{"Skellay-Midnight-Delay2.png",1.f,0,false},{"Skellay-Midnight-Delay3.png",1.f,1,false},{"Skellay-Midnight-70.png",.7f,0,false},{"Skellay-Midnight-150.png",1.5f,1,false},{"Skellay-Midnight-Edit.png",1.f,1,true}}}){
        ui->onScale(scene.scale);ui->setEditMode(scene.edit);ui->revealSlot(0);
        auto* button=dynamic_cast<juce::Button*>(slot->findChildWithID("skellay.mode."+juce::String(scene.mode)));
        if(!button||!button->onClick)return 4;button->onClick();
        if(std::abs(p->apvts.getRawParameterValue(p->knobId(0,0))->load()-float(scene.mode))>1.e-5f)return 5;
        ui->clearNotice();ui->refreshLiveState();if(!slot->artworkLayoutIsValid()||!ui->slotIsFullyVisible(0))return 6;
        auto image=editor.createComponentSnapshot(editor.getLocalBounds(),true,1.f);
        if(!image.isValid()||!skellcore::ui::headless::writePng(image,output.getChildFile(scene.filename)))return 7;
        std::printf("Captured %s %dx%d\n",scene.filename,image.getWidth(),image.getHeight());
    }
    p->releaseResources();return 0;
}
// Narrow visual acceptance test for the actual shared control and lens styles.
static int captureHardwarePolish(const char* directory) {
    juce::ScopedJuceInitialiser_GUI gui;
    auto output=juce::File::getCurrentWorkingDirectory().getChildFile(juce::String(directory));
    if(output.createDirectory().failed()||output.getNumberOfChildFiles(juce::File::findFilesAndDirectories)!=0)return 1;
    struct Fixture {const char* name;std::array<int,4> types;};
    const Fixture fixtures[]={
        {"optical",{skl::Flanger,skl::Doubler,skl::Exciter,skl::Multiband}},
        {"hardware",{skl::Bell,skl::Resonance,skl::ProgramOpto,skl::Delay}},
        {"controls",{skl::Trim,skl::SkellMixHead,skl::SkellRubyQ,skl::SkellSSL}}
    };
    for(const auto& f:fixtures){
        auto p=std::make_unique<SkellierProcessor>();p->clearRack();
        for(int i=0;i<4;++i)if(!p->addModule(f.types[size_t(i)],i))return 2;
        p->prepareToPlay(48000.,512);p->editorScale.store(1.f);SkellierEditor editor(*p);
        skl::ui::RackUI* ui=nullptr;bool correct=true;
        visit(editor,[&](juce::Component& c){
            if(auto* u=dynamic_cast<skl::ui::RackUI*>(&c))ui=u;
            if(auto* slot=dynamic_cast<skl::ui::SlotComponent*>(&c);slot&&slot->currentType()!=skl::Empty)correct=slot->artworkLayoutIsValid()&&correct;

        });
        if(!ui||!correct)return 3;
        // Equal column centres and cell widths in Soother at both edit states.
        for(bool edit:{false,true})for(int width:{168,200,232}){
            const auto layout=skl::ui::originalLayout(skl::Resonance,width,edit);
            for(int k=2;k<6;++k)if(layout.cells[k].getCentreX()!=layout.cells[k%2].getCentreX()||layout.cells[k].getWidth()!=layout.cells[k%2].getWidth())return 3;
        }
        for(float scale:{.7f,1.f,1.25f}){
            ui->onScale(scale);ui->clearNotice();ui->refreshLiveState();
            auto image=editor.createComponentSnapshot(editor.getLocalBounds(),true,1.f);
            const auto name=juce::String(f.name)+"-"+juce::String(int(std::lround(scale*100)))+".png";
            if(!image.isValid()||!skellcore::ui::headless::writePng(image,output.getChildFile(name)))return 4;
        }
        if(juce::String(f.name)=="controls"){
            auto* param=p->apvts.getParameter("bypass");if(!param)return 5;param->setValueNotifyingHost(1.f);
            ui->onScale(1.f);ui->refreshLiveState();
            auto image=editor.createComponentSnapshot(editor.getLocalBounds(),true,1.f);
            if(!image.isValid()||!skellcore::ui::headless::writePng(image,output.getChildFile("controls-bypass.png")))return 6;
        }
        p->releaseResources();
    }
    std::puts("Hardware polish: 10 actual editor captures, geometry and Soother alignment passed");return 0;
}
int main(int argc, char** argv) {
    if (argc == 2 && juce::String(argv[1]) == "--lifecycle-test") return lifecycleRegression();
    if (argc == 2 && juce::String(argv[1]) == "--latency-audit") return latencyAudit();
    if(argc==3&&juce::String(argv[1])=="--hardware-polish-preview")return captureHardwarePolish(argv[2]);
    if(argc==3&&juce::String(argv[1])=="--skellay-preview")return captureSkellay(argv[2]);
    if(argc==3&&juce::String(argv[1])=="--preset-save-test")return managedPresetUiRegression(argv[2]);
    if(argc==4&&juce::String(argv[1])=="--key-ui-test")return keyUiTest(argv[2],argv[3]);
    if(argc==3&&juce::String(argv[1])=="--suggest-key"){
        const std::atomic<bool> cancelled{false};const auto r=skl::suggestKeyFromFile(juce::File(juce::String::fromUTF8(argv[2])),cancelled);
        std::printf("status=%d frames=%d margin=%.6f\n",int(r.status),r.frames,r.margin);for(auto c:r.candidates)std::printf("root=%d mode=%d score=%.6f\n",c.root,c.mode,c.score);return r.frames<4?2:0;
    }
    if(argc>=2&&juce::String(argv[1])=="--rt-audit")return rackaudit::run(argc,argv);
    if(argc==2&&juce::String(argv[1])=="--bench-switch")return benchmarkSwitch();
    if(argc==2&&juce::String(argv[1])=="--bench-multi")return benchmarkMulti();
    if(argc==2&&juce::String(argv[1])=="--bench-crypts")return benchmarkCrypts();
    if(argc==5&&juce::String(argv[1])=="--render-vocal")return renderHostVocal(argv[2],argv[3],juce::String(argv[4]).getIntValue());
    if(argc==5&&juce::String(argv[1])=="--render-rack-file")return renderHostVocal(argv[2],argv[3],-1,argv[4]);
    if(argc==2&&juce::String(argv[1])=="--performance-inventory")return performanceInventory();
    if(argc==8&&juce::String(argv[1])=="--multi-performance")return captureMultiPerformance(argv[2],argv[3],argv[4],argv[5],argv[6],argv[7]);
    if(argc==8&&juce::String(argv[1])=="--module-performance")return captureModulePerformance(argv[2],argv[3],argv[4],argv[5],argv[6],argv[7]);
    if(argc==4&&juce::String(argv[1])=="--performance-film")return captureInteractionFilm(argv[3],argv[2]);
    const auto args=rackcapture::parse(std::vector<std::string>(argv+1,argv+argc));
    if(!args.error.empty()){std::fprintf(stderr,"%s\n",args.error.c_str());return 2;}
    if(args.interactionFilm)return captureInteractionFilm(args.output.c_str());
    juce::ScopedJuceInitialiser_GUI gui;
    {
        juce::Image canvas(juce::Image::RGB,190,100,true,juce::SoftwareImageType());
        juce::Graphics g(canvas);g.fillAll(juce::Colours::black);
        g.setColour(juce::Colours::black.withAlpha(.12f));
        skl::ui::paintLampGlass(g,canvas.getBounds().toFloat());
        const auto lit=canvas.getPixelAt(95,56);
        if(lit.getRed()<190||lit.getGreen()<140||lit.getBlue()<80){std::fprintf(stderr,"Lamp lens raster is unexpectedly dim\n");return 1;}
    }
    {
        const auto& art=skl::ui::referenceTapeArtwork();
        if(!art.isValid()||art.getWidth()!=250||art.getHeight()!=142){std::fprintf(stderr,"Reference tape art decode failed\n");return 1;}
        juce::Image canvas(juce::Image::RGB,206,120,true,juce::SoftwareImageType());
        juce::Graphics g(canvas);g.fillAll(juce::Colours::black);g.setColour(juce::Colours::black.withAlpha(.1f));
        skl::ui::paintTapeDetail(g,canvas.getBounds().toFloat(),true);
        if(canvas.getPixelAt(30,40).getRed()<85){std::fprintf(stderr,"Reference tape art unexpectedly dim\n");return 1;}
    }
    if(!skl::ui::necromancerArtworkReady()||!skl::ui::litNecroCap().isValid()||skl::ui::litNecroCap().getWidth()!=256){std::fprintf(stderr,"Missing original Necromancer hero-dial artwork\n");return 1;}
    if(!skl::ui::demonReliefIsValid()){std::fprintf(stderr,"Demon relief atlas decode failed\n");return 1;}
    std::printf("Processor object footprint: %zu bytes\n",sizeof(SkellierProcessor));
    try { processorRegression(); }
    catch(const std::exception& e) { std::fprintf(stderr,"Processor regression: %s\n",e.what()); return 1; }
    auto processorStorage=std::make_unique<SkellierProcessor>();auto& processor=*processorStorage;
    processor.prepareToPlay(48000.0, 512);
    // Capture the actual new-instance editor before loading scene fixtures.
    using Clock=std::chrono::steady_clock;
    auto ms=[](Clock::time_point t){return std::chrono::duration<double,std::milli>(Clock::now()-t).count();};
    {skl::ui::LcdDisplay display;display.setText("idle");display.setNotice("added",100.);display.update(3599.);if(display.currentText()!="ADDED")return 1;display.update(3600.);if(display.currentText()!="IDLE")return 1;display.setNotice("first",4000.);display.setNotice("second",5000.);display.update(7500.);if(display.currentText()!="SECOND")return 1;display.update(8500.);if(display.currentText()!="IDLE")return 1;}
    // Recreate the real editor for the same processor, as a DAW does.
    {
        SkellierEditor first(processor);
        if(first.getWidth()!=1008||first.getHeight()!=674)return 1;
        visit(first,[&](juce::Component& c){if(auto* ui=dynamic_cast<skl::ui::RackUI*>(&c))ui->onScale(.9f);});
    }
    {
        SkellierEditor reopened(processor);
        if(reopened.getWidth()!=1134||reopened.getHeight()!=758)return 1;
    }
    processor.editorScale.store(.7f);
    const auto startEditor=Clock::now();
    SkellierEditor editor(processor);
    const auto editorMs=ms(startEditor);
    {
        const auto output=juce::File::getCurrentWorkingDirectory().getChildFile(juce::String(args.output));output.createDirectory();
        auto save=[&](const juce::String& name){auto image=editor.createComponentSnapshot(editor.getLocalBounds(),true,1.f);auto f=output.getChildFile(name);f.deleteFile();juce::FileOutputStream stream(f);juce::PNGImageFormat png;return image.isValid()&&stream.openedOk()&&png.writeImageToStream(image,stream);};
        juce::ComboBox* preset=nullptr;visit(editor,[&](juce::Component& c){if(auto* box=dynamic_cast<juce::ComboBox*>(&c))if(box->getProperties().contains("rackPresetMenu"))preset=box;});
        if(!preset||preset->getSelectedId()!=4||preset->getItemId(0)!=8||!save("fresh_empty.png"))return 1;
        visit(editor,[&](juce::Component& c){if(auto* ui=dynamic_cast<skl::ui::RackUI*>(&c))ui->onScale(1.f);});
        const int expectedOrder[]={8,9,10,11,12,13,14,15,16,17,18,19,20,21,4,1,2,5,6,3,7,1003,1001,1002};
        if(preset->getNumItems()!=24)return 1;
        for(int i=0;i<24;++i)if(preset->getItemId(i)!=expectedOrder[i])return 1;
        preset->showPopup();
        bool actualMenu=false;visit(editor,[&](juce::Component& c){if(c.getName()=="menu"&&c.isVisible()&&c.getNumChildComponents()>=10&&c.getWidth()>=376){const auto popup=editor.getLocalArea(&c,c.getLocalBounds());const auto selector=editor.getLocalArea(preset,preset->getLocalBounds());actualMenu=popup.getY()>=selector.getBottom()-2&&popup.getY()<=selector.getBottom()+20&&editor.getLocalBounds().contains(popup);}});
        if(!actualMenu||!save("main_preset_menu.png")){std::fprintf(stderr,"Actual preset popup missing\n");return 1;}
        preset->hidePopup();
        preset->setSelectedId(1,juce::sendNotificationSync);if(processor.matchingFactoryPreset()!=0)return 1;
        preset->setSelectedId(4,juce::sendNotificationSync);if(processor.matchingFactoryPreset()!=3)return 1;
        processor.undo();if(processor.matchingFactoryPreset()!=0)return 1;
        std::puts("Fresh empty rack, actual main preset popup, stable IDs and preset undo passed");
        {
            // Write a new managed preset after the editor already exists. Its
            // name must appear on the next popup and load through the actual combo callback.
            auto dir=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Skell Audio").getChildFile("Skelliere Rack").getChildFile("Rack Presets");
            if(dir.createDirectory().failed())return 1;
            struct Fixture{juce::File file;~Fixture(){file.deleteFile();}} fixture{dir.getNonexistentChildFile("Quick4 User Rack", ".skellrack",false)};
            processor.applyFactory(7);if(!processor.saveRackPreset(fixture.file))return 1;
            auto expected=processor.rackPresetSignature();processor.applyFactory(3);
            if(!waitForPresetIndex(processor))return 1;
            preset->showPopup();int userId=0;for(int i=0;i<preset->getNumItems();++i)if(preset->getItemText(i)==fixture.file.getFileNameWithoutExtension())userId=preset->getItemId(i);
            if(userId<2000||!save("main_preset_menu.png"))return 1;
            preset->hidePopup();preset->setSelectedId(userId,juce::sendNotificationSync);
            if(processor.rackPresetSignature()!=expected||preset->getText()!=fixture.file.getFileNameWithoutExtension())return 1;
            processor.apvts.getParameter(processor.knobId(2,0))->setValueNotifyingHost(.01f);
            visit(editor,[&](juce::Component& c){if(auto* ui=dynamic_cast<skl::ui::RackUI*>(&c))for(int i=0;i<9;++i)ui->refreshLiveState();});
            if(preset->getSelectedId()!=0)return 1;
            fixture.file.deleteFile();if(!waitForPresetIndex(processor))return 1;preset->showPopup();if(preset->getNumItems()!=24)return 1;preset->hidePopup();
            processor.applyFactory(0);
            std::puts("Managed rack preset discovery, actual selection, edited identity and removal passed");
        }
        // Exercise the actual library tile and slot callback paths. These are
        // deterministic component events, not a physical mouse gesture.
        processor.clearRack();skl::ui::RackStrip* rack=nullptr;skl::ui::ModuleTile* tile=nullptr;skl::ui::RackUI* rackUI=nullptr;
        visit(editor,[&](juce::Component& c){if(auto* r=dynamic_cast<skl::ui::RackStrip*>(&c))rack=r;if(auto* t=dynamic_cast<skl::ui::ModuleTile*>(&c))if(t->type==skl::NoiseGateUnified)tile=t;if(auto* ui=dynamic_cast<skl::ui::RackUI*>(&c))rackUI=ui;});
        if(!rack||!tile||!rackUI)return 1;
        // A fresh empty rack displays four crypts. The right rail expands the
        // visible rack without altering any host parameters or preset state.
        rackUI->refreshLiveState();for(auto& slot:rack->slots)slot->rebuild();rack->displayedCount=4;rack->resized();rackUI->refreshLiveState();
        auto* plus=dynamic_cast<juce::Button*>(rackUI->findChildWithID("rack.add.crypt"));
        if(!plus||!plus->isEnabled()||!plus->onClick||rack->geometry().used!=4)return 1;
        plus->onClick();if(rack->geometry().used!=5||!rackUI->slotIsFullyVisible(4)||processor.slotType(4)!=skl::Empty||!save("rack_empty_crypt_controls.png"))return 1;
        for(int n=6;n<=skl::kNumSlots;++n){if(!plus->isEnabled())return 1;plus->onClick();if(rack->geometry().used!=n||!rackUI->slotIsFullyVisible(n-1)||processor.slotType(n-1)!=skl::Empty)return 1;}
        if(plus->isEnabled())return 1;
        auto* minus=dynamic_cast<juce::Button*>(rackUI->findChildWithID("rack.remove.crypt"));if(!minus||!minus->isEnabled()||!minus->onClick)return 1;
        for(int n=skl::kNumSlots-1;n>=4;--n){minus->onClick();if(rack->geometry().used!=n)return 1;}
        if(minus->isEnabled()||!plus->isEnabled())return 1;
        plus->onClick();if(!processor.addModule(skl::Eq,4))return 1;rackUI->refreshLiveState();rack->slots[4]->onSelected(4);if(!minus->isEnabled())return 1;minus->onClick();if(rack->geometry().used!=4||processor.slotType(4)!=skl::Empty)return 1;processor.undo();for(auto& slot:rack->slots)slot->rebuild();rackUI->refreshLiveState();if(processor.slotType(4)!=skl::Eq)return 1;processor.clearRack();rack->displayedCount=4;rack->resized();rackUI->refreshLiveState();
        rack->displayedCount=5;rack->resized();rackUI->refreshLiveState();
        rackUI->revealSlot(0);

        juce::TextEditor* search=nullptr;juce::Component* emptyResults=nullptr;juce::TextButton* outputOptions=nullptr;
        visit(editor,[&](juce::Component& c){if(auto* text=dynamic_cast<juce::TextEditor*>(&c))if(text->getProperties().contains("skellSearch"))search=text;if(c.getComponentID()=="library.emptyResults")emptyResults=&c;if(c.getComponentID()=="rack.output.options")outputOptions=dynamic_cast<juce::TextButton*>(&c);});
        if(!search||!emptyResults||!outputOptions||outputOptions->isVisible())return 1;
        search->setText("zz-no-matching-effect-zz",false);search->onTextChange();if(!emptyResults->isVisible()||tile->isVisible()||!save("library_no_results.png"))return 1;
        search->clear();search->onTextChange();if(emptyResults->isVisible()||!tile->isVisible())return 1;
        { // Verify union search and additive category filtering in the real library.
            skl::ui::LibraryPanel* library=nullptr;skl::ui::ModuleTile* air=nullptr;skl::ui::ModuleTile* fet=nullptr;
            visit(editor,[&](juce::Component& c){if(auto* p=dynamic_cast<skl::ui::LibraryPanel*>(&c))library=p;if(auto* t=dynamic_cast<skl::ui::ModuleTile*>(&c)){if(t->type==skl::AirUnified)air=t;if(t->type==skl::FastComp)fet=t;}});
            if(!library||!air||!fet)return 1;
            search->setText("Air 76",false);search->onTextChange();if(!air->isVisible()||!fet->isVisible()||tile->isVisible())return 1;
            library->selectCategory(1,false);if(air->isVisible()||!fet->isVisible())return 1;
            library->selectCategory(2,true);if(!air->isVisible()||!fet->isVisible())return 1;
            library->selectCategory(1,true);if(!air->isVisible()||fet->isVisible())return 1;
            library->selectCategory(0,false);search->clear();search->onTextChange();if(!tile->isVisible())return 1;
            std::puts("Library multi-term search and additive category filters passed");
        }
        rackUI->setEditMode(true);if(!outputOptions->isVisible()||!outputOptions->onClick)return 1;
        auto checkLevelsMenu=[&](int children){outputOptions->onClick();bool found=false;visit(editor,[&](juce::Component& c){if(c.getName()=="menu"&&c.isVisible()&&c.getNumChildComponents()>=children&&editor.getLocalBounds().contains(editor.getLocalArea(&c,c.getLocalBounds())))found=true;});return found;};
        if(!checkLevelsMenu(4))return 1;juce::PopupMenu::dismissAllActiveMenus();
        processor.beginInputLearn();juce::AudioBuffer<float> learning(2,512);juce::MidiBuffer learningMidi;
        for(int b=0;b<300;++b){for(int i=0;i<512;++i){learning.setSample(0,i,.08f);learning.setSample(1,i,-.056f);}processor.processBlock(learning,learningMidi);}
        if(processor.inputLearnResult().tenths<0)return 1;
        rackUI->onScale(.7f);
        if(!checkLevelsMenu(6)||!save("output_options.png"))return 1;
        juce::PopupMenu::dismissAllActiveMenus();processor.cancelInputLearn();rackUI->onScale(1.f);rackUI->setEditMode(false);
        auto sync=[&]{for(auto& slot:rack->slots)slot->rebuild();rack->resized();for(int i=0;i<8;++i)rackUI->refreshLiveState();};
        processor.clearRack();processor.addModule(skl::NoiseGateUnified,0);processor.addModule(skl::SkellMixHead,1);processor.addModule(skl::SkellSSL,2);processor.addModule(skl::SkellDemon,3);sync();rackUI->revealSlot(0);
        for(int i=0;i<4;++i)if(!rack->slots[i]->exerciseSpriteBindings())return 1;
        rackUI->onScale(.7f);if(!save("switches_70.png"))return 1;
        rackUI->onScale(1.f);if(!save("switches_100.png"))return 1;
        juce::Viewport* libraryView=nullptr;visit(editor,[&](juce::Component& c){if(auto* vp=dynamic_cast<juce::Viewport*>(&c))if(vp->getViewedComponent()&&!dynamic_cast<skl::ui::RackStrip*>(vp->getViewedComponent())){for(int i=0;i<vp->getViewedComponent()->getNumChildComponents();++i)if(dynamic_cast<skl::ui::ModuleTile*>(vp->getViewedComponent()->getChildComponent(i)))libraryView=vp;}});
        if(!libraryView)return 1;const int scrollMax=std::max(0,libraryView->getViewedComponent()->getHeight()-libraryView->getHeight());
        for(int i=0;i<4;++i){libraryView->setViewPosition(0,scrollMax*i/3);if(!save("library_audit_"+juce::String(i+1)+".png"))return 1;}libraryView->setViewPosition(0,0);
        processor.clearRack();processor.addModule(skl::Eq,0);processor.addModule(skl::FlangNative,1);sync();rackUI->revealSlot(0);
        if(skl::importedAvailable(skl::FlangNative))for(int i=0;i<4;++i){auto* button=dynamic_cast<juce::Button*>(rack->slots[1]->findChildWithID("flang.mode."+juce::String(i)));if(!button||!button->isVisible()||!button->onClick)return 1;button->onClick();if(std::abs(processor.apvts.getRawParameterValue(processor.knobId(1,0))->load()-float(i)/3.f)>1e-5f)return 1;}
        auto& eq=*rack->slots[0];const auto graph=skl::ui::originalLayout(skl::Eq,eq.getWidth(),false).detail;
        auto beforeEq=eq.createComponentSnapshot(graph,true,2.f);
        processor.apvts.getParameter(processor.knobId(0,0))->setValueNotifyingHost(.6f);
        processor.apvts.getParameter(processor.knobId(0,1))->setValueNotifyingHost(.8f);
        processor.apvts.getParameter(processor.knobId(0,3))->setValueNotifyingHost(.25f);
        auto afterEq=eq.createComponentSnapshot(graph,true,2.f);
        eq.advanceArtworkMotion(.1f,true,true,.75f);auto stillEq=eq.createComponentSnapshot(graph,true,2.f);
        int changedEq=0,unstableEq=0;for(int y=0;y<beforeEq.getHeight();++y)for(int x=0;x<beforeEq.getWidth();++x){changedEq+=beforeEq.getPixelAt(x,y)!=afterEq.getPixelAt(x,y);unstableEq+=afterEq.getPixelAt(x,y)!=stillEq.getPixelAt(x,y);}
        if(changedEq<20||unstableEq){std::fprintf(stderr,"EQ response changed %d / idle delta %d\n",changedEq,unstableEq);return 1;}
        std::printf("Quad EQ graph: %d changed pixels, idle stable\n",changedEq);
        if(!save("quad_flang_controls.png"))return 1;
        rackUI->onScale(.63f);if(!save("quad_flang_63.png"))return 1;rackUI->onScale(1.f);
        search->setText("Demon",false);search->onTextChange();if(!save("library_demon.png"))return 1;search->clear();search->onTextChange();
        auto timing=[&](bool library){std::vector<double> times,frames;for(int i=0;i<12;++i){auto t=Clock::now();if(library)rackUI->setLibraryVisible(i%2!=0);else rackUI->setEditMode(i%2!=0);times.push_back(ms(t));t=Clock::now();auto frame=editor.createComponentSnapshot(editor.getLocalBounds(),true,1.f);if(!frame.isValid())return false;frames.push_back(ms(t));}std::sort(times.begin(),times.end());std::sort(frames.begin(),frames.end());std::printf("%s toggle p50 %.3f p95 %.3f ms; snapshot p50 %.3f p95 %.3f ms\n",library?"Library":"Edit",times[6],times[10],frames[6],frames[10]);return true;};
        if(!timing(false)||!timing(true))return 1;rackUI->setEditMode(false);
        rackUI->setEditMode(true);auto* theme=dynamic_cast<juce::TextButton*>(rackUI->findChildWithID("rack.theme"));if(!theme||!theme->isVisible()||!theme->onClick)return 1;theme->onClick();if(!save("theme_menu.png"))return 1;juce::PopupMenu::dismissAllActiveMenus();rackUI->setEditMode(false);
        processor.clearRack();sync();rackUI->revealSlot(1);
        auto& target=*rack->slots[1];juce::DragAndDropTarget::SourceDetails details("mod:"+juce::String(tile->type),tile,target.getLocalBounds().getCentre());
        // Test the actual coffin lid on the real empty component, independently
        // of any physical pointer motion in a headless runner.
        const auto closed=target.createComponentSnapshot(target.getLocalBounds());
        for(int i=0;i<8;++i)target.advanceEmptyLid(.035f,true,true);
        const auto opened=target.createComponentSnapshot(target.getLocalBounds());
        int lidPixels=0;for(int y=0;y<closed.getHeight();++y)for(int x=0;x<closed.getWidth();++x)lidPixels+=closed.getPixelAt(x,y)!=opened.getPixelAt(x,y);
        if(lidPixels<100||target.advanceEmptyLid(.035f,true,true)||processor.slotType(1)!=skl::Empty||!save("empty_coffin_open.png"))return 1;
        for(int i=0;i<8;++i)target.advanceEmptyLid(.035f,true,false);
        const auto reclosed=target.createComponentSnapshot(target.getLocalBounds());
        for(int y=0;y<closed.getHeight();++y)for(int x=0;x<closed.getWidth();++x)if(closed.getPixelAt(x,y)!=reclosed.getPixelAt(x,y))return 1;
        std::puts("Empty coffin lid: open, settled, exact close and unchanged rack state passed");
        target.showSlotMenu({-1,-1},true);bool slotMenu=false;visit(editor,[&](juce::Component& c){if(c.getName()=="menu"&&c.isVisible()&&c.getNumChildComponents()>=4)slotMenu=true;});if(!slotMenu||!save("empty_slot_menu.png"))return 1;juce::PopupMenu::dismissAllActiveMenus();
        const auto baseline=editor.createComponentSnapshot(editor.getLocalBounds(),true,1.f);
        if(!target.isInterestedInDragSource(details)||!tile->dragPreview().isValid())return 1;
        // Capture two distinct effect identities using actual library drag events.
        for(const auto& identity:std::array<std::pair<int,const char*>,2>{{{skl::SkellDemon,"Demon"},{skl::ClipUnified,"Emerald"}}}){
            search->setText(identity.second,false);search->onTextChange();
            skl::ui::ModuleTile* incoming=nullptr;visit(editor,[&](juce::Component& c){if(auto* t=dynamic_cast<skl::ui::ModuleTile*>(&c);t&&t->type==identity.first&&t->isVisible())incoming=t;});
            if(!incoming)return 1;juce::DragAndDropTarget::SourceDetails colored("mod:"+juce::String(identity.first),incoming,target.getLocalBounds().getCentre());
            if(!target.isInterestedInDragSource(colored))return 1;
            target.itemDragEnter(colored);if(!save(juce::String("drag_")+identity.second+".png"))return 1;target.itemDragExit(colored);
            if(processor.slotType(1)!=skl::Empty)return 1;
        }
        search->clear();search->onTextChange();
        target.itemDragEnter(details);if(!save("library_drop_target.png"))return 1;
        target.itemDragExit(details);const auto cancelled=editor.createComponentSnapshot(editor.getLocalBounds(),true,1.f);
        // Cancellation must remove every target-highlight pixel without mutating the rack.
        auto bounds=editor.getLocalArea(&target,target.getLocalBounds()).getIntersection(baseline.getBounds());
        for(int y=bounds.getY();y<bounds.getBottom();++y)for(int x=bounds.getX();x<bounds.getRight();++x)if(baseline.getPixelAt(x,y)!=cancelled.getPixelAt(x,y))return 1;
        if(processor.slotType(1)!=skl::Empty)return 1;
        auto preview=tile->dragPreview();auto previewFile=output.getChildFile("library_drag_preview.png");previewFile.deleteFile();if(!skellcore::ui::headless::writePng(preview,previewFile))return 1;
        target.itemDragEnter(details);target.itemDropped(details);sync();if(processor.slotType(0)!=skl::Empty||processor.slotType(1)!=tile->type||processor.slotType(2)!=skl::Empty||!save("library_drop_complete.png"))return 1;
        rackUI->onScale(.7f);target.showSlotMenu();bool balanceMenu=false;
        visit(editor,[&](juce::Component& c){if(c.getName()=="menu"&&c.isVisible()&&c.getNumChildComponents()>=7&&c.getNumChildComponents()<=10)balanceMenu=true;});
        if(!balanceMenu||!save("crypt_balance_menu.png"))return 1;
        juce::PopupMenu::dismissAllActiveMenus();rackUI->onScale(1.f);
        juce::DragAndDropTarget::SourceDetails replace("mod:"+juce::String(tile->type),tile,target.getLocalBounds().getCentre());
        if(!target.isInterestedInDragSource(replace))return 1;target.itemDropped(replace);sync();if(processor.slotType(1)!=tile->type||processor.slotType(2)!=skl::Empty)return 1;processor.undo();sync();
        processor.undo();sync();if(processor.slotType(1)!=skl::Empty)return 1;
        juce::DragAndDropTarget::SourceDetails wrong("mod:"+juce::String(skl::Exciter),tile,{});if(target.isInterestedInDragSource(wrong))return 1;
        processor.redo();sync();if(processor.slotType(1)!=tile->type)return 1;processor.undo();sync();
        std::puts("Library drag target, cancellation, exact empty-slot drop, occupied replacement, source identity and undo/redo passed");
        for(int s=0;s<skl::kNumSlots-1;++s)if(!processor.addModule(skl::Eq,s))return 1;sync();tile->activate();if(processor.slotType(skl::kNumSlots-1)!=tile->type||!rackUI->slotIsFullyVisible(skl::kNumSlots-1))return 1;
        tile->activate();for(int s=0;s<skl::kNumSlots-1;++s)if(processor.slotType(s)!=skl::Eq)return 1;
        std::puts("Library double-click insertion, full rack rejection, no-result search, internal context menus and notice timeout passed");
        // A drop on the actual four-pixel rail seam inserts rather than vanishes.
        processor.clearRack();processor.addModule(skl::Eq,0);processor.addModule(skl::Comp,1);sync();rackUI->revealSlot(0);rackUI->clearNotice();
        const auto seam=rack->slots[0]->getBounds().getRight()+1;
        juce::DragAndDropTarget::SourceDetails gap("mod:"+juce::String(tile->type),tile,{seam,100});
        if(!rack->isInterestedInDragSource(gap))return 1;
        const auto beforeSeam=rack->createComponentSnapshot(rack->getLocalBounds());
        rack->itemDragMove(gap);const auto litSeam=rack->createComponentSnapshot(rack->getLocalBounds());
        if(!beforeSeam.isValid()||!litSeam.isValid()||beforeSeam.getPixelAt(seam,100)==litSeam.getPixelAt(seam,100)||!save("rack_drag_insert_seam.png"))return 1;
        rack->itemDragExit(gap);const auto cancelledSeam=rack->createComponentSnapshot(rack->getLocalBounds());
        if(cancelledSeam.getPixelAt(seam,100)!=beforeSeam.getPixelAt(seam,100))return 1;
        rack->itemDragMove(gap);rack->itemDropped(gap);sync();
        if(processor.slotType(0)!=skl::Eq||processor.slotType(1)!=tile->type||processor.slotType(2)!=skl::Comp)return 1;
        processor.undo();sync();if(processor.slotType(1)!=skl::Comp||processor.slotType(2)!=skl::Empty)return 1;
        // Capture an occupied-slot swap, and reject stale or malformed sources.
        processor.clearRack();if(!processor.addModule(skl::Eq,0)||!processor.addModule(skl::Comp,1))return 1;sync();rackUI->revealSlot(0);rackUI->revealSlot(1);rackUI->clearNotice();
        auto& source=*rack->slots[0];auto& dest=*rack->slots[1];auto& vacant=*rack->slots[2];
        juce::DragAndDropTarget::SourceDetails move(source.rackDragDescription(),&source,dest.getLocalBounds().getCentre());
        if(!dest.acceptsDrop(move,false)||dest.acceptsDrop(move,true)||!vacant.acceptsDrop(move,true)||source.acceptsDrop(move,false))return 1;
        dest.itemDragEnter(move);if(!save("rack_drag_swap.png"))return 1;
        editor.dragOperationEnded(move);dest.itemDropped(move);sync();if(processor.slotType(0)!=skl::Comp||processor.slotType(1)!=skl::Eq)return 1;
        processor.undo();sync();if(dest.acceptsDrop(move,false))return 1;
        juce::DragAndDropTarget::SourceDetails stale(source.rackDragDescription(),&source,{});
        processor.removeSlot(0);if(!processor.addModule(skl::Eq,0))return 1;sync();if(vacant.acceptsDrop(stale,false))return 1;
        juce::DragAndDropTarget::SourceDetails malformed("mod:"+juce::String(tile->type)+"junk",tile,{});if(vacant.acceptsDrop(malformed,false))return 1;
        processor.clearRack();sync();if(!tile->keyPressed(juce::KeyPress(juce::KeyPress::returnKey))||processor.slotType(0)!=tile->type)return 1;
        // Search hiding must reject a stale tile drag, even if the type is valid.
        search->setText("zz-no-matching-effect-zz",false);search->onTextChange();if(vacant.acceptsDrop(details,false))return 1;search->clear();search->onTextChange();rackUI->setLibraryVisible(false);if(vacant.acceptsDrop(details,false))return 1;rackUI->setLibraryVisible(true);
        // Actual saved strips use unique fixture names and are removed even on failure.
        struct StripFixtures {SkellierProcessor& p;juce::StringArray names;~StripFixtures(){for(const auto& n:names)p.deleteStrip(n);}} fixtures{processor,{}};
        const auto fixturePrefix="QA-"+juce::Uuid().toString().substring(0,8)+"-";
        for(int i=0;i<8;++i){const auto name=fixturePrefix+juce::String(i+1).paddedLeft('0',2);if(!processor.saveStrip(name))return 1;fixtures.names.add(name);}
        rackUI->setEditMode(true);auto* toggle=dynamic_cast<juce::TextButton*>(rackUI->findChildWithID("rack.strips.toggle"));
        if(!toggle||!toggle->onClick)return 1;toggle->setToggleState(true,juce::dontSendNotification);toggle->onClick();
        juce::TextButton* more=nullptr;visit(editor,[&](juce::Component& c){if(c.getComponentID()=="rack.strips.more")more=dynamic_cast<juce::TextButton*>(&c);});
        if(!more||!more->isVisible()||!more->onClick)return 1;more->onClick();bool overflow=false;
        visit(editor,[&](juce::Component& c){if(c.getName()=="menu"&&c.isVisible()&&c.getNumChildComponents()>=10)overflow=true;});
        if(!overflow||!save("dream_strips_overflow.png"))return 1;juce::PopupMenu::dismissAllActiveMenus();
        auto* stripName=dynamic_cast<juce::TextEditor*>(rackUI->findChildWithID("rack.strips.name"));auto* saveStrip=dynamic_cast<juce::TextButton*>(rackUI->findChildWithID("rack.strips.save"));
        // Drawer controls are nested. Locate by component id if direct lookup misses.
        visit(editor,[&](juce::Component& c){if(c.getComponentID()=="rack.strips.name")stripName=dynamic_cast<juce::TextEditor*>(&c);if(c.getComponentID()=="rack.strips.save")saveStrip=dynamic_cast<juce::TextButton*>(&c);});
        if(!stripName||!saveStrip||!saveStrip->onClick)return 1;
        const auto fixtureFile=processor.stripsFolder().getChildFile(fixtures.names[0]+".xml");const auto saved=fixtureFile.loadFileAsString();
        processor.clearRack();stripName->setText(fixtures.names[0],false);saveStrip->onClick();bool confirm=false;
        visit(editor,[&](juce::Component& c){if(c.getName()=="menu"&&c.isVisible()&&c.getNumChildComponents()>=3)confirm=true;});
        if(!confirm||saved.isEmpty()||fixtureFile.loadFileAsString()!=saved||!save("dream_strip_replace.png"))return 1;
        juce::PopupMenu::dismissAllActiveMenus();rackUI->setEditMode(false);
        std::puts("Slot revision, malformed/hidden drag rejection, swap, Alt-copy target safety, keyboard add and Dream Strips overflow passed");
        processor.clearRack();if(!processor.addModule(skl::EchoUnified,1)||!processor.applyModulePreset(1,skl::EchoUnified,0))return 1;
        sync();rackUI->revealSlot(1);rackUI->clearNotice();auto& effect=*rack->slots[1];
        if(!effect.artworkLayoutIsValid())return 1;
        auto* timeParam=processor.apvts.getParameter(processor.knobId(1,0));auto* modeParam=processor.apvts.getParameter(processor.knobId(1,5));
        const float oldTime=timeParam->getValue(),oldMode=modeParam->getValue();
        skl::ui::KnobCell* timeCell=nullptr;visit(effect,[&](juce::Component& c){if(auto* k=dynamic_cast<skl::ui::KnobCell*>(&c);k&&k->slider.getTitle()=="Time / Sync")timeCell=k;});if(!timeCell)return 1;
        timeParam->setValueNotifyingHost(.4f);modeParam->setValueNotifyingHost(.75f);rackUI->refreshLiveState();
        float entered=0.f;if(timeCell->readout()!="1/8 D"||!timeCell->slider.typedParser("1/4 D",entered)||std::abs(entered-.8f)>1e-6f||timeCell->slider.typedParser("120 ms",entered)||!save("echo_sync_readout.png"))return 1;
        timeParam->setValueNotifyingHost(skl::toNorm(skl::info(skl::EchoUnified).knobs[0],320.f));modeParam->setValueNotifyingHost(.5f);rackUI->refreshLiveState();
        if(timeCell->readout()!="120 ms"||timeCell->slider.typedParser("320 ms",entered)||!timeCell->slider.typedParser("100 ms",entered)||!save("echo_slapback_readout.png"))return 1;
        timeParam->setValueNotifyingHost(oldTime);modeParam->setValueNotifyingHost(oldMode);rackUI->refreshLiveState();
        auto userEffectDir=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Skell Audio").getChildFile("Skelliere Rack").getChildFile("Effect Presets");
        if(userEffectDir.createDirectory().failed())return 1;
        struct EffectFixtures{juce::File a,b;~EffectFixtures(){a.deleteFile();b.deleteFile();}} effectFiles{userEffectDir.getNonexistentChildFile("Quick4 Echo", ".skelleffect",false),userEffectDir.getNonexistentChildFile("Quick4 Wrong Module", ".skelleffect",false)};
        if(!processor.saveEffectPreset(1,skl::EchoUnified,effectFiles.a)||!effectFiles.b.replaceWithText("<SKELL_EFFECT version=\"1\" type=\"1\"/>"))return 1;
        if(!waitForPresetIndex(processor))return 1;
        effect.showModulePresetMenu();bool effectMenu=false;
        visit(editor,[&](juce::Component& c){if(c.getName()=="menu"&&c.isVisible()&&c.getNumChildComponents()>=3&&c.getWidth()<290)effectMenu=true;});
        if(!effectMenu||!save("effect_preset_menu.png")){std::fprintf(stderr,"Compact effect preset popup missing\n");return 1;}
        juce::PopupMenu::dismissAllActiveMenus();
        std::puts("Compact effect preset popup and slim header layout passed");
        // Verify both real menus after resizing the host's editor transform.
        // No mockups: check the popup component exists and remains inside the editor.
        for(float scale:{.8f,1.25f}){
            if(!rackUI->onScale)return 1;rackUI->onScale(scale);
            preset->showPopup();bool menuFits=false;visit(editor,[&](juce::Component& c){if(c.getName()=="menu"&&c.isVisible())menuFits|=editor.getLocalBounds().contains(editor.getLocalArea(&c,c.getLocalBounds()));});
            if(!menuFits||!save(scale<1?"main_preset_menu_80.png":"main_preset_menu_125.png")){std::fprintf(stderr,"Scaled rack popup outside editor at %.2f\n",scale);return 1;}
            preset->hidePopup();effect.showModulePresetMenu();menuFits=false;visit(editor,[&](juce::Component& c){if(c.getName()=="menu"&&c.isVisible())menuFits|=editor.getLocalBounds().contains(editor.getLocalArea(&c,c.getLocalBounds()));});
            if(!menuFits||!save(scale<1?"effect_preset_menu_80.png":"effect_preset_menu_125.png")){std::fprintf(stderr,"Scaled effect popup outside editor at %.2f\n",scale);return 1;}
            juce::PopupMenu::dismissAllActiveMenus();
        }
        rackUI->onScale(1.f);std::puts("Main and compact effect popups fit at 80 and 125 percent");
        processor.clearRack();if(!processor.addModule(skl::LookaheadLimit,0)||!processor.addModule(skl::Limiter,1)||!processor.addModule(skl::Eq,2))return 1;
        sync();rackUI->revealSlot(0);rackUI->onScale(.7f);
        for(int i=0;i<3;++i)if(!rack->slots[i]->exerciseSpriteBindings()||!rack->slots[i]->artworkLayoutIsValid())return 1;
        if(!save("lookahead_70.png"))return 1;
        rackUI->onScale(1.f);
        processor.clearRack();if(!processor.addModule(skl::VocalComp,0)||!processor.addModule(skl::SkellRubyQ,1)||!processor.addModule(skl::ProgramOpto,2)||!processor.addModule(skl::FastComp,3))return 1;
        sync();rackUI->revealSlot(0);
        for(int i=0;i<4;++i)if(!rack->slots[i]->exerciseSpriteBindings()||!rack->slots[i]->artworkLayoutIsValid())return 1;
        auto& ruby=*rack->slots[1];const auto area=skl::ui::originalLayout(skl::SkellRubyQ,ruby.getWidth(),false).detail;
        const auto beforeRuby=ruby.createComponentSnapshot(area,true,2.f);
        processor.apvts.getParameter(processor.knobId(1,0))->setValueNotifyingHost(.25f);
        processor.apvts.getParameter(processor.knobId(1,2))->setValueNotifyingHost(.3f);
        processor.apvts.getParameter(processor.knobId(1,4))->setValueNotifyingHost(.75f);
        auto afterRuby=ruby.createComponentSnapshot(area,true,2.f);ruby.advanceArtworkMotion(.1f,true,true,.75f);
        auto stillRuby=ruby.createComponentSnapshot(area,true,2.f);int changedRuby=0,idleRuby=0;
        for(int y=0;y<beforeRuby.getHeight();++y)for(int x=0;x<beforeRuby.getWidth();++x){changedRuby+=beforeRuby.getPixelAt(x,y)!=afterRuby.getPixelAt(x,y);idleRuby+=afterRuby.getPixelAt(x,y)!=stillRuby.getPixelAt(x,y);}
        if(changedRuby<20||idleRuby)return 1;
        std::printf("RubyQ graph changed %d pixels, stable at idle\n",changedRuby);
        rackUI->onScale(.7f);if(!save("vocal_comp_rubyq_70.png"))return 1;rackUI->onScale(1.f);
        processor.clearRack();if(!processor.addModule(skl::UpwardComp,0)||!processor.addModule(skl::PhraseRider,1)||!processor.addModule(skl::DynamicEQ,2)||!processor.addModule(skl::Resonance,3))return 1;
        if(!processor.setExternalKey(2,skl::DynamicEQ,true)||!processor.setExternalKey(3,skl::Resonance,true))return 1;
        sync();rackUI->revealSlot(0);for(int i=0;i<4;++i)if(!rack->slots[i]->exerciseSpriteBindings()||!rack->slots[i]->artworkLayoutIsValid())return 1;
        rackUI->onScale(.7f);if(!save("detail_dynamics_70.png"))return 1;rackUI->onScale(1.f);
        processor.clearRack();const int twentyOne[]={skl::NoiseGateUnified,skl::Tune,skl::Eq,skl::FastComp,skl::ProgramOpto,skl::DeEsserUnified,skl::FlangNative,skl::EchoUnified,skl::RoomUnified,skl::Doubler,skl::StereoUnified,skl::LevelUnified,skl::SkellRubyQ,skl::SkellMixHead,skl::SkellSSL,skl::Exciter,skl::Resonance,skl::AirUnified,skl::DriveUnified,skl::Trim,skl::Limiter};
        static_assert(sizeof(twentyOne)/sizeof(twentyOne[0])==skl::kNumSlots);
        for(int i=0;i<skl::kNumSlots;++i)if(!processor.addModule(twentyOne[i],i))return 1;
        processor.apvts.getParameter(SkellierProcessor::onId(1))->setValueNotifyingHost(0);
        sync();rackUI->revealSlot(0);if(!save("rack_twentyone_first.png"))return 1;
        rackUI->revealSlot(skl::kNumSlots-1);if(!rackUI->slotIsFullyVisible(skl::kNumSlots-1)||!save("rack_twentyone_last.png"))return 1;
        auto* back=dynamic_cast<juce::TextButton*>(rackUI->findChildWithID("rack.page.prev"));auto* forward=dynamic_cast<juce::TextButton*>(rackUI->findChildWithID("rack.page.next"));
        auto* position=dynamic_cast<juce::Label*>(rackUI->findChildWithID("rack.position"));if(!back||!forward||!position||!back->isEnabled()||forward->isEnabled())return 1;
        auto lastPosition=position->getText();back->onClick();if(position->getText()==lastPosition||!forward->isEnabled())return 1;
        rackUI->revealSlot(0);if(back->isEnabled()||!forward->isEnabled())return 1;forward->onClick();if(!back->isEnabled())return 1;
        {auto& slot=*rack->slots[0];auto now=juce::Time::getCurrentTime();auto point=juce::Point<float>(20.f,80.f);
         juce::MouseEvent click(juce::Desktop::getInstance().getMainMouseSource(),point,juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier),0.f,0.f,0.f,0.f,0.f,&slot,&slot,now,point,now,1,false);
         processor.monitorCrypt(-1);slot.mouseDown(click);if(processor.monitoredCrypt()!=0)return 1;processor.monitorCrypt(-1);}
        std::puts("Occupied Crypt left-click monitor passed");
        auto* scroll=dynamic_cast<juce::ScrollBar*>(rackUI->findChildWithID("rack.horizontal.scroll"));if(!scroll)return 1;const auto geo=rack->geometry();scroll->setCurrentRange(double(geo.anchor(4)+23),double(geo.view),juce::sendNotificationSync);rackUI->snapRackScroll();if(std::abs(scroll->getCurrentRangeStart()-geo.anchor(4))>.5)return 1;
        rackUI->revealSlot(0);rackUI->onScale(.7f);if(!save("rack_navigation_70.png"))return 1;rackUI->onScale(1.f);rackUI->revealSlot(skl::kNumSlots-1);
        // Advanced header buttons intentionally hidden: owner approved faceplates.
        processor.clearRack();if(!processor.addModule(skl::Multiband,0)||!processor.addModule(skl::Doubler,1)||!processor.addModule(skl::Exciter,2)||!processor.addModule(skl::Resonance,3))return 1;
        sync();rackUI->revealSlot(0);rackUI->onScale(.7f);
        for(int i=0;i<4;++i){auto* button=rack->slots[i]->findChildWithID("crypt.engine."+juce::String(i));auto* setup=rack->slots[i]->findChildWithID("crypt.setup."+juce::String(i));if(!button||button->isVisible()||!setup||setup->isVisible()||!rack->slots[i]->artworkLayoutIsValid())return 1;}
        if(!save("rack_clean_faceplates_70.png"))return 1;
        rackUI->onScale(1.f);
        processor.clearRack();for(int i=0;i<skl::kNumSlots;++i)if(!processor.addModule(twentyOne[i],i))return 1;
        sync();rackUI->revealSlot(skl::kNumSlots-1);
        std::puts("Rack page buttons, position display, Setup and advanced entry points verified");
        std::puts("Full 21-crypt rack captured with last crypt visible");
        processor.monitorCrypt(skl::kNumSlots-1);
        juce::AudioBuffer<float> monitoredAudio(2,512);juce::MidiBuffer monitoredMidi;
        for(int i=0;i<25;++i){for(int j=0;j<512;++j){const float v=.07f*std::sin(float((i*512+j)*.057595865));monitoredAudio.setSample(0,j,v);monitoredAudio.setSample(1,j,-.8f*v);}processor.processBlock(monitoredAudio,monitoredMidi);}
        skl::CryptLevelProbe::Result levels;if(!processor.readCryptLevels(levels)||levels.slot!=skl::kNumSlots-1)return 1;
        rackUI->clearNotice();rackUI->refreshLiveState();rackUI->onScale(.7f);
        if(!save("crypt_signal_levels.png"))return 1;
        processor.monitorCrypt(skl::kNumSlots-1,true);
        for(int i=0;i<25;++i){for(int j=0;j<512;++j){const float v=.07f*std::sin(float((i*512+j)*.057595865));monitoredAudio.setSample(0,j,v);monitoredAudio.setSample(1,j,-.8f*v);}processor.processBlock(monitoredAudio,monitoredMidi);}
        if(!processor.readCryptLevels(levels)||!processor.monitoringDynamics())return 1;
        rackUI->clearNotice();rackUI->refreshLiveState();if(!save("crypt_signal_dynamics.png"))return 1;
        processor.monitorSpectrum(skl::kNumSlots-1);
        for(int i=0;i<42;++i){for(int j=0;j<512;++j){const float v=.07f*std::sin(float((i*512+j)*.057595865));monitoredAudio.setSample(0,j,v);monitoredAudio.setSample(1,j,-.8f*v);}processor.processBlock(monitoredAudio,monitoredMidi);}
        rackUI->clearNotice();rackUI->refreshLiveState();if(!save("crypt_spectrum_loudness.png"))return 1;
        processor.monitorCrypt(-1);rackUI->refreshLiveState();rackUI->onScale(1.f);


    }
    skellcore::ui::headless::Options options;
    options.project="Skelliere Rack / "+juce::String(skl::activeCatalogCount())+" Skell effects";
    options.scenes={{"catalog_1",1260,842,0,1},{"catalog_2",1260,842,1,1},{"catalog_3",1260,842,2,1},{"catalog_4",1260,842,3,1},{"catalog_5",1260,842,4,1},{"catalog_6",1260,842,5,1},{"catalog_7",1260,842,6,1},
      {"catalog_80",1008,674,0,1},{"catalog_125",1575,1053,3,1},{"catalog_150",1890,1263,4,1},{"catalog_min",1260,842,6,1},{"catalog_max",1260,842,6,1},{"catalog_silver",1260,842,0,2},{"catalog_empty",1260,842,7,1},{"approved_studio",1260,842,8,1},{"approved_studio_150",1890,1263,8,1},{"approved_bypass",1260,842,9,1},{"studio_graphite",1260,842,8,0},{"studio_midnight",1260,842,8,3},{"studio_80",1008,674,8,1},{"full_rack",1260,842,10,1},{"studio_edit",1260,842,8,1},{"library_hidden",1260,842,10,1},{"library_hidden_edit",1260,842,10,1},{"library_hidden_80",1008,674,10,1},{"library_hidden_150",1890,1263,10,1},{"library_restored",1260,842,8,1},{"rack_last_slots",1260,842,10,1},{"rack_last_hidden",1260,842,10,1},{"color_modules",1260,842,11,1},{"color_modules_edit",1260,842,11,1},{"color_modules_80",1008,674,11,1},{"color_modules_150",1890,1263,11,1},{"engine_modules",1260,842,12,1},{"engine_modules_edit",1260,842,12,1},{"engine_modules_80",1008,674,12,1},{"engine_modules_150",1890,1263,12,1},{"gate_modules",1260,842,13,1},{"gate_modules_edit",1260,842,13,1},{"gate_modules_80",1008,674,13,1},{"gate_modules_150",1890,1263,13,1}};
    options.mustDiffer={{"catalog_min","catalog_max"},{"catalog_1","catalog_silver"},{"approved_studio","approved_bypass"},{"studio_graphite","studio_midnight"},{"approved_studio","studio_edit"},{"full_rack","library_hidden"},{"library_hidden","library_hidden_edit"},{"full_rack","rack_last_slots"},{"library_hidden","rack_last_hidden"}};
    if(!args.full){
        options.scenes={{"approved_studio",1260,842,8,1},{"studio_edit",1260,842,8,1},{"library_hidden",1260,842,10,1},{"studio_midnight",1260,842,8,3}};
        options.mustDiffer={{"approved_studio","studio_edit"},{"approved_studio","studio_midnight"}};
    }
    if(args.engines){options.scenes={{"engine_modules",1260,842,12,1},{"engine_modules_edit",1260,842,12,1},{"engine_modules_80",1008,674,12,1},{"engine_modules_150",1890,1263,12,1}};options.mustDiffer={{"engine_modules","engine_modules_edit"}};}
    if(args.colors){options.scenes={{"color_modules",1260,842,11,1},{"color_modules_edit",1260,842,11,1},{"color_modules_80",1008,674,11,1},{"color_modules_150",1890,1263,11,1}};options.mustDiffer={{"color_modules","color_modules_edit"}};}
    if(args.gates){options.scenes={{"gate_modules",1260,842,13,1},{"gate_modules_edit",1260,842,13,1},{"gate_modules_80",1008,674,13,1},{"gate_modules_150",1890,1263,13,1}};options.mustDiffer={{"gate_modules","gate_modules_edit"}};}
    if(args.consolidated){options.scenes={{"new_dynamics",1260,842,14,1},{"new_color",1260,842,15,1},{"new_space",1260,842,16,1},{"new_utility",1260,842,17,1},{"new_dynamics_150",1890,1263,14,1},{"new_utility_edit",1260,842,17,1}};options.mustDiffer={{"new_utility","new_utility_edit"}};for(int i=0;i<(skl::activeCatalogCount()+3)/4;++i)options.scenes.push_back({"identity_"+juce::String(i+1),1260,842,18+i,1});options.scenes.push_back({"identity_80",1008,674,18,1});options.scenes.push_back({"tune_edit",1260,842,18,1});options.scenes.push_back({"tune_150",1890,1263,18,1});options.scenes.push_back({"mixhead_switches_150",1890,1263,12,1});options.scenes.push_back({"tune_flats",1260,842,18,1});options.scenes.push_back({"fet_black",1260,842,17,1});options.mustDiffer.push_back({"new_utility","fet_black"});options.scenes.push_back({"tune_slow",1260,842,18,1});options.scenes.push_back({"tune_fast",1260,842,18,1});options.mustDiffer.push_back({"tune_slow","tune_fast"});options.scenes.push_back({"skellay_delay2",1260,842,80,1});options.scenes.push_back({"skellay_delay3",1260,842,80,1});options.mustDiffer.push_back({"skellay_delay2","skellay_delay3"});options.scenes.push_back({"skellay_delay2_70",882,589,80,1});options.scenes.push_back({"skellay_delay3_150",1890,1263,80,1});options.scenes.push_back({"skellay_delay3_edit",1260,842,80,1});}
    if(args.full&&!args.consolidated){options.scenes.push_back({"new_dynamics",1260,842,14,1});options.scenes.push_back({"new_color",1260,842,15,1});options.scenes.push_back({"new_space",1260,842,16,1});options.scenes.push_back({"new_utility",1260,842,17,1});}
    if(!args.engines&&!args.colors&&!args.gates&&!args.consolidated){options.scenes.push_back({"guard_on",1260,842,8,1});}
    if(!args.engines&&!args.colors&&!args.gates&&!args.consolidated)options.scenes.push_back({"rack_70",882,589,8,1});
    int expectedWidth=1260,expectedHeight=842,expectedCount=4;bool bindings=true,libraryOK=true,expectedLibrary=true,navOK=true,expectedLast=false;
    options.configure=[&](const skellcore::ui::headless::Scene& scene){
        expectedWidth=scene.width;expectedHeight=scene.height;expectedCount=0;bindings=true;libraryOK=true;navOK=true;processor.clearRack();
        processor.apvts.getParameter("output_guard")->setValueNotifyingHost(scene.id=="guard_on"?1.f:0.f);
        expectedLast=scene.id=="rack_last_slots"||scene.id=="rack_last_hidden";
        expectedLibrary=!(scene.id=="library_hidden"||scene.id=="library_hidden_edit"||scene.id=="library_hidden_80"||scene.id=="library_hidden_150"||scene.id=="rack_last_hidden");
        const bool edit=scene.id=="studio_edit"||scene.id=="library_hidden_edit"||scene.id=="color_modules_edit"||scene.id=="engine_modules_edit"||scene.id=="gate_modules_edit"||scene.id=="new_utility_edit"||scene.id=="tune_edit"||scene.id=="skellay_delay3_edit";
        if(scene.theme<7)for(int i=0;i<4;++i){const int type=1+scene.theme*4+i;if(type<skl::kNumRackTypes){processor.addModule(type,i);++expectedCount;}}
        if(scene.theme==11){const int models[]={skl::SkellDope,skl::SkellMixHead,skl::SkellRubyQ};
            for(int k=0;k<3;++k)processor.addModule(models[k],k);expectedCount=3;}
        if(scene.theme==12){const int models[]={skl::SkellDemon,skl::SkellSSL,skl::SkellNoise,skl::SkellMixHead};for(int k=0;k<4;++k)processor.addModule(models[k],k);expectedCount=4;}
        if(scene.theme==13){const int models[]={skl::SmartGate,skl::SkellNoise,skl::SkellSSL,skl::FastComp};for(int k=0;k<4;++k)processor.addModule(models[k],k);expectedCount=4;}
        if(scene.theme==80){processor.addModule(skl::Skellay,0);processor.addModule(skl::EchoUnified,1);processor.addModule(skl::NoiseGateUnified,2);processor.addModule(skl::Trim,3);expectedCount=4;}
        if(scene.theme>=18&&scene.theme<80){int i=0;for(int t=1;t<skl::kNumRackTypes;++t)if(skl::catalogVisible(t)){if(i/4==scene.theme-18){processor.addModule(t,i%4);++expectedCount;}++i;}}
        if(scene.theme>=14&&scene.theme<=17){const int models[][4]={{skl::LevelUnified,skl::DynamicEQ,skl::Multiband,skl::Resonance},{skl::Exciter,skl::AirUnified,skl::DriveUnified,skl::ClipUnified},{skl::Doubler,skl::EchoUnified,skl::RoomUnified,skl::StereoUnified},{skl::NoiseGateUnified,skl::DeEsserUnified,skl::ProgramOpto,skl::FastComp}};for(int k=0;k<4;++k)processor.addModule(models[scene.theme-14][k],k);expectedCount=4;}
        if(scene.theme==8||scene.theme==9){
            const int models[]={skl::Comp,skl::Bell,skl::Delay,skl::Flanger};
            for(int k=0;k<4;++k)processor.addModule(models[k],k);
            expectedCount=4;
            if(scene.theme==9)processor.apvts.getParameter(SkellierProcessor::onId(0))->setValueNotifyingHost(0);
        }
        if(scene.theme==10){const int models[]={skl::Comp,skl::Bell,skl::Delay,skl::Flanger,skl::SkellAirFX,skl::SkellDeEsserFX,skl::Gate,skl::Trim};
            for(int k=0;k<skl::kNumSlots;++k)processor.addModule(models[k%8],k);expectedCount=skl::kNumSlots;}
        visit(editor,[&](juce::Component& c){
            if(auto* ui=dynamic_cast<skl::ui::RackUI*>(&c)){
                ui->setEditMode(edit);
                ui->setLibraryVisible(true);
                auto* toggle=dynamic_cast<juce::TextButton*>(ui->findChildWithID("rack.library.toggle"));
                if(toggle&&toggle->onClick){
                    toggle->onClick();libraryOK=!ui->isLibraryVisible()&&ui->libraryLayoutIsValid()&&libraryOK;
                    toggle->onClick();libraryOK=ui->isLibraryVisible()&&ui->libraryLayoutIsValid()&&libraryOK;
                    if(!expectedLibrary)toggle->onClick();
                }else libraryOK=false;
                if(ui->onScale)ui->onScale(float(scene.width)/1260.f);
            }
            if(auto* slot=dynamic_cast<skl::ui::SlotComponent*>(&c)){slot->rebuild();slot->setArtworkChoice(scene.mode);bindings=slot->exerciseSpriteBindings()&&bindings;}
            if(auto* vp=dynamic_cast<juce::Viewport*>(&c))if(dynamic_cast<skl::ui::RackStrip*>(vp->getViewedComponent()))vp->setViewPosition(0,0);
        });
        visit(editor,[&](juce::Component& c){if(auto* ui=dynamic_cast<skl::ui::RackUI*>(&c)){
            // Visit every slot, not only the ends. Each navigation step must preserve
            // the exact whole-module fit and keep its target fully visible.
            for(int i=0;i<skl::kNumSlots;++i){ui->revealSlot(i);navOK=ui->slotIsFullyVisible(i)&&ui->fittedRackIsValid()&&navOK;}
            for(int i=skl::kNumSlots-1;i>=0;--i){ui->revealSlot(i);navOK=ui->slotIsFullyVisible(i)&&ui->fittedRackIsValid()&&navOK;}
            auto* scroll=dynamic_cast<juce::ScrollBar*>(ui->findChildWithID("rack.horizontal.scroll"));
            if(!scroll||!scroll->isVisible())navOK=false;
            else{scroll->setCurrentRangeStart(scroll->getMaximumRangeLimit()-scroll->getCurrentRangeSize(),juce::sendNotificationSync);navOK=ui->slotIsFullyVisible(skl::kNumSlots-1)&&navOK;scroll->setCurrentRangeStart(0.0,juce::sendNotificationSync);navOK=ui->slotIsFullyVisible(0)&&navOK;}
            if(expectedLast)ui->revealSlot(skl::kNumSlots-1);
        }});
        // Check the current models in both layouts, then restore requested screenshot mode.
        visit(editor,[&](juce::Component& c){if(auto* slot=dynamic_cast<skl::ui::SlotComponent*>(&c)){slot->setEditMode(true);bindings=slot->artworkLayoutIsValid()&&bindings;slot->setEditMode(false);bindings=slot->artworkLayoutIsValid()&&bindings;slot->setEditMode(edit);}});
        // Exercise the alternate Dope face and the same live parameter binding.
        if(scene.id=="color_modules_150")processor.apvts.getParameter(SkellierProcessor::knobId(0,0))->setValueNotifyingHost(1.f);
        // Show both physical tape detents in the actual scaled editor.
        if(scene.id=="engine_modules_150"||scene.id=="color_modules_150"){
            const int tapeSlot=scene.theme==12?3:1;
            processor.apvts.getParameter(SkellierProcessor::knobId(tapeSlot,4))->setValueNotifyingHost(0.f);
            processor.apvts.getParameter(SkellierProcessor::knobId(tapeSlot,5))->setValueNotifyingHost(1.f);
        }
        if(scene.theme==80){visit(editor,[&](juce::Component& c){if(auto* slot=dynamic_cast<skl::ui::SlotComponent*>(&c);slot&&slot->currentType()==skl::Skellay){const int mode=scene.id.startsWith("skellay_delay3")?1:0;auto* b=dynamic_cast<juce::Button*>(slot->findChildWithID("skellay.mode."+juce::String(mode)));if(!b||!b->onClick||!b->isVisible())bindings=false;else{b->onClick();bindings=bindings&&std::abs(processor.apvts.getRawParameterValue(processor.knobId(0,0))->load()-float(mode))<1.e-5f;}}});}
        processor.tuneFlats.store(scene.id=="tune_flats");
        if(scene.id=="fet_black")processor.apvts.getParameter(SkellierProcessor::knobId(3,5))->setValueNotifyingHost(1.f);
        const auto tuneSlot=[&](){for(int i=0;i<skl::kNumSlots;++i)if(processor.slotType(i)==skl::Tune)return i;return -1;}();
        if(scene.id=="tune_flats"&&tuneSlot>=0)processor.apvts.getParameter(SkellierProcessor::knobId(tuneSlot,5))->setValueNotifyingHost(.73f);
        if(scene.id=="tune_flats"&&tuneSlot>=0)processor.apvts.getParameter(SkellierProcessor::knobId(tuneSlot,3))->setValueNotifyingHost(1.f/11.f);
        if((scene.id=="tune_slow"||scene.id=="tune_fast")&&tuneSlot>=0)processor.apvts.getParameter(SkellierProcessor::knobId(tuneSlot,0))->setValueNotifyingHost(scene.id=="tune_fast"?1.f:0.f);
        if(scene.id=="mixhead_switches_150"){processor.apvts.getParameter(SkellierProcessor::knobId(3,4))->setValueNotifyingHost(0);processor.apvts.getParameter(SkellierProcessor::knobId(3,5))->setValueNotifyingHost(1);}
        if(scene.id=="catalog_min"||scene.id=="catalog_max")for(int s=0;s<expectedCount;++s)
            for(int k=0;k<skl::info(processor.slotType(s)).numKnobs;++k)
                processor.apvts.getParameter(SkellierProcessor::knobId(s,k))->setValueNotifyingHost(scene.id=="catalog_max"?1.f:0.f);
        juce::AudioBuffer<float> signal(2,512);juce::MidiBuffer midi;
        const bool liveSpectrum=[&]{for(int i=0;i<skl::kNumSlots;++i)if(processor.slotType(i)==skl::DeEsserUnified)return true;return false;}();
        const bool liveStereo=[&]{for(int i=0;i<skl::kNumSlots;++i)if(processor.slotType(i)==skl::StereoUnified)return true;return false;}();
        for(int b=0;b<64;++b){for(int c=0;c<2;++c)for(int n=0;n<512;++n){const float t=float(b*512+n);float v=.65f*std::sin(t*.057595865f);if(liveSpectrum)v=.28f*std::sin(t*.057595865f)+.14f*(.55f+.45f*std::sin(t*.0005f))*std::sin(t*.85f)+.07f*std::sin(t*1.17f);if(liveStereo)v=.36f*std::sin(t*.057595865f)+.24f*std::sin(t*.093f+c*1.3f);signal.setSample(c,n,v);}processor.processBlock(signal,midi);
            if(liveSpectrum&&b%4==3)visit(editor,[&](juce::Component& c){if(auto* ui=dynamic_cast<skl::ui::RackUI*>(&c))ui->refreshLiveState();});
        }
        // Use the production timer update so I/O and GR are measured rather than painted as fake data.
        visit(editor,[&](juce::Component& c){if(auto* ui=dynamic_cast<skl::ui::RackUI*>(&c)){ui->clearNotice();ui->refreshLiveState();}});
    };
    options.inspect=[&]{
        juce::StringArray errors;if(!bindings)errors.add("Live parameter binding failed");
        if(!libraryOK)errors.add("Library toggle round-trip failed");
        if(!navOK)errors.add("Rack navigation round-trip failed");
        visit(editor,[&](juce::Component& c){if(auto* ui=dynamic_cast<skl::ui::RackUI*>(&c))if(!ui->slotIsFullyVisible(expectedLast?skl::kNumSlots-1:0))errors.add("Rack navigation scene wrong");});
        visit(editor,[&](juce::Component& c){if(auto* ui=dynamic_cast<skl::ui::RackUI*>(&c))if(ui->isLibraryVisible()!=expectedLibrary||!ui->libraryLayoutIsValid())errors.add("Library layout mismatch");});
        if(editor.getWidth()!=expectedWidth||editor.getHeight()!=expectedHeight)errors.add("Editor scaling mismatch");
        int count=0;visit(editor,[&](juce::Component& c){if(auto* slot=dynamic_cast<skl::ui::SlotComponent*>(&c)){if(slot->currentType()!=skl::Empty)++count;if(!slot->artworkLayoutIsValid())errors.add("Original faceplate layout invalid");}});
        if(count!=expectedCount)errors.add("Unexpected slot count");return errors;
    };
    const auto output=juce::File::getCurrentWorkingDirectory().getChildFile(juce::String(args.output));
#if SKELLIERE_NATIVE_IMPORTS
    if(args.consolidated){
        processor.clearRack();processor.addModule(skl::DelayNative,0);processor.addModule(skl::GlitchNative,1);
        auto captureNative=[&](int type,int slot,const char* filename){
            skl::ui::NativePanel panel(processor,slot,type);
            if(type==skl::DelayNative){auto* choice=dynamic_cast<juce::ComboBox*>(panel.findChildWithID("native.control.0"));if(!choice)return false;choice->setSelectedId(3,juce::sendNotificationSync);processor.serviceNative();
                juce::AudioBuffer<float> b(2,512);juce::MidiBuffer midi;for(int i=0;i<12;++i){b.clear();processor.processBlock(b,midi);processor.serviceNative();}if(processor.nativeDelayModel(slot)!=2)return false;}
            else {auto* step=dynamic_cast<juce::TextButton*>(panel.findChildWithID("native.step.7"));auto* probability=dynamic_cast<juce::Slider*>(panel.findChildWithID("native.probability"));if(!step||!step->onClick||!probability)return false;step->onClick();probability->setValue(65,juce::sendNotificationSync);if(std::abs(processor.apvts.getRawParameterValue(SkellierProcessor::nativeId(slot,skl::nGlitchProbability+7))->load()-.65f)>1e-6f)return false;}
            // Capture the actual component attached to the real processor.
            auto img=panel.createComponentSnapshot(panel.getLocalBounds(),true,1.5f);return skellcore::ui::headless::writePng(img,output.getChildFile(filename));};
        if(output.createDirectory().failed()||!captureNative(skl::DelayNative,0,"native-delay.png")||!captureNative(skl::GlitchNative,1,"native-glitch.png")){std::fprintf(stderr,"Native panel binding or capture failed\n");return 1;}
        processor.editNativeControl(0,skl::DelayNative,skl::nDelayBanks,3.f/7.f);
        processor.editNativeControl(1,skl::GlitchNative,skl::nGlitchCount,1.f);
        processor.editNativeControl(1,skl::GlitchNative,skl::nGlitchState+6,1.f);
        processor.serviceNative();juce::AudioBuffer<float> live(2,512);juce::MidiBuffer midi;
        for(int i=0;i<12;++i){live.clear();processor.processBlock(live,midi);processor.serviceNative();}
        if(processor.nativeDelayModel(0)!=2)return 1;
        visit(editor,[&](juce::Component& c){if(auto* slot=dynamic_cast<skl::ui::SlotComponent*>(&c)){slot->rebuild();slot->syncPowerVisual();}if(auto* ui=dynamic_cast<skl::ui::RackUI*>(&c))ui->refreshLiveState();});
        if(!skellcore::ui::headless::writePng(editor.createComponentSnapshot(editor.getLocalBounds(),true,1.f),output.getChildFile("native-live-faceplates.png")))return 1;
        std::puts("Native Delay and Glitch control bindings/captures passed");
    }
#endif
    options.configure({"approved_studio",1260,842,8,1});
    skl::ui::SlotComponent* tape=nullptr;
    visit(editor,[&](juce::Component& c){if(auto* slot=dynamic_cast<skl::ui::SlotComponent*>(&c))if(slot->currentType()==skl::Delay)tape=slot;});
    if(!tape)return 1;
    const auto detail=skl::ui::originalLayout(skl::Delay,tape->getWidth(),false).detail;
    const auto motionOutput=output.getChildFile("motion");motionOutput.createDirectory();
    auto snap=[&](int frame){auto im=tape->createComponentSnapshot(detail,true,2.f);auto file=motionOutput.getChildFile("tape-motion-"+juce::String(frame)+".png");file.deleteFile();juce::FileOutputStream stream(file);juce::PNGImageFormat png;if(!stream.openedOk()||!png.writeImageToStream(im,stream))return juce::Image{};return im;};
    auto first=snap(0);if(!first.isValid())return 1;
    for(int i=1;i<=24;++i){tape->advanceArtworkMotion(.05f,true,true);if(!snap(i).isValid())return 1;}
    auto before=snap(25);tape->advanceArtworkMotion(.1f,true,false);auto paused=snap(26);
    tape->advanceArtworkMotion(.1f,false,true);auto hidden=snap(27);
    int changed=0,unstable=0;
    for(int y=0;y<before.getHeight();++y)for(int x=0;x<before.getWidth();++x){
        const auto b=before.getPixelAt(x,y);if(b!=first.getPixelAt(x,y))++changed;
        if(b!=paused.getPixelAt(x,y)||b!=hidden.getPixelAt(x,y))++unstable;
    }
    if(changed<1000||unstable!=0||first.getPixelAt(3,3)!=before.getPixelAt(3,3)){std::fprintf(stderr,"Tape motion regression: %d changed, %d unstable\n",changed,unstable);return 1;}
    std::printf("Tape motion: %d changed pixels, pause and offscreen freeze passed\n",changed);
    // Real native frames from every animated module; exact pause equality.
    const int animated[]={skl::Air,skl::SkellAirFX,skl::Chorus,skl::Reverb,skl::Sat,skl::SoftClip,skl::Tremolo,skl::Phaser,skl::Stereo,skl::Transient,skl::Slap,skl::DeEss,skl::SkellDeEsserFX,skl::SkellDemon,skl::Tune,skl::Doubler,skl::Exciter,skl::Flanger,skl::ClipUnified,skl::RoomUnified,skl::DriveUnified};
    for(int type:animated){
        processor.clearRack();processor.addModule(type,0);
        skl::ui::SlotComponent* target=nullptr;
        visit(editor,[&](juce::Component& c){if(auto* slot=dynamic_cast<skl::ui::SlotComponent*>(&c)){slot->rebuild();slot->setArtworkChoice(1);if(slot->currentType()==type)target=slot;}});
        if(!target)return 1;
        const auto area=target->artworkMotionBounds();if(area.isEmpty())return 1;
        auto capture=[&](int i){auto im=target->createComponentSnapshot(area,true,2.f,juce::SoftwareImageType());auto f=motionOutput.getChildFile("module-"+juce::String(type)+"-"+juce::String(i)+".png");f.deleteFile();juce::FileOutputStream stream(f);juce::PNGImageFormat png;if(!im.isValid()||!stream.openedOk()||!png.writeImageToStream(im,stream))return juce::Image{};return im;};
        auto a=capture(0);if(!a.isValid())return 1;
        const int frames=args.full?47:12;
        for(int i=1;i<=frames;++i){target->advanceArtworkMotion(.1f,true,true,.75f);if((args.full||i==frames)&&!capture(i).isValid())return 1;}
        auto b=target->createComponentSnapshot(area,true,2.f,juce::SoftwareImageType());
        target->advanceArtworkMotion(.1f,false,true,0.f);target->advanceArtworkMotion(.1f,true,false,0.f);
        auto c=target->createComponentSnapshot(area,true,2.f,juce::SoftwareImageType());
        int delta=0,unstable=0;
        for(int y=0;y<a.getHeight();++y)for(int x=0;x<a.getWidth();++x){delta+=a.getPixelAt(x,y)!=b.getPixelAt(x,y);unstable+=b.getPixelAt(x,y)!=c.getPixelAt(x,y);}
        if(delta<20||unstable){std::fprintf(stderr,"Artwork motion %d failed: %d changed, %d unstable\n",type,delta,unstable);return 1;}
        std::printf("Artwork motion %d: %d changed, pause passed\n",type,delta);
    }
    const auto result = skellcore::ui::headless::render(editor, output, options);
    if(!args.engines&&!args.colors&&!args.gates&&!args.consolidated){
        const auto off=juce::ImageFileFormat::loadFrom(output.getChildFile("approved_studio.png"));const auto on=juce::ImageFileFormat::loadFrom(output.getChildFile("guard_on.png"));
        if(!off.isValid()||!on.isValid())return 1;
        // The guard must no longer decorate the output label. Check the exact
        // label pixels with identical simulated meter levels, independent of audio.
        skl::ui::LevelMeter meter;meter.setSize(187,39);meter.setLevels(-18.f,-12.f,false);
        const auto neutral=meter.createComponentSnapshot(meter.getLocalBounds());
        meter.setLevels(-18.f,-12.f,true);
        const auto guarded=meter.createComponentSnapshot(meter.getLocalBounds());
        if(!neutral.isValid()||!guarded.isValid())return 1;
        for(int y=0;y<neutral.getHeight();++y)for(int x=0;x<neutral.getWidth();++x)
            if(neutral.getPixelAt(x,y)!=guarded.getPixelAt(x,y)){std::fprintf(stderr,"Guard changed neutral meter appearance\n");return 1;}
    }
    for (const auto& error : result.errors) std::fprintf(stderr, "%s\n", error.toRawUTF8());
    std::printf("Captured %d real Skelliere Rack editor screenshots\n", result.captured);
    if(args.consolidated){
        processor.clearRack();processor.addModule(skl::Multiband,0);processor.addModule(skl::Doubler,1);processor.addModule(skl::Resonance,2);processor.addModule(skl::Exciter,3);
        auto set=[&](int slot,int param,float value){processor.apvts.getParameter(SkellierProcessor::advancedId(slot,param))->setValueNotifyingHost(value);};
        set(0,skl::advMode,1);set(0,skl::bandControl(0,0),.14f);set(0,skl::bandControl(2,0),.23f);set(0,skl::bandControl(6,6),1);set(0,skl::bandControl(6,0),.15f);set(1,skl::advMode,1);set(2,skl::advMode,1);set(3,skl::advMode,1);
        juce::AudioBuffer<float> b(2,512);juce::MidiBuffer midi;for(int block=0;block<200;++block){for(int c=0;c<2;++c)for(int i=0;i<512;++i){const double n=block*512+i;b.setSample(c,i,.28f*std::sin(2*skl::kPi*55*n/48000)+.16f*std::sin(2*skl::kPi*2500*n/48000)+.16f*std::sin(2*skl::kPi*6200*n/48000));}processor.processBlock(b,midi);}
        const int advancedTypes[]={skl::Multiband,skl::Doubler,skl::Resonance,skl::Exciter};const char* advancedNames[]={"advanced-multiband.png","advanced-doubler.png","advanced-resonance.png","advanced-exciter.png"};for(int j=0;j<4;++j){skl::ui::AdvancedPanel panel(processor,j,advancedTypes[j]);if(!panel.exerciseBindings()){std::fprintf(stderr,"Advanced parameter binding failed\n");return 1;}if(!j)panel.select(6);panel.advanceLiveMeter();auto img=panel.createComponentSnapshot(panel.getLocalBounds(),true,1.5f);auto f=output.getChildFile(advancedNames[j]);f.deleteFile();juce::FileOutputStream stream(f);juce::PNGImageFormat png;if(!img.isValid()||!stream.openedOk()||!png.writeImageToStream(img,stream))return 1;}
        std::puts("Advanced panel real APVTS bindings and four native captures passed");
    }
    if(!args.full){
        if(!result.passed()||result.captured!=int(options.scenes.size()))return 1;
        // CPU-backed sheet and source bitmaps avoid asynchronous native
        // graphics readback on headless Windows runners. Destroy the drawing
        // context before reading pixels or encoding the PNG.
        juce::Image sheet(juce::Image::RGB,1260,435*int((options.scenes.size()+1)/2),true,juce::SoftwareImageType());
        {
            juce::Graphics g(sheet);
            int i=0;for(const auto& scene:options.scenes){
                const auto im=juce::ImageFileFormat::loadFrom(output.getChildFile(juce::String(scene.id)+".png"));
                if(!im.isValid())return 1;
                const auto source=juce::SoftwareImageType().convert(im);
                g.drawImage(source,juce::Rectangle<float>(float((i%2)*630),float((i/2)*435),630.f,435.f));++i;
            }
        }
        for(int i=0;i<int(options.scenes.size());++i){
            int lit=0;
            for(int y=8;y<435;y+=16)for(int x=8;x<630;x+=16){
                const auto px=sheet.getPixelAt((i%2)*630+x,(i/2)*435+y);
                if(px.getRed()>16||px.getGreen()>16||px.getBlue()>16)++lit;
            }
            if(lit<20){std::fprintf(stderr,"Blank contact sheet tile %d\n",i);return 1;}
        }
        auto file=output.getChildFile("contact-sheet.png");file.deleteFile();juce::FileOutputStream stream(file);juce::PNGImageFormat png;
        if(!stream.openedOk()||!png.writeImageToStream(sheet,stream))return 1;
        // Measure a separately prepared instance's real editor and processor
        // teardown. Host-specific VST3 wrapper removal remains a DAW test.
        {auto probe=std::make_unique<SkellierProcessor>();probe->prepareToPlay(48000.,512);probe->applyFactory(7);
         auto probeEditor=std::make_unique<SkellierEditor>(*probe);auto frame=probeEditor->createComponentSnapshot(probeEditor->getLocalBounds(),true,1.f);if(!frame.isValid())return 1;
         auto t=Clock::now();probeEditor.reset();const double closeMs=ms(t);
         t=Clock::now();probe->releaseResources();const double releaseMs=ms(t);
         t=Clock::now();probe.reset();std::printf("Lifecycle close %.3f ms, release %.3f ms, processor destruction %.3f ms\n",closeMs,releaseMs,ms(t));}
        processor.releaseResources();return 0;
    }
    // Same exact production editor and processor, a warmed 21-module rack.
    processor.clearRack();
    const int types[]={skl::Eq,skl::Gate,skl::Transient,skl::Bell,skl::SoftClip,skl::Phaser,skl::Flanger,skl::Slap,skl::DeEsserUnified,skl::FlangNative,skl::RoomUnified,skl::Limiter};
    for(int i=0;i<skl::kNumSlots;++i)processor.addModule(types[i%(sizeof(types)/sizeof(types[0]))],i);
    const auto setupStart=Clock::now();
    visit(editor,[&](juce::Component& c){
        if(auto* ui=dynamic_cast<skl::ui::RackUI*>(&c))if(ui->onScale)ui->onScale(1.0f);
        if(auto* slot=dynamic_cast<skl::ui::SlotComponent*>(&c)){slot->rebuild();slot->setArtworkChoice(1);}
    });
    const auto setupMs=ms(setupStart);
    std::vector<double> paint,audio;
    juce::AudioBuffer<float> signal(2,512);juce::MidiBuffer midi;
    for(int i=0;i<32;++i) {
        const auto t=Clock::now();
        const auto image=editor.createComponentSnapshot(editor.getLocalBounds(),true,1.0f);
        if(!image.isValid())return 1;
        if(i>1)paint.push_back(ms(t));
    }
    for(int i=0;i<256;++i) {
        for(int c=0;c<2;++c)for(int n=0;n<512;++n)signal.setSample(c,n,.2f*std::sin(float((i*512+n)*.057595865)));
        const auto t=Clock::now();processor.processBlock(signal,midi);
        if(i>=16)audio.push_back(ms(t));
    }
    auto percentile=[](std::vector<double> v,double q){std::sort(v.begin(),v.end());return v[static_cast<size_t>(q*(v.size()-1))];};
    std::ofstream perf(output.getChildFile("performance.csv").getFullPathName().toStdString());
    perf<<"metric,value,unit\n";
    perf<<"editor_initial_construct,"<<editorMs<<",ms\n";
    perf<<"warm_21_module_setup,"<<setupMs<<",ms\n";
    perf<<"snapshot_p50,"<<percentile(paint,.5)<<",ms\n";
    perf<<"snapshot_p95,"<<percentile(paint,.95)<<",ms\n";
    perf<<"processblock_p50,"<<percentile(audio,.5)<<",ms\n";
    perf<<"processblock_p95,"<<percentile(audio,.95)<<",ms\n";
    perf<<"processblock_budget_percent_p95,"<<percentile(audio,.95)*48000/512/10<<",percent\n";
    perf<<"original_catalog,"<<skl::activeCatalogCount()<<",count\n";
    perf<<"sample_rate,48000,Hz\nblock_size,512,samples\nmodule_count,"<<skl::kNumSlots<<",count\n";
    perf<<"cpu_count,"<<juce::SystemStats::getNumCpus()<<",count\n";
    perf<<"cpu_model,\""<<juce::SystemStats::getCpuModel().toStdString()<<"\",text\n";
#if JUCE_WINDOWS
    PROCESS_MEMORY_COUNTERS_EX mem{};
    if(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),sizeof(mem))) {
        perf<<"process_working_set,"<<mem.WorkingSetSize<<",bytes\n";
        perf<<"process_private_bytes,"<<mem.PrivateUsage<<",bytes\n";
    }
#endif
#if JUCE_LINUX
    std::ifstream procStatus("/proc/self/status");
    std::string line;
    while(std::getline(procStatus,line)) {
        if(line.rfind("VmRSS:",0)==0 || line.rfind("VmHWM:",0)==0) {
            const auto kb=std::stoull(line.substr(6));
            perf<<(line.rfind("VmRSS:",0)==0?"process_working_set,":"process_peak_working_set,")<<kb*1024<<",bytes\n";
        }
    }
#endif
    perf.close();
    if(!perf)return 1;
    processor.releaseResources();
    return result.passed() && result.captured == static_cast<int>(options.scenes.size()) ? 0 : 1;
}

