#pragma once
#include "../Source/PluginProcessor.h"
#include "../Source/RackPresets.h"
#include <stdexcept>
#include <cstdio>
// Check the actual AudioProcessor path, not merely the offline rack renderer.
// A voice-like synthetic signal is used here; private recordings are never committed.
inline void recordingHostParity() {
    using namespace skl;
    constexpr int sr=44100,block=257;
    for(int index:{7,8}){
        auto hostStorage=std::make_unique<SkellierProcessor>();auto& host=*hostStorage;host.applyFactory(index);host.prepareToPlay(sr,block);
        const auto& preset=factory()[size_t(index)];
        std::vector<std::unique_ptr<ModuleBase>> modules;
        std::vector<std::array<float,kMaxKnobs>> controls;
        for(const auto& slot:preset.slots){
            auto mod=makeRackModule(slot.type);mod->prepare(sr,block,2);mod->reset();
            std::array<float,kMaxKnobs> k{};
            for(int j=0;j<info(slot.type).numKnobs;++j)k[j]=defaultNorm(slot.type,j);
            for(auto [j,v]:slot.set)k[j]=toNorm(info(slot.type).knobs[j],v);
            if(slot.type==Tune)static_cast<SkellyTune*>(mod.get())->setReferenceA(440.f);
            mod->setTempo(120.);modules.push_back(std::move(mod));controls.push_back(k);
        }
        RecordingCalibration calibration;calibration.prepare(sr);
        OutputPeakGuard guard;guard.prepare(sr);juce::MidiBuffer midi;
        double error=0,energy=0,peak=0;
        for(int start=0;start<3*sr;start+=block){
            const int n=std::min(block,3*sr-start);juce::AudioBuffer<float> actual(2,n),expected(2,n);float output[block];
            for(int i=0;i<n;++i){
                const double t=double(start+i)/sr,env=.28+.72*std::pow(std::sin(kPi*3.7*t),2);
                const float l=float(env*(.22*std::sin(2*kPi*173*t)+.07*std::sin(2*kPi*519*t)+.035*std::sin(2*kPi*3300*t))),r=.83f*l;
                actual.setSample(0,i,l);actual.setSample(1,i,r);
                const float g=calibration.input(l,r,true);expected.setSample(0,i,l*g);expected.setSample(1,i,r*g);output[i]=calibration.output();
            }
            host.processBlock(actual,midi);
            for(size_t j=0;j<modules.size();++j)modules[j]->process(expected,controls[j].data(),preset.slots[j].on);
            for(int i=0;i<n;++i){float l=expected.getSample(0,i)*output[i],r=expected.getSample(1,i)*output[i];guard.process(l,r,true);
                for(int ch=0;ch<2;++ch){const double a=actual.getSample(ch,i),b=ch?r:l;error+=(a-b)*(a-b);energy+=b*b;peak=std::max(peak,std::abs(a));}}
        }
        if(!(energy>0.&&error/energy<1.e-9&&peak<=.891252))throw std::runtime_error("Recording host/portable parity or peak guard");
        std::printf("Factory %d actual host vs portable relative error %.3g, sample peak %.4f\n",index,error/energy,peak);
        host.releaseResources();
    }
}
inline void externalKeyHostRegression(){
    using namespace skl;
    auto hostStorage=std::make_unique<SkellierProcessor>();auto& p=*hostStorage;
    auto require=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
    require(p.getBusCount(true)==2&&!p.getBus(true,1)->isEnabled(),"Sidechain bus default disabled");
    require(p.addModule(VocalComp,0),"Sidechain compressor fixture");
    require(p.setCompCharacter(0,VocalComp,2)&&p.compCharacter(0)==2,"Compressor character selection");p.undo();require(p.compCharacter(0)==0,"Character undo");p.redo();require(p.compCharacter(0)==2,"Character redo");p.setCompCharacter(0,VocalComp,0);
    require(p.addModule(Resonance,1)&&p.setResonanceEngine(1,Resonance,2)&&p.resonancePrecision(1),"Precision engine selection");p.undo();require(!p.resonancePrecision(1),"Precision undo");p.redo();require(p.resonancePrecision(1),"Precision redo");p.removeSlot(1);
    require(p.setExternalKey(0,VocalComp,true)&&p.externalKey(0),"External key selection");
    p.undo();require(!p.externalKey(0),"Key undo");p.redo();require(p.externalKey(0),"Key redo");
    juce::MemoryBlock saved;p.getStateInformation(saved);p.setExternalKey(0,VocalComp,false);p.setStateInformation(saved.getData(),int(saved.getSize()));require(p.externalKey(0),"External key host recall");
    auto legacy=p.apvts.copyState();legacy.removeChild(legacy.getChildWithProperty("id",p.cryptKeyId(0)),nullptr);juce::MemoryBlock bytes;juce::AudioProcessor::copyXmlToBinary(*legacy.createXml(),bytes);p.setStateInformation(bytes.getData(),int(bytes.getSize()));require(!p.externalKey(0),"Legacy sidechain default");
    auto set=[&](const juce::String& id,float value){auto* a=p.apvts.getParameter(id);a->setValueNotifyingHost(a->convertTo0to1(value));};
    const float real[]={-24,4,10,120,100,0};for(int j=0;j<6;++j)set(p.knobId(0,j),toNorm(info(VocalComp).knobs[j],real[j]));
    for(int mainCh:{1,2})for(int keyCh:{1,2}){
        auto layout=p.getBusesLayout();layout.getChannelSet(true,0)=layout.getChannelSet(false,0)=mainCh==1?juce::AudioChannelSet::mono():juce::AudioChannelSet::stereo();layout.getChannelSet(true,1)=keyCh==1?juce::AudioChannelSet::mono():juce::AudioChannelSet::stereo();
        require(p.setBusesLayout(layout),"Sidechain mono/stereo layout");p.prepareToPlay(48000,257);require(p.getLatencySamples()==0,"Sidechain latency");
        auto render=[&](bool external,bool bypass){p.setExternalKey(0,VocalComp,external);set("bypass",bypass?1.f:0.f);double power=0;juce::MidiBuffer midi;juce::AudioBuffer<float> audio(mainCh+keyCh,513);
            for(int start=0;start<48000;start+=513){for(int i=0;i<513;++i){const float s=.025f*std::sin(2*kPi*173*(start+i)/48000);audio.setSample(0,i,s);if(mainCh==2)audio.setSample(1,i,-.5f*s);for(int c=0;c<keyCh;++c)audio.setSample(mainCh+c,i,c==keyCh-1?.7f*std::sin(2*kPi*1000*(start+i)/48000):0.f);}auto original=audio;p.processBlock(audio,midi);
                for(int i=0;i<513;++i){for(int c=0;c<keyCh;++c)require(audio.getSample(mainCh+c,i)==original.getSample(mainCh+c,i),"Aux bus overwritten");if(bypass)require(audio.getSample(0,i)==original.getSample(0,i),"Main bypass altered");if(mainCh==2)require(std::abs(audio.getSample(1,i)+.5f*audio.getSample(0,i))<1e-6,"Sidechain stereo linking");if(start>24000)power+=double(audio.getSample(0,i))*audio.getSample(0,i);}}
            return power;};
        const double internal=render(false,false),keyed=render(true,false);require(10*std::log10(internal/keyed)>10.,"External key does not attenuate main");render(true,true);set("bypass",0.f);p.releaseResources();
    }
    for(int type:{SmartGate,NoiseGateUnified,EchoUnified,RoomUnified}){
        p.clearRack();require(p.addModule(type,0),"Extended sidechain fixture");require(p.setExternalKey(0,type,true),"Extended key selection");p.undo();require(!p.externalKey(0),"Extended key undo");p.redo();require(p.externalKey(0),"Extended key redo");
        juce::MemoryBlock state;p.getStateInformation(state);p.setExternalKey(0,type,false);p.setStateInformation(state.getData(),int(state.getSize()));require(p.externalKey(0),"Extended key recall");
        const bool gate=type==SmartGate||type==NoiseGateUnified;if(gate){set(p.knobId(0,0),toNorm(info(type).knobs[0],-38));set(p.knobId(0,1),toNorm(info(type).knobs[1],36));if(type==NoiseGateUnified)set(p.knobId(0,5),0.f);}else{set(p.knobId(0,3),1.f);set(p.knobId(0,4),1.f);}
        for(int keyCh:{1,2}){auto layout=p.getBusesLayout();layout.getChannelSet(true,0)=layout.getChannelSet(false,0)=juce::AudioChannelSet::stereo();layout.getChannelSet(true,1)=keyCh==1?juce::AudioChannelSet::mono():juce::AudioChannelSet::stereo();require(p.setBusesLayout(layout),"Extended key bus layout");
            auto run=[&](bool key){p.prepareToPlay(48000,257);double power=0;juce::AudioBuffer<float> b(2+keyCh,513);juce::MidiBuffer midi;for(int start=0;start<96000;start+=513){for(int j=0;j<513;++j){const float v=(gate?.003f:.06f)*std::sin(2*kPi*440*(start+j)/48000);b.setSample(0,j,v);b.setSample(1,j,v);for(int c=0;c<keyCh;++c)b.setSample(2+c,j,key&&c==keyCh-1?.8f*std::sin(2*kPi*713*(start+j)/48000):0.f);}auto original=b;p.processBlock(b,midi);for(int j=0;j<513;++j){for(int c=0;c<keyCh;++c)require(b.getSample(2+c,j)==original.getSample(2+c,j),"Extended key bus overwritten");if(start>48000){double v=b.getSample(0,j);if(type==EchoUnified)v-=original.getSample(0,j);power+=v*v;}}}p.releaseResources();return power;};
            const double quiet=run(false),loud=run(true);require(gate?loud>quiet*10:loud<quiet*.5,"Extended key has no effect");}
    }
    for(int mode=0;mode<3;++mode){
        const int type=mode?Resonance:DynamicEQ;p.clearRack();require(p.addModule(type,0),"Spectral key fixture");require(p.setExternalKey(0,type,true),"Spectral key selection");
        if(mode==2)require(p.setResonanceEngine(0,type,2),"Spectral precision engine");
        set(p.knobId(0,0),toNorm(info(type).knobs[0],mode?1.f:3000.f));
        if(!mode){set(p.knobId(0,1),toNorm(info(type).knobs[1],4));set(p.knobId(0,2),toNorm(info(type).knobs[2],-36));set(p.knobId(0,3),toNorm(info(type).knobs[3],-12));}
        else{set(p.knobId(0,1),toNorm(info(type).knobs[1],12));set(p.knobId(0,2),toNorm(info(type).knobs[2],3000));}
        p.undo();p.redo();juce::MemoryBlock snapshot;p.getStateInformation(snapshot);p.setExternalKey(0,type,false);p.setStateInformation(snapshot.getData(),int(snapshot.getSize()));require(p.externalKey(0),"Spectral key recall");
        auto layout=p.getBusesLayout();layout.getChannelSet(true,0)=layout.getChannelSet(false,0)=juce::AudioChannelSet::mono();layout.getChannelSet(true,1)=juce::AudioChannelSet::stereo();require(p.setBusesLayout(layout),"Spectral key layout");
        auto render=[&](int keyHz){p.prepareToPlay(48000,257);require(p.getLatencySamples()==0,"Spectral key latency");double power=0;juce::MidiBuffer midi;juce::AudioBuffer<float> b(3,513);
            for(int start=0;start<48000;start+=513){for(int j=0;j<513;++j){b.setSample(0,j,.02f*std::sin(2*kPi*3000*(start+j)/48000));b.setSample(1,j,0);b.setSample(2,j,.7f*std::sin(2*kPi*keyHz*(start+j)/48000));}auto original=b;p.processBlock(b,midi);for(int j=0;j<513;++j){require(b.getSample(1,j)==original.getSample(1,j)&&b.getSample(2,j)==original.getSample(2,j),"Spectral key overwritten");if(start>24000)power+=double(b.getSample(0,j))*b.getSample(0,j);}}p.releaseResources();return power;};
        const double delta=10*std::log10(render(3000)/render(150));require(delta<-1,"Spectral key ineffective");std::printf("Native spectral key mode %d delta %.4f dB\n",mode,delta);
    }
    for(int adv:{0,1}){
        p.clearRack();require(p.addModule(Multiband,0)&&p.setExternalKey(0,Multiband,true),"Multiband external key fixture");
        set(p.advancedId(0,advMode),float(adv));set(p.knobId(0,0),toNorm(info(Multiband).knobs[0],-32));set(p.knobId(0,1),toNorm(info(Multiband).knobs[1],4));set(p.knobId(0,2),toNorm(info(Multiband).knobs[2],18));set(p.knobId(0,3),toNorm(info(Multiband).knobs[3],5));set(p.knobId(0,4),toNorm(info(Multiband).knobs[4],70));set(p.knobId(0,5),1);
        juce::MemoryBlock state;p.getStateInformation(state);p.setExternalKey(0,Multiband,false);p.setStateInformation(state.getData(),int(state.getSize()));require(p.externalKey(0),"Multiband external key recall");
        auto layout=p.getBusesLayout();layout.getChannelSet(true,0)=layout.getChannelSet(false,0)=juce::AudioChannelSet::mono();layout.getChannelSet(true,1)=juce::AudioChannelSet::stereo();require(p.setBusesLayout(layout),"Multiband bus layout");
        auto render=[&](float freq,bool silent){p.prepareToPlay(48000,257);require(p.getLatencySamples()==0,"Multiband external key latency");double power=0;juce::MidiBuffer midi;juce::AudioBuffer<float>b(3,513);
            for(int i=0;i<48000;i+=513){for(int j=0;j<513;++j){b.setSample(0,j,silent?0.f:.015f*std::sin(2*kPi*1200*(i+j)/48000));b.setSample(1,j,0);b.setSample(2,j,.65f*std::sin(2*kPi*freq*(i+j)/48000));}auto original=b;p.processBlock(b,midi);for(int j=0;j<513;++j){require(b.getSample(1,j)==original.getSample(1,j)&&b.getSample(2,j)==original.getSample(2,j),"Multiband key overwritten");if(silent)require(b.getSample(0,j)==0,"Multiband key bleed");if(i>24000)power+=double(b.getSample(0,j))*b.getSample(0,j);}}
            p.releaseResources();return power;};
        const double delta=10*std::log10(render(1200,false)/render(80,false));require(delta<-1,"Multiband host key frequency selection");render(1200,true);std::printf("Native Multiband key mode %d delta %.4f dB\n",adv,delta);
    }
    std::puts("Actual processor sidechain: four compressor layouts plus eight gate/space layouts, odd oversized blocks, no bleed, zero latency, host state and undo passed");
}
inline void suggestedKeyRegression(){
    auto storage=std::make_unique<SkellierProcessor>();auto& p=*storage;
    auto require=[](bool ok,const char* m){if(!ok)throw std::runtime_error(m);};
    require(!p.applySuggestedKey(0,2,1),"Reject key suggestion without Tune");require(p.addModule(skl::Tune,0),"Tune key fixture");
    auto* root=p.apvts.getParameter(p.knobId(0,3));auto* scale=p.apvts.getParameter(p.knobId(0,4));auto* reference=p.apvts.getParameter(p.knobId(0,5));
    reference->setValueNotifyingHost(.4f);const auto savedRef=reference->getValue(),oldRoot=root->getValue(),oldScale=scale->getValue();
    require(!p.applySuggestedKey(0,12,0)&&!p.applySuggestedKey(0,0,2),"Reject invalid key");
    require(p.applySuggestedKey(0,9,1)&&std::abs(root->getValue()-9.f/11.f)<1.e-5f&&scale->getValue()==1.f&&reference->getValue()==savedRef,"Apply key without changing A4");
    juce::MemoryBlock state;p.getStateInformation(state);p.undo();require(root->getValue()==oldRoot&&scale->getValue()==oldScale&&reference->getValue()==savedRef,"Key undo");
    p.redo();require(std::abs(root->getValue()-9.f/11.f)<1.e-5f&&scale->getValue()==1.f,"Key redo");p.applySuggestedKey(0,0,0);p.setStateInformation(state.getData(),int(state.getSize()));require(std::abs(root->getValue()-9.f/11.f)<1.e-5f&&scale->getValue()==1.f&&reference->getValue()==savedRef,"Key state recall");
    std::puts("Explicit file key application, invalid input, A4 preservation, undo, redo and recall passed");
}
inline void echoDirectionRegression(){
    using namespace skl;auto p=std::make_unique<SkellierProcessor>();auto check=[](bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);};
    check(p->addModule(EchoUnified,0)&&!p->echoRightFirst(0),"Echo initial direction");check(p->setEchoRightFirst(0,EchoUnified,true),"Echo right direction");p->undo();check(!p->echoRightFirst(0),"Echo direction undo");p->redo();check(p->echoRightFirst(0),"Echo direction redo");
    auto file=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("skell-echo-dir-",".skellrack");check(p->saveRackPreset(file),"Echo rack save");p->setEchoRightFirst(0,EchoUnified,false);check(p->loadRackPreset(file)&&p->echoRightFirst(0),"Echo rack recall");file.deleteFile();
    auto effect=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("skell-echo-dir-",".skelleffect");check(p->saveEffectPreset(0,EchoUnified,effect),"Echo effect save");p->setEchoRightFirst(0,EchoUnified,false);check(p->loadEffectPreset(0,EchoUnified,effect)&&p->echoRightFirst(0),"Echo effect recall");effect.deleteFile();
    juce::MemoryBlock state;p->getStateInformation(state);p->setEchoRightFirst(0,EchoUnified,false);p->setStateInformation(state.getData(),int(state.getSize()));check(p->echoRightFirst(0),"Echo host recall");auto legacy=p->apvts.copyState();legacy.removeChild(legacy.getChildWithProperty("id",p->echoRightFirstId(0)),nullptr);juce::MemoryBlock old;juce::AudioProcessor::copyXmlToBinary(*legacy.createXml(),old);p->setStateInformation(old.getData(),int(old.getSize()));check(!p->echoRightFirst(0),"Echo legacy defaults left");
    auto set=[&](int j,float value){auto* a=p->apvts.getParameter(p->knobId(0,j));a->setValueNotifyingHost(toNorm(info(EchoUnified).knobs[j],value));};set(0,50);set(1,.5);set(2,10000);set(3,.5);set(4,0);set(5,1);p->setEchoRightFirst(0,EchoUnified,true);p->prepareToPlay(48000,257);juce::MidiBuffer midi;double e[2]{};for(int i=0;i<20;++i){juce::AudioBuffer<float>b(2,257);b.clear();if(!i){b.setSample(0,0,.5f);b.setSample(1,0,.5f);}p->processBlock(b,midi);for(int j=0;j<257;++j){const int at=i*257+j;if(at>2300&&at<2700)for(int c=0;c<2;++c)e[c]+=double(b.getSample(c,j))*b.getSample(c,j);}}check(e[1]>1.e-5&&e[0]<1.e-12,"Echo right-first host signal");p->releaseResources();std::puts("Echo direction host signal, undo, rack/effect state and legacy defaults passed");
}
// Compare the optimized host path with the original scalar gain/calibration
// sequence. Exercise oversize blocks, re-enable, ramping, mono and stereo.
inline void gainPathRegression(){
    for(int sr:{48000,192000})for(int channels:{1,2}){
        auto storage=std::make_unique<SkellierProcessor>();auto& p=*storage;
        auto layout=p.getBusesLayout();layout.getChannelSet(true,0)=layout.getChannelSet(false,0)=channels==1?juce::AudioChannelSet::mono():juce::AudioChannelSet::stereo();
        if(!p.setBusesLayout(layout))throw std::runtime_error("Gain fixture layout");
        auto set=[&](const char* id,float value){auto* param=p.apvts.getParameter(id);param->setValueNotifyingHost(param->convertTo0to1(value));};
        auto read=[&](const char* id){return p.apvts.getRawParameterValue(id)->load();};
        p.clearRack();set("in",0);set("out",0);set("output_guard",0);set("bypass",0);
        p.prepareToPlay(sr,257);
        juce::SmoothedValue<float,juce::ValueSmoothingTypes::Linear> in,out;
        in.reset(sr,.020);out.reset(sr,.020);in.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(read("in")));out.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(read("out")));
        skl::RecordingCalibration calibration;calibration.prepare(sr);skl::OutputPeakGuard guard;guard.prepare(sr);
        juce::MidiBuffer midi;double maxError=0.;int blockIndex=0;
        for(int pos=0;pos<sr*4;){
            const int n=std::min(sr*4-pos,std::array<int,4>{31,257,513,1024}[size_t(blockIndex++%4)]);
            const bool enabled=pos>=sr&&pos<sr*2,protect=pos>=sr*3;
            set("recording_calibration",enabled?1.f:0.f);set("output_guard",protect?1.f:0.f);
            set("in",pos<sr/2?0.f:pos<sr*3?-3.f:3.f);set("out",pos<sr/2?0.f:pos<sr*3?2.f:-3.f);
            in.setTargetValue(juce::Decibels::decibelsToGain(read("in")));out.setTargetValue(juce::Decibels::decibelsToGain(read("out")));
            juce::AudioBuffer<float> b(channels,n);std::vector<float> expected(size_t(n)*size_t(channels));
            for(int i=0;i<n;++i){
                const float source=float((pos>=sr*3?.95:.075)*std::sin(double(pos+i)*.0321));
                const float other=-.8f*source;b.setSample(0,i,source);if(channels==2)b.setSample(1,i,other);
                const float manual=in.getNextValue();float l=source*manual,r=(channels==2?other:source)*manual;
                const float g=calibration.input(l,r,enabled);if(g!=1.f){l*=g;r*=g;}
                const float extra=calibration.output();if(extra!=1.f){l*=extra;r*=extra;}
                const float post=out.getNextValue();l*=post;r*=post;
                l=juce::jlimit(-16.f,16.f,skl::sane(l));r=channels==2?juce::jlimit(-16.f,16.f,skl::sane(r)):l;guard.process(l,r,protect);
                expected[size_t(i)*channels]=l;if(channels==2)expected[size_t(i)*channels+1]=r;
            }
            p.processBlock(b,midi);
            for(int i=0;i<n;++i)for(int c=0;c<channels;++c){const float v=b.getSample(c,i);if(!std::isfinite(v))throw std::runtime_error("Gain path nonfinite");maxError=std::max(maxError,std::abs(double(v)-expected[size_t(i)*channels+c]));}
            pos+=n;
        }
        if(maxError>1.e-7)throw std::runtime_error("Scalar gain/calibration parity");
        std::printf("Gain path scalar parity: %d Hz %d channels max abs error %.9g\n",sr,channels,maxError);p.releaseResources();
    }
}
inline void cryptEditingRegression(){
    auto p=std::make_unique<SkellierProcessor>();auto check=[](bool ok){if(!ok)throw std::runtime_error("Crypt edit/state regression");};
    check(p->addModule(skl::Skellay,0)&&p->addModule(skl::EchoUnified,1)&&p->addModule(skl::Trim,2));
    p->apvts.getParameter(p->knobId(0,0))->setValueNotifyingHost(1.f);
    check(p->insertEmptyCrypt(1)&&p->slotType(1)==skl::Empty&&p->slotType(2)==skl::EchoUnified&&p->slotType(3)==skl::Trim);
    check(p->reorderCrypt(0,3)&&p->slotType(0)==skl::Empty&&p->slotType(1)==skl::EchoUnified&&p->slotType(2)==skl::Skellay);
    check(p->apvts.getRawParameterValue(p->knobId(2,0))->load()==1.f);
    check(p->removeCrypt(0)&&p->slotType(0)==skl::EchoUnified&&p->slotType(1)==skl::Skellay);p->undo();check(p->slotType(0)==skl::Empty&&p->slotType(2)==skl::Skellay);p->redo();
    juce::MemoryBlock state;p->getStateInformation(state);p->clearRack();p->setStateInformation(state.getData(),int(state.getSize()));
    check(p->slotType(1)==skl::Skellay&&p->apvts.getRawParameterValue(p->knobId(1,0))->load()==1.f&&p->slotType(0)==skl::EchoUnified&&p->slotType(2)==skl::Trim);
    std::puts("Separate Skellay ID and mode recall, selected Crypt insertion, reorder, removal and undo/redo passed");
}
inline void processorRegression() {
    cryptEditingRegression();
    gainPathRegression();
    echoDirectionRegression();
    suggestedKeyRegression();
    externalKeyHostRegression();
    recordingHostParity();
    auto require=[](bool ok,const char* message) { if(!ok) throw std::runtime_error(message); };
    static_assert(sizeof(SkellierProcessor)<128*1024,"Unexpected large processor stack footprint");
    auto processorStorage=std::make_unique<SkellierProcessor>();auto& p=*processorStorage;
    require(p.getParameters().size()==5+skl::kNumSlots*(15+skl::kSslExtraCount+skl::kAdvancedCount+1+skl::kNativeControlCount),"Parameter count changed unexpectedly");
    require(skl::kNumRackTypes==58 && skl::ProgramOpto==16 && skl::Gate==17 && skl::Slap==25 && skl::SkellAirFX==26 && skl::SkellDeEsserFX==27 && skl::SkellDope==28 && skl::SkellMixHead==29 && skl::SkellRubyQ==30 && skl::SkellDemon==31 && skl::SkellSSL==32 && skl::SkellNoise==33,"Catalog identities changed");
    for(int s=0;s<skl::kNumSlots;++s)require(p.slotType(s)==skl::Empty,"New instance must be empty");
    require(p.matchingFactoryPreset()==3&&!p.canUndo(),"Empty factory default and clean undo history");
    p.prepareToPlay(48000,7);
    require(p.getLatencySamples()==0,"Empty rack latency");
    {juce::AudioBuffer<float> b(2,19);juce::MidiBuffer midi;for(int i=0;i<19;++i){b.setSample(0,i,.02f*i);b.setSample(1,i,-.015f*i);}auto copy=b;p.processBlock(b,midi);for(int i=0;i<19;++i)for(int c=0;c<2;++c)require(b.getSample(c,i)==copy.getSample(c,i),"Empty rack transparent");}
    int parameterIndex=0;
    auto ordered=[&](const juce::String& id) {
        auto* parameter=dynamic_cast<juce::AudioProcessorParameterWithID*>(p.getParameters()[parameterIndex++]);
        require(parameter && parameter->paramID==id,"Existing host parameter order changed");
    };
    ordered("in"); ordered("out"); ordered("bypass");
    auto orderedSlots=[&](int begin,int end){
    for(int s=begin;s<end;++s) { ordered(p.typeId(s)); ordered(p.onId(s)); for(int k=0;k<skl::kMaxKnobs;++k) ordered(p.knobId(s,k)); }
    for(int s=begin;s<end;++s) ordered(p.extraId(s));
    for(int s=begin;s<end;++s)for(int i=0;i<skl::kSslExtraCount;++i)ordered(p.sslId(s,i));
    for(int s=begin;s<end;++s)for(int i=0;i<skl::kAdvancedCount;++i)ordered(p.advancedId(s,i));
    for(int s=begin;s<end;++s)ordered(p.humanizeId(s));
    for(int s=begin;s<end;++s)for(int i=0;i<skl::kNativeControlCount;++i)ordered(p.nativeId(s,i));
    };
    orderedSlots(0,skl::kPreviousSlots);
    ordered("output_guard");ordered("recording_calibration");
    orderedSlots(skl::kPreviousSlots,skl::kNumSlots);
    for(int s=0;s<skl::kNumSlots;++s){ordered(p.cryptMixId(s));ordered(p.cryptGainId(s));}
    for(int s=0;s<skl::kNumSlots;++s)ordered(p.cryptKeyId(s));
    for(int s=0;s<skl::kNumSlots;++s){ordered(p.compCharacterId(s));ordered(p.resonancePrecisionId(s));}
    for(int s=0;s<skl::kNumSlots;++s)ordered(p.echoRightFirstId(s));
    auto set=[&](const juce::String& id,float real) { auto* parameter=p.apvts.getParameter(id); require(parameter!=nullptr,"Parameter missing"); parameter->setValueNotifyingHost(parameter->convertTo0to1(real)); };
    // Native per-crypt mix/trim, automation, recall, and latency alignment.
    require(p.addModule(skl::Trim,0),"Crypt balance fixture");set(p.knobId(0,0),skl::toNorm(skl::info(skl::Trim).knobs[0],6.f));
    require(p.setCryptBalance(0,skl::Trim,.5f,-6.f),"Set crypt balance");
    {juce::AudioBuffer<float> b(2,257);juce::MidiBuffer midi;
     for(int j=0;j<80;++j){for(int c=0;c<2;++c)for(int i=0;i<257;++i)b.setSample(c,i,.1f);p.processBlock(b,midi);}
     const float expected=.05f*(1.f+std::pow(10.f,.3f))*std::pow(10.f,-.3f);
     require(std::abs(b.getSample(0,256)-expected)<1e-5f,"Parallel trim output");}
    juce::MemoryBlock balanced;p.getStateInformation(balanced);p.undo();require(p.cryptMix(0)==1.f&&p.cryptGain(0)==0.f,"Crypt balance undo");
    p.redo();require(std::abs(p.cryptMix(0)-.5f)<1e-6f&&std::abs(p.cryptGain(0)+6.f)<1e-5f,"Crypt balance redo");
    p.clearRack();p.setStateInformation(balanced.getData(),int(balanced.getSize()));require(std::abs(p.cryptGain(0)+6.f)<1e-5f,"Crypt balance host recall");
    auto balanceFile=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("skell-balance-",".skellrack");
    require(p.saveRackPreset(balanceFile),"Save balanced rack");p.clearRack();require(p.loadRackPreset(balanceFile)&&std::abs(p.cryptMix(0)-.5f)<1e-6f,"Balanced rack recall");balanceFile.deleteFile();
    p.clearRack();require(p.addModule(skl::Tune,0),"Parallel latency fixture");require(p.setCryptBalance(0,skl::Tune,0.f,0.f),"Dry Tune mix");
    {const int latency=p.rackLatency();juce::AudioBuffer<float> b(2,latency+257);juce::MidiBuffer midi;b.clear();b.setSample(0,0,.2f);b.setSample(1,0,-.1f);p.processBlock(b,midi);
     for(int i=0;i<b.getNumSamples();++i)require(b.getSample(0,i)==(i==latency?.2f:0.f)&&b.getSample(1,i)==(i==latency?-.1f:0.f),"Parallel Tune dry latency");}
    p.clearRack();
    // Appended calibration is opt-in for explicit new main presets, never old state.
    require(p.apvts.getRawParameterValue("recording_calibration")->load()==0.f,"New empty rack calibration");
    p.applyFactory(7);require(p.apvts.getRawParameterValue("recording_calibration")->load()==1.f,"Main recording calibration");
    juce::MemoryBlock calibratedState;p.getStateInformation(calibratedState);
    p.applyFactory(14);require(p.apvts.getRawParameterValue("recording_calibration")->load()==0.f,"Adlib inherits main calibration");
    p.undo();require(p.apvts.getRawParameterValue("recording_calibration")->load()==1.f,"Calibration undo");
    p.redo();require(p.apvts.getRawParameterValue("recording_calibration")->load()==0.f,"Calibration redo");
    p.setStateInformation(calibratedState.getData(),int(calibratedState.getSize()));require(p.apvts.getRawParameterValue("recording_calibration")->load()==1.f,"Calibration state recall");
    auto legacyCal=p.apvts.copyState();legacyCal.removeChild(legacyCal.getChildWithProperty("id","recording_calibration"),nullptr);
    juce::MemoryBlock legacyCalBytes;juce::AudioProcessor::copyXmlToBinary(*legacyCal.createXml(),legacyCalBytes);
    p.setStateInformation(legacyCalBytes.getData(),int(legacyCalBytes.getSize()));require(p.apvts.getRawParameterValue("recording_calibration")->load()==0.f,"Legacy session calibration migration");
    juce::AudioBuffer<float> calAudio(2,257);juce::MidiBuffer calMidi;
    for(bool enabled:{true,false}){
        p.clearRack();set("recording_calibration",1.f);set("output_guard",0.f);
        for(int b=0;b<900;++b){for(int i=0;i<257;++i){calAudio.setSample(0,i,.08f);calAudio.setSample(1,i,-.04f);}p.processBlock(calAudio,calMidi);}
        require(calAudio.getSample(0,256)>.24f&&std::abs(calAudio.getSample(1,256)/calAudio.getSample(0,256)+.5f)<1e-6f,"Host recording calibration not linked");
        require(p.getLatencySamples()==0,"Calibration added latency");
        // Host-sized block larger than prepareToPlay, no effect or peak guard
        // to hide combined trim headroom overruns in either calibration state.
        set("recording_calibration",enabled?1.f:0.f);
        for(int i=0;i<257;++i){calAudio.setSample(0,i,.98f);calAudio.setSample(1,i,-.49f);}
        p.processBlock(calAudio,calMidi);
        for(int i=0;i<257;++i){const float l=calAudio.getSample(0,i),r=calAudio.getSample(1,i);
            require(l>=.979999f&&l<=1.000001f&&std::abs(r/l+.5f)<1e-6f,"Calibration combined headroom or stereo link");}
    }

    set("bypass",1);for(int i=0;i<257;++i){calAudio.setSample(0,i,.08f);calAudio.setSample(1,i,-.04f);}p.processBlock(calAudio,calMidi);
    require(calAudio.getSample(0,256)==.08f&&calAudio.getSample(1,256)==-.04f,"Calibration bypass");
    set("bypass",0);p.clearRack();require(p.apvts.getRawParameterValue("recording_calibration")->load()==0.f,"Clear calibration");
    // Learn from raw input, not a boosted knob or processed output. Capture
    // changes no parameters; deliberate apply uses existing Input and Auto.
    set("in",0.f);set("out",0.f);set("output_guard",0.f);
    p.beginInputLearn();
    for(int b=0;b<600;++b){for(int i=0;i<257;++i){calAudio.setSample(0,i,.08f);calAudio.setSample(1,i,-.056f);}p.processBlock(calAudio,calMidi);}
    auto learned=p.inputLearnResult();require(learned.tenths>=79&&learned.tenths<=82,"Learned input from raw source");
    require(p.apvts.getRawParameterValue("in")->load()==0.f,"Learning changed Input");
    require(calAudio.getSample(0,256)==.08f&&calAudio.getSample(1,256)==-.056f,"Learning changed audio");
    require(p.applyInputLearn(learned),"Apply learned input");
    require(std::abs(p.apvts.getRawParameterValue("in")->load()-learned.tenths*.1f)<1e-5f&&p.apvts.getRawParameterValue("recording_calibration")->load()==0.f,"Fixed learned input not applied");
    const float learnedDb=learned.tenths*.1f;
    // At settled fixed Input the actual processor must apply exactly the
    // measured gain, without any residual auto gain or stereo change.
    for(int b=0;b<12;++b){for(int i=0;i<257;++i){calAudio.setSample(0,i,.08f);calAudio.setSample(1,i,-.056f);}p.processBlock(calAudio,calMidi);}
    const float expectedLearnedGain=juce::Decibels::decibelsToGain(learnedDb);
    require(std::abs(calAudio.getSample(0,256)-.08f*expectedLearnedGain)<1e-6f&&std::abs(calAudio.getSample(1,256)+.056f*expectedLearnedGain)<1e-6f,"Fixed learned gain differs from manual Input");
    p.undo();require(p.apvts.getRawParameterValue("in")->load()==0.f&&p.apvts.getRawParameterValue("recording_calibration")->load()==0.f,"Learned trim undo");
    p.redo();require(std::abs(p.apvts.getRawParameterValue("in")->load()-learnedDb)<1e-5f,"Learned trim redo");
    // Non-unity manual trim and active Auto must not contaminate raw learning.
    set("in",-3.f);set("recording_calibration",1.f);set("bypass",1.f);p.beginInputLearn();
    for(int b=0;b<600;++b){for(int i=0;i<257;++i){calAudio.setSample(0,i,.08f);calAudio.setSample(1,i,-.056f);}p.processBlock(calAudio,calMidi);}
    auto learnedRaw=p.inputLearnResult();require(learnedRaw.tenths==learned.tenths,"Learn used post-knob input");
    require(std::abs(p.apvts.getRawParameterValue("in")->load()+3.f)<1e-5f&&p.apvts.getRawParameterValue("recording_calibration")->load()==1.f,"Measurement changed existing levels");
    require(p.applyInputLearn(learnedRaw),"Apply learned raw input");p.undo();
    require(std::abs(p.apvts.getRawParameterValue("in")->load()+3.f)<1e-5f&&p.apvts.getRawParameterValue("recording_calibration")->load()==1.f,"Learn undo did not restore both parameters");
    p.redo();require(std::abs(p.apvts.getRawParameterValue("in")->load()-learnedDb)<1e-5f&&p.apvts.getRawParameterValue("recording_calibration")->load()==0.f,"Learn redo did not restore both parameters");set("bypass",0.f);
    // A/B carries the paired Input/Auto settings; ordinary rack edits still
    // leave manual Input changes alone. Portable exports remain trim-free.
    p.copySnapshotToOther();p.switchSnapshot(1);set("in",-3.f);set("recording_calibration",1.f);
    p.switchSnapshot(0);require(std::abs(p.apvts.getRawParameterValue("in")->load()-learnedDb)<1e-5f&&p.apvts.getRawParameterValue("recording_calibration")->load()==0.f,"Learned trim snapshot A");
    p.switchSnapshot(1);require(std::abs(p.apvts.getRawParameterValue("in")->load()+3.f)<1e-5f&&p.apvts.getRawParameterValue("recording_calibration")->load()==1.f,"Learned trim snapshot B");
    p.switchSnapshot(0);require(p.addModule(skl::Trim,0),"Learn history ordinary edit fixture");set("in",-2.f);p.undo();require(std::abs(p.apvts.getRawParameterValue("in")->load()+2.f)<1e-5f,"Ordinary rack undo unexpectedly changed Input");
    set("in",learnedDb);
    const auto trimFile=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("skell-learn-trim-",".xml");
    require(p.saveRackPreset(trimFile),"Learn export fixture");const auto trimXml=juce::XmlDocument::parse(trimFile);require(trimXml&&!trimXml->hasAttribute("historyInputDb"),"Portable preset leaked learned global trim");
    set("in",-4.f);require(p.loadRackPreset(trimFile)&&std::abs(p.apvts.getRawParameterValue("in")->load()+4.f)<1e-5f,"Portable preset changed global Input");trimFile.deleteFile();set("in",learnedDb);
    juce::MemoryBlock fixedState;p.getStateInformation(fixedState);set("in",0.f);
    p.beginInputLearn();p.setStateInformation(fixedState.getData(),int(fixedState.getSize()));
    require(p.inputLearnResult().tenths==skl::RecordingLevelLearn::inactive&&!p.applyInputLearn(learned),"Recall retained stale learning session");
    require(std::abs(p.apvts.getRawParameterValue("in")->load()-learned.tenths*.1f)<1e-5f,"Fixed learned Input recall");
    set("in",0.f);p.beginInputLearn();p.clearRack();require(p.inputLearnResult().tenths==skl::RecordingLevelLearn::inactive,"Clear retained learning session");
    // Replacement retains later slots and undo restores the original values.
    p.clearRack();require(p.addModule(skl::Eq,0)&&p.addModule(skl::Tune,1),"Replacement fixture");
    set(p.knobId(0,2),.73f);require(p.replaceModule(skl::NoiseGateUnified,0)&&p.slotType(0)==skl::NoiseGateUnified&&p.slotType(1)==skl::Tune,"Replace without shift");
    p.undo();require(p.slotType(0)==skl::Eq&&std::abs(p.apvts.getRawParameterValue(p.knobId(0,2))->load()-.73f)<1e-6f,"Replacement undo");
    require(p.addModule(skl::NoiseGateUnified,0)&&p.slotType(0)==skl::NoiseGateUnified&&p.slotType(1)==skl::Eq&&p.slotType(2)==skl::Tune,"Insertion preserves order");
    p.undo();require(p.slotType(0)==skl::Eq&&p.slotType(1)==skl::Tune&&p.slotType(2)==skl::Empty,"Insertion undo");
    p.applyFactory(7);require(std::abs(skl::toReal(skl::info(skl::NoiseGateUnified).knobs[1],p.apvts.getRawParameterValue(p.knobId(0,1))->load())-36.f)<1e-4f,"New recording gate range");
    set(p.knobId(0,1),skl::toNorm(skl::info(skl::NoiseGateUnified).knobs[1],8.f));juce::MemoryBlock oldGate;p.getStateInformation(oldGate);
    p.applyFactory(7);p.setStateInformation(oldGate.getData(),int(oldGate.getSize()));
    require(std::abs(skl::toReal(skl::info(skl::NoiseGateUnified).knobs[1],p.apvts.getRawParameterValue(p.knobId(0,1))->load())-8.f)<1e-4f,"Legacy gate state retained");
    p.clearRack();require(p.addModule(skl::Eq,0)&&p.addModule(skl::FastComp,1),"Theme fixture");
    p.artworkChoices[0]=1;p.artworkChoices[1]=2;p.setRackTheme(3);
    require(p.rackTheme()==3&&p.slotType(0)==skl::Eq&&p.slotType(1)==skl::FastComp,"Global theme changed effect identity");
    p.undo();require(p.artworkChoices[0]==1&&p.artworkChoices[1]==2,"Theme undo did not restore individual finishes");
    p.redo();require(p.rackTheme()==3,"Theme redo");juce::MemoryBlock themed;p.getStateInformation(themed);p.setRackTheme(0);p.setStateInformation(themed.getData(),int(themed.getSize()));require(p.rackTheme()==3,"Theme state recall");
    p.setRackTheme(1);
    // Removing an effect compacts subsequent occupied slots without losing controls.
    p.clearRack();require(p.addModule(skl::Trim,0)&&p.addModule(skl::Tune,1)&&p.addModule(skl::Eq,2)&&p.addModule(skl::Trim,4),"Compact fixture");
    set(p.knobId(2,0),.37f);set(p.onId(2),0.f);p.artworkChoices[2].store(2);p.soloSlot.store(4);
    p.removeSlot(1);
    require(p.slotType(0)==skl::Trim&&p.slotType(1)==skl::Eq&&p.slotType(2)==skl::Trim&&p.slotType(3)==skl::Empty&&p.slotType(4)==skl::Empty,"Remove compaction");
    require(std::abs(p.apvts.getRawParameterValue(p.knobId(1,0))->load()-.37f)<1e-6f&&!p.slotOn(1)&&p.artworkChoices[1].load()==2&&p.soloSlot.load()==2,"Compaction lost controls, power, finish or solo");
    p.undo();require(p.slotType(1)==skl::Tune&&p.slotType(2)==skl::Eq&&p.slotType(4)==skl::Trim,"Compaction undo");
    p.redo();require(p.slotType(1)==skl::Eq&&p.slotType(2)==skl::Trim,"Compaction redo");
    p.editorScale.store(.9f);juce::MemoryBlock zoomState;p.getStateInformation(zoomState);p.editorScale.store(.7f);
    p.setStateInformation(zoomState.getData(),int(zoomState.getSize()));require(std::abs(p.editorScale.load()-.9f)<1e-6f,"Editor zoom recall");
    p.editorScale.store(.7f);
    // Delayed UI actions use a non-persistent identity revision, not just
    // the module type. Ordinary parameter automation must not invalidate it.
    p.clearRack();require(p.addModule(skl::Eq,0),"Slot identity fixture");
    auto revision=p.slotRevision(0),otherRevision=p.slotRevision(1);
    set(p.knobId(0,0),.42f);require(p.slotRevision(0)==revision,"Knob automation invalidated UI identity");
    p.removeSlot(0);require(p.addModule(skl::Eq,0),"Same-type replacement");
    require(p.slotRevision(0)!=revision&&p.slotRevision(1)==otherRevision,"Same-type replacement did not invalidate only its slot");
    revision=p.slotRevision(0);require(p.resetSlotControls(0,skl::Eq),"Same-type rewrite");
    require(p.slotRevision(0)!=revision,"Same-type rewrite not stamped");
    juce::MemoryBlock identityState;p.getStateInformation(identityState);revision=p.slotRevision(0);otherRevision=p.slotRevision(1);
    p.setStateInformation(identityState.getData(),int(identityState.getSize()));
    require(p.slotType(0)==skl::Eq&&p.slotRevision(0)!=revision&&p.slotRevision(1)!=otherRevision,"Same-type host recall left stale UI action valid");
    revision=p.slotRevision(0);set(p.typeId(0),skl::Empty);require(p.slotRevision(0)!=revision,"Host type automation not stamped");
    std::puts("Slot identity: replacement, host recall and automation stamps passed");
    // Optional sample-peak protection must be off for old sessions, and
    // never affect latency-aligned Bypass All.
    p.clearRack();set("in",0);set("out",0);set("output_guard",1);juce::AudioBuffer<float> guardAudio(2,257);juce::MidiBuffer guardMidi;
    for(int c=0;c<2;++c)for(int i=0;i<257;++i)guardAudio.setSample(c,i,c?-.5f:2.f);
    p.processBlock(guardAudio,guardMidi);require(guardAudio.getMagnitude(0,257)<=skl::OutputPeakGuard::ceiling&&std::abs(guardAudio.getSample(1,0)/guardAudio.getSample(0,0)+.25f)<1e-6f,"Peak guard linked ceiling");
    set("bypass",1);for(int i=0;i<257;++i)guardAudio.setSample(0,i,2.f);p.processBlock(guardAudio,guardMidi);require(guardAudio.getSample(0,0)==2.f,"Bypass guard must be transparent");set("bypass",0);
    auto guardOld=p.apvts.copyState();auto guardNode=guardOld.getChildWithProperty("id","output_guard");guardOld.removeChild(guardNode,nullptr);juce::MemoryBlock guardBinary;juce::AudioProcessor::copyXmlToBinary(*guardOld.createXml(),guardBinary);p.setStateInformation(guardBinary.getData(),int(guardBinary.getSize()));require(p.apvts.getRawParameterValue("output_guard")->load()==0,"Old session guard default");
#if SKELLIERE_NATIVE_IMPORTS
    // Real host-state paths, not the portable buffer stand-in.
    p.clearRack();require(p.addModule(skl::GlitchNative,0),"Glitch missing");
    auto native=[&](int slot,int i){return p.apvts.getRawParameterValue(p.nativeId(slot,i))->load();};
    require(std::abs(skl::nativeReal(skl::nGlitchTrim,native(0,skl::nGlitchTrim))+1.3f)<1e-4f,"New Glitch trim");
    p.editNativeControl(0,skl::GlitchNative,skl::nGlitchState+7,1.f);p.editNativeControl(0,skl::GlitchNative,skl::nGlitchProbability+7,.37f);
    p.moveSlot(0,1,false);require(native(1,skl::nGlitchState+7)==1.f&&std::abs(native(1,skl::nGlitchProbability+7)-.37f)<1e-6f,"Pattern lost on move");
    p.undo();require(p.slotType(0)==skl::GlitchNative&&native(0,skl::nGlitchState+7)==1.f,"Pattern undo");
    juce::MemoryBlock nativeState;p.getStateInformation(nativeState);p.clearRack();p.setStateInformation(nativeState.getData(),int(nativeState.getSize()));
    require(p.slotType(0)==skl::GlitchNative&&std::abs(native(0,skl::nGlitchProbability+7)-.37f)<1e-6f,"Pattern host recall");
    const auto nativeStrip="NativeControlsRegression-"+juce::Uuid().toString();require(p.saveStrip(nativeStrip),"Native strip save");p.clearRack();const bool nativeLoaded=p.loadStrip(nativeStrip);p.deleteStrip(nativeStrip);require(nativeLoaded&&native(0,skl::nGlitchState+7)==1.f,"Pattern strip recall");
    auto oldNative=p.apvts.copyState();for(int i=oldNative.getNumChildren();--i>=0;)if(oldNative.getChild(i).getProperty("id").toString().contains("_native_"))oldNative.removeChild(i,nullptr);
    juce::MemoryBlock oldNativeState;juce::AudioProcessor::copyXmlToBinary(*oldNative.createXml(),oldNativeState);p.setStateInformation(oldNativeState.getData(),int(oldNativeState.getSize()));
    require(native(0,skl::nGlitchTrim)==skl::nativeDefault(skl::nGlitchTrim)&&native(0,skl::nGlitchProbability+7)==1.f,"Legacy Glitch state defaults");
    p.clearRack();require(p.addModule(skl::DelayNative,0),"Delay missing");p.editNativeControl(0,skl::DelayNative,skl::nDelayModel,.5f);p.serviceNative();
    juce::AudioBuffer<float> nativeAudio(2,257);juce::MidiBuffer nativeMidi;
    for(int i=0;i<12;++i){nativeAudio.clear();p.processBlock(nativeAudio,nativeMidi);p.serviceNative();}
    require(p.nativeDelayModel(0)==1,"Rack Modern model activation");
    p.editNativeControl(0,skl::DelayNative,skl::nDelayModel,1.f);p.serviceNative();
    for(int i=0;i<12;++i){nativeAudio.clear();p.processBlock(nativeAudio,nativeMidi);p.serviceNative();}
    require(p.nativeDelayModel(0)==2,"Rack Bank model activation");
    p.editNativeControl(0,skl::DelayNative,skl::nDelayModel,0.f);p.serviceNative();nativeAudio.clear();p.processBlock(nativeAudio,nativeMidi);require(p.nativeDelayModel(0)==0,"Rack Classic model activation");
    p.clearRack();require(p.addModule(skl::GlitchNative,0),"MIDI Glitch missing");set(p.knobId(0,0),.5f);set(p.knobId(0,5),1.f);set(p.nativeId(0,skl::nGlitchSource),.5f);set(p.nativeId(0,skl::nGlitchTrim),1.f);
    for(int i=0;i<32;++i)set(p.nativeId(0,skl::nGlitchState+i),0.f);
    for(int c=0;c<2;++c)for(int i=0;i<257;++i)nativeAudio.setSample(c,i,.2f);
    nativeMidi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(127)),128);p.processBlock(nativeAudio,nativeMidi);
    require(std::abs(nativeAudio.getSample(0,64)-.2f)<1e-6f,"MIDI processed before note-on");require(nativeAudio.getSample(0,256)<.19f,"MIDI note-on did not trigger gate");
#endif
    p.clearRack();require(p.addModule(skl::Tune,0),"Tune missing");
    require(std::abs(p.apvts.getRawParameterValue(p.knobId(0,0))->load()-.5f)<1e-6f&&skl::tuneReferenceHz(p.apvts.getRawParameterValue(p.knobId(0,5))->load())==440.f,"Tune defaults");
    // A saved normalized value originally represented 0..200 ms or +/-50 cents.
    const auto oldReference=skl::migrateTuneReference(.82f);
    auto legacyTuneState=p.apvts.copyState();legacyTuneState.removeProperty("tuneControlVersion",nullptr);
    legacyTuneState.getChildWithProperty("id",p.knobId(0,0)).setProperty("value",.125f,nullptr);
    legacyTuneState.getChildWithProperty("id",p.knobId(0,5)).setProperty("value",.82f,nullptr);
    juce::MemoryBlock legacyBinary;juce::AudioProcessor::copyXmlToBinary(*legacyTuneState.createXml(),legacyBinary);
    p.setStateInformation(legacyBinary.getData(),int(legacyBinary.getSize()));
    require(std::abs(p.apvts.getRawParameterValue(p.knobId(0,0))->load()-.75f)<1e-6f&&std::abs(p.apvts.getRawParameterValue(p.knobId(0,5))->load()-oldReference)<1e-6f,"Legacy Tune migration");
    juce::MemoryBlock migrated;p.getStateInformation(migrated);p.setStateInformation(migrated.getData(),int(migrated.getSize()));
    require(std::abs(p.apvts.getRawParameterValue(p.knobId(0,0))->load()-.75f)<1e-6f&&std::abs(p.apvts.getRawParameterValue(p.knobId(0,5))->load()-oldReference)<1e-6f,"Tune migration repeated on recall");
    const auto fixtureName="RetuneMigrationTest-"+juce::Uuid().toString();
    const auto strips=SkellierProcessor::stripsFolder();
    require(strips.createDirectory().wasOk(),"Cannot create strip test directory");
    const auto fixture=strips.getChildFile(fixtureName+".xml");
    require(fixture.replaceWithText("<RACK><SLOT i=\"0\" type=\"11\" k0=\"0.125\" k5=\"0.82\"/></RACK>"),"Cannot write legacy strip fixture");
    const bool loaded=p.loadStrip(fixtureName);p.deleteStrip(fixtureName);
    require(loaded,"Cannot load legacy strip fixture");
    require(std::abs(p.apvts.getRawParameterValue(p.knobId(0,0))->load()-.75f)<1e-6f&&std::abs(p.apvts.getRawParameterValue(p.knobId(0,5))->load()-oldReference)<1e-6f,"Legacy strip migration");
    set(p.humanizeId(0),.64f);set(p.knobId(0,5),.82f);set(p.knobId(0,1),.71f);set(p.knobId(0,2),.42f);
    p.moveSlot(0,1,false);require(std::abs(p.apvts.getRawParameterValue(p.humanizeId(1))->load()-.64f)<1e-6f,"Humanize lost on move");require(std::abs(p.apvts.getRawParameterValue(p.knobId(1,5))->load()-.82f)<1e-6f,"Detune lost on move");
    p.undo();require(std::abs(p.apvts.getRawParameterValue(p.humanizeId(0))->load()-.64f)<1e-6f,"Humanize lost on undo");
    juce::MemoryBlock tuneState;p.getStateInformation(tuneState);p.clearRack();p.setStateInformation(tuneState.getData(),int(tuneState.getSize()));
    require(std::abs(p.apvts.getRawParameterValue(p.humanizeId(0))->load()-.64f)<1e-6f,"Humanize lost on state recall");require(std::abs(p.apvts.getRawParameterValue(p.knobId(0,5))->load()-.82f)<1e-6f,"Detune lost on state recall");
    auto tuneOld=p.apvts.copyState();for(int i=tuneOld.getNumChildren();--i>=0;)if(tuneOld.getChild(i).getProperty("id").toString().endsWith("_tune_humanize"))tuneOld.removeChild(i,nullptr);
    auto tuneOldXml=tuneOld.createXml();juce::MemoryBlock tuneOldBinary;juce::AudioProcessor::copyXmlToBinary(*tuneOldXml,tuneOldBinary);p.setStateInformation(tuneOldBinary.getData(),int(tuneOldBinary.getSize()));
    require(p.apvts.getRawParameterValue(p.humanizeId(0))->load()==0,"Legacy Tune did not default to original processing");
    require(std::abs(p.apvts.getRawParameterValue(p.knobId(0,1))->load()-.71f)<1e-6f&&std::abs(p.apvts.getRawParameterValue(p.knobId(0,2))->load()-.42f)<1e-6f,"Legacy wet/amount changed");
    // Display-only enharmonic preference must not change the key parameter.
    set(p.knobId(0,3),1.f/11.f);p.tuneFlats.store(true);
    juce::MemoryBlock spelling;p.getStateInformation(spelling);p.tuneFlats.store(false);
    p.setStateInformation(spelling.getData(),int(spelling.getSize()));
    require(p.tuneFlats.load()&&std::abs(p.apvts.getRawParameterValue(p.knobId(0,3))->load()-1.f/11.f)<1e-6f,"Enharmonic preference or pitch changed on recall");
    auto noSpelling=p.apvts.copyState();noSpelling.removeProperty("tuneFlats",nullptr);auto noSpellingXml=noSpelling.createXml();juce::MemoryBlock noSpellingBinary;juce::AudioProcessor::copyXmlToBinary(*noSpellingXml,noSpellingBinary);
    p.setStateInformation(noSpellingBinary.getData(),int(noSpellingBinary.getSize()));require(!p.tuneFlats.load(),"Old session retained stale note spelling");
    // Module presets are explicit user actions and never replace the whole rack.
    for(int type:{skl::EchoUnified,skl::RoomUnified,skl::DriveUnified,skl::FastComp,skl::BusComp,skl::ProgramOpto,skl::SkellRubyQ,skl::Resonance,skl::AirUnified,skl::SkellMixHead,skl::FlangNative,skl::DelayNative,skl::GlitchNative}){
        if(!skl::importedAvailable(type))continue;
        p.clearRack();require(p.addModule(type,0)&&p.addModule(skl::Trim,1),"Preset modules missing");
        set(p.onId(0),0);set(p.knobId(1,0),.81f);p.artworkChoices[0].store(2);
        require(p.modulePresetNames(type).size()>=3,"Preset names missing");
        for(int j=0;j<p.modulePresetNames(type).size();++j){const float old=p.apvts.getRawParameterValue(p.knobId(0,0))->load();require(p.applyModulePreset(0,type,j),"Module preset not applied");
            require(p.slotType(0)==type&&!p.slotOn(0)&&p.artworkChoices[0].load()==2&&p.slotType(1)==skl::Trim&&std::abs(p.apvts.getRawParameterValue(p.knobId(1,0))->load()-.81f)<1e-6f,"Module preset changed unrelated state");
            for(int k=0;k<skl::info(type).numKnobs;++k){const float v=p.apvts.getRawParameterValue(p.knobId(0,k))->load();require(std::isfinite(v)&&v>=0&&v<=1,"Module preset value out of range");}
            p.undo();require(std::abs(p.apvts.getRawParameterValue(p.knobId(0,0))->load()-old)<1e-6f,"Module preset undo failed");}
        require(!p.applyModulePreset(0,skl::Trim,0)&&!p.applyModulePreset(0,type,p.modulePresetNames(type).size())&&!p.applyModulePreset(-1,type,0),"Stale or invalid preset accepted");
    }
    p.clearRack();require(p.addModule(skl::Resonance,0)&&p.addModule(skl::Resonance,1)&&p.addModule(skl::Trim,2),"Clipboard fixture");
    set(p.knobId(0,0),.83f);set(p.advancedId(0,skl::advMode),1);set(p.onId(1),0);p.artworkChoices[1].store(2);
    require(p.copySlotControls(0,skl::Resonance)&&p.canPasteSlotControls(1,skl::Resonance)&&!p.canPasteSlotControls(2,skl::Trim),"Clipboard type safety");
    require(p.pasteSlotControls(1,skl::Resonance)&&!p.slotOn(1)&&p.artworkChoices[1].load()==2&&p.apvts.getRawParameterValue(p.knobId(1,0))->load()==.83f&&p.apvts.getRawParameterValue(p.advancedId(1,skl::advMode))->load()==1,"Clipboard preserves receiving power/finish, transfers controls");
    p.undo();require(p.apvts.getRawParameterValue(p.advancedId(1,skl::advMode))->load()==0,"Clipboard undo");
    {auto other=std::make_unique<SkellierProcessor>();other->clearRack();
     require(other->copiedEffectType()==skl::Resonance&&other->pasteCopiedEffect(5,skl::Resonance),"Cross-instance clipboard insert");
     require(other->slotType(5)==skl::Resonance&&other->apvts.getRawParameterValue(other->knobId(5,0))->load()==.83f&&other->apvts.getRawParameterValue(other->advancedId(5,skl::advMode))->load()==1,"Cross-instance copied values");
     require(!other->pasteCopiedEffect(5,skl::Resonance)&&!other->pasteCopiedEffect(-1,skl::Resonance)&&!other->pasteCopiedEffect(6,skl::Trim),"No overwrite / invalid insert");
     other->undo();require(other->slotType(5)==skl::Empty&&p.slotType(0)==skl::Resonance,"Cross-instance undo isolation");}
    require(p.resetSlotControls(0,skl::Resonance)&&p.apvts.getRawParameterValue(p.advancedId(0,skl::advMode))->load()==0,"Reset effect controls");p.undo();require(p.apvts.getRawParameterValue(p.advancedId(0,skl::advMode))->load()==1,"Reset undo");
    require(p.toggleSlotPower(0,skl::Resonance)&&!p.slotOn(0),"Context power action");p.undo();require(p.slotOn(0),"Context power undo");
    p.applyFactory(0);require(p.matchingFactoryPreset()==0,"Factory preset identity");set(p.knobId(0,0),.42f);require(p.matchingFactoryPreset()==-1,"Edited preset should be custom");p.applyFactory(0);require(p.matchingFactoryPreset()==0,"Factory reload identity");
    p.applyFactory(7);set(p.knobId(1,5),.4f);require(p.matchingFactoryPreset()==-1,"Edited A4 reference must be custom");p.applyFactory(7);require(p.matchingFactoryPreset()==7,"A4 factory reload identity");
    require(p.numFactory()==21&&p.factoryName(0)=="Silk Lead"&&p.factoryName(3)=="Empty rack","Factory indices changed");
    for(int i=4;i<p.numFactory();++i){
        p.applyFactory(i);require(p.matchingFactoryPreset()==i,"Factory preset identity");if(i>=7){require(p.apvts.getRawParameterValue("output_guard")->load()>.5f,"Recording guard enabled");require(p.slotType(0)==skl::NoiseGateUnified&&p.slotOn(0)&&p.slotType(1)==skl::Tune&&!p.slotOn(1),"Recording front stages");require(p.rackLatency()==p.latencyOfTune()&&p.latencyOfTune()>0,"Recording Tune latency contract");}int occupied=0;for(int slot=0;slot<skl::kNumSlots;++slot)if(p.slotType(slot)!=skl::Empty)++occupied;
        require(occupied>=7,"Incomplete factory rack");juce::MemoryBlock state;p.getStateInformation(state);const int first=p.slotType(0);p.clearRack();p.setStateInformation(state.getData(),int(state.getSize()));require(p.slotType(0)==first&&p.matchingFactoryPreset()==i,"Factory rack recall");
    }
    // Existing serialized racks keep their exact old limiter input; only explicit
    // factory selection receives the new calibration. All IDs stay unchanged.
    {const float oldGains[]={11,11,1.8f,3,9,4.8f,0,9,7.5f,9.5f,8.2f,3.5f,3,5.5f},newGains[]={.4f,.4f,1.8f,3,.4f,3,0,3,3,3,3,3,3,3};
     for(int j=0;j<14;++j){p.applyFactory(7+j);int slot=-1;for(int s=0;s<skl::kNumSlots;++s)if(p.slotType(s)==skl::Limiter)slot=s;
        require(slot>=0,"Recording limiter missing");const auto id=p.knobId(slot,0);
        auto gain=[&]{return skl::toReal(skl::info(skl::Limiter).knobs[0],p.apvts.getRawParameterValue(id)->load());};
        const auto ceilingId=p.knobId(slot,1);auto ceiling=[&]{return skl::toReal(skl::info(skl::Limiter).knobs[1],p.apvts.getRawParameterValue(ceilingId)->load());};
        const bool headroom=j==0||j==1||j==4;const float factoryCeiling=headroom?-4.1f:(j<6?-1.5f:-3.f);
        require(std::abs(gain()-newGains[j])<1e-4f,"Factory recording gain");require(std::abs(ceiling()-factoryCeiling)<1e-4f,"Factory recording ceiling");
        set(id,skl::toNorm(skl::info(skl::Limiter).knobs[0],oldGains[j]));set(ceilingId,skl::toNorm(skl::info(skl::Limiter).knobs[1],j<6?-1.5f:-3.f));juce::MemoryBlock saved;p.getStateInformation(saved);
        p.applyFactory(7+j);p.setStateInformation(saved.getData(),int(saved.getSize()));require(std::abs(gain()-oldGains[j])<1e-4f,"Old recording session changed on recall");require(std::abs(ceiling()-(j<6?-1.5f:-3.f))<1e-4f,"Old limiter ceiling changed on recall");
        p.applyFactory(7+j);require(std::abs(gain()-newGains[j])<1e-4f,"Explicit factory recalibration");require(std::abs(ceiling()-factoryCeiling)<1e-4f,"Explicit factory headroom");
     }}
    p.applyFactory(7);const auto received=skellcore::world::makeMusicalTuning(9,1,432.5);
    require(p.applyReceivedTuning(1,received)&&!p.slotOn(1),"Receive tuning must preserve Tune power");
    require(std::abs(p.apvts.getRawParameterValue(p.knobId(1,3))->load()-9.f/11.f)<1e-6f&&p.apvts.getRawParameterValue(p.knobId(1,4))->load()==1.f,"Received root/scale");
    require(std::abs(skl::tuneReferenceHz(p.apvts.getRawParameterValue(p.knobId(1,5))->load())-432.5f)<.01f,"Received A4");
    set(p.knobId(1,3),2.f/11.f);p.serviceNative();require(std::abs(p.apvts.getRawParameterValue(p.knobId(1,3))->load()-2.f/11.f)<1e-6f,"Manual key overwritten");
    auto invalid=received;invalid.mask=1;require(!p.applyReceivedTuning(1,invalid)&&!p.applyReceivedTuning(0,received),"Invalid tuning accepted");
    require(p.acceptSkellKeyPacket(&received),"Automatic initial key");
    set(p.knobId(1,3),2.f/11.f);
    for(int j=0;j<20;++j)require(!p.acceptSkellKeyPacket(&received),"Repeated heartbeat consumed");
    require(std::abs(p.apvts.getRawParameterValue(p.knobId(1,3))->load()-2.f/11.f)<1e-6f,"Heartbeat overwrote manual key");
    const auto changed=skellcore::world::makeMusicalTuning(4,0,440.);
    require(!p.acceptSkellKeyPacket(&changed),"Manual override lost after sender key change");
    p.acceptSkellKeyPacket(nullptr);require(p.acceptSkellKeyPacket(&received),"New send session ignored");
    require(!p.slotOn(1),"Automatic key enabled Tune");
    auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory);
    auto rackFile=folder.getNonexistentChildFile("skelliere-test",".skellrack"),effectFile=folder.getNonexistentChildFile("skelliere-test",".skelleffect");
    p.applyFactory(7);require(p.saveRackPreset(rackFile)&&p.saveEffectPreset(0,skl::NoiseGateUnified,effectFile),"Preset export");
    const auto identity=p.rackPresetIdentity();const auto signature=p.rackPresetSignature();
    const auto checkIdentity=[&](const juce::String& id,float value,bool changes){
        auto* param=p.apvts.getParameter(id);const float before=param->getValue();
        param->setValueNotifyingHost(param->convertTo0to1(value));
        require((p.rackPresetIdentity()!=identity)==changes,"Compact identity change mismatch");
        require((p.rackPresetSignature()!=signature)==changes,"Portable XML change mismatch");
        param->setValueNotifyingHost(before);require(p.rackPresetIdentity()==identity,"Compact identity restore mismatch");
    };
    checkIdentity("in",-4.f,false);checkIdentity("out",-4.f,false);
    checkIdentity("output_guard",0.f,true);checkIdentity("recording_calibration",0.f,true);
    checkIdentity(p.knobId(0,0),.91f,true);checkIdentity(p.humanizeId(1),.73f,true);
    checkIdentity(p.advancedId(0,0),.93f,false);
    std::puts("Compact preset identity agrees with portable XML, including global and unused controls");
    set("output_guard",0.f);
    p.clearRack();require(p.loadRackPreset(rackFile)&&p.matchingFactoryPreset()==7&&p.apvts.getRawParameterValue("output_guard")->load()>.5f&&p.apvts.getRawParameterValue("recording_calibration")->load()>.5f,"Rack import roundtrip");
    set(p.knobId(0,0),.9f);require(!p.loadEffectPreset(1,skl::Tune,effectFile)&&p.loadEffectPreset(0,skl::NoiseGateUnified,effectFile)&&p.matchingFactoryPreset()==7,"Effect import roundtrip");
    rackFile.deleteFile();effectFile.deleteFile();
    p.clearRack(); // isolate the legacy choice test from extension-preset fixtures
    // Original normalized choice values must retain every legacy identity.
    auto* legacy=p.apvts.getParameter(p.typeId(0));
    auto* choices=dynamic_cast<juce::AudioParameterChoice*>(legacy);
    require(choices && choices->choices.size()==12 && choices->choices[1]=="Quad EQ" && choices->choices[11]=="Skelly Tune","Host legacy choice labels changed");
    for(int t=0;t<skl::kNumTypes;++t) { legacy->setValueNotifyingHost((float)t/11); require(p.slotType(0)==t,"Legacy choice automation remapped"); }
    p.clearRack();
    for(int type=skl::Tilt;type<skl::kNumRackTypes;++type) {
        if(!skl::importedAvailable(type)){require(!p.addModule(type,0),"Missing-source module exposed");continue;}
        p.clearRack(); require(p.addModule(type,0),"New module not selectable");
        require(p.slotType(0)==type,"New module selection lost");
        p.removeSlot(0); p.undo(); require(p.slotType(0)==type,"New module undo lost");
        p.redo(); require(p.slotType(0)==skl::Empty,"New module redo lost"); p.undo();
        p.copySnapshotToOther(); p.switchSnapshot(1); require(p.slotType(0)==type,"Snapshot lost extension");
        p.moveSlot(0,1,false); require(p.slotType(1)==type,"Move lost extension");
        juce::MemoryBlock state; p.getStateInformation(state); p.clearRack();
        p.setStateInformation(state.getData(),(int)state.getSize()); require(p.slotType(1)==type,"State lost extension");
        juce::AudioBuffer<float> b(2,63); juce::MidiBuffer midi;
        for(int c=0;c<2;++c) for(int i=0;i<63;++i) b.getWritePointer(c)[i]=.1f;
        p.processBlock(b,midi);
        for(int c=0;c<2;++c) for(int i=0;i<63;++i) require(std::isfinite(b.getSample(c,i)),"Production process invalid");
    }
    // Extra SSL controls travel with the slot, survive undo and state recall,
    // and default when loading an older 75-parameter session.
    p.clearRack();require(p.addModule(skl::SkellSSL,0),"Expanded SSL missing");
    for(int j=0;j<skl::kSslExtraCount;++j)set(p.sslId(0,j),.73f);
    p.moveSlot(0,1,false);for(int j=0;j<skl::kSslExtraCount;++j)require(std::abs(p.apvts.getRawParameterValue(p.sslId(1,j))->load()-.73f)<1e-6f,"SSL controls lost on move");
    p.undo();require(p.slotType(0)==skl::SkellSSL,"SSL undo lost type");for(int j=0;j<skl::kSslExtraCount;++j)require(std::abs(p.apvts.getRawParameterValue(p.sslId(0,j))->load()-.73f)<1e-6f,"SSL controls lost on undo");
    p.moveSlot(0,1,true);juce::MemoryBlock sslState;p.getStateInformation(sslState);p.clearRack();p.setStateInformation(sslState.getData(),int(sslState.getSize()));
    require(p.slotType(1)==skl::SkellSSL,"SSL copied state lost module");for(int j=0;j<skl::kSslExtraCount;++j)require(std::abs(p.apvts.getRawParameterValue(p.sslId(1,j))->load()-.73f)<1e-6f,"SSL controls lost on state recall");
    auto compactState=p.apvts.copyState();for(int i=compactState.getNumChildren();--i>=0;)if(compactState.getChild(i).getProperty("id").toString().contains("_ssl_"))compactState.removeChild(i,nullptr);
    auto compactXml=compactState.createXml();juce::MemoryBlock compactBinary;juce::AudioProcessor::copyXmlToBinary(*compactXml,compactBinary);p.setStateInformation(compactBinary.getData(),int(compactBinary.getSize()));
    require(p.slotType(1)==skl::SkellSSL,"Legacy SSL state lost type");for(int s=0;s<skl::kNumSlots;++s)for(int j=0;j<skl::kSslExtraCount;++j)require(std::abs(p.apvts.getRawParameterValue(p.sslId(s,j))->load()-skl::sslDefault(j))<1e-6f,"Missing SSL control retained stale value");
    p.clearRack();require(p.addModule(skl::Multiband,0),"Advanced Multiband missing");
    set(p.advancedId(0,skl::advMode),1);set(p.advancedId(0,skl::bandControl(0,0)),.27f);
    p.moveSlot(0,1,false);require(p.apvts.getRawParameterValue(p.advancedId(1,skl::advMode))->load()==1,"Advanced mode lost on move");
    p.undo();require(std::abs(p.apvts.getRawParameterValue(p.advancedId(0,skl::bandControl(0,0)))->load()-.27f)<1e-6f,"Advanced band lost on undo");
    p.moveSlot(0,1,true);juce::MemoryBlock advancedState;p.getStateInformation(advancedState);p.clearRack();p.setStateInformation(advancedState.getData(),int(advancedState.getSize()));
    require(p.apvts.getRawParameterValue(p.advancedId(1,skl::advMode))->load()==1,"Advanced state lost");
    auto previous=p.apvts.copyState();for(int i=previous.getNumChildren();--i>=0;)if(previous.getChild(i).getProperty("id").toString().contains("_adv_"))previous.removeChild(i,nullptr);
    auto previousXml=previous.createXml();juce::MemoryBlock previousBinary;juce::AudioProcessor::copyXmlToBinary(*previousXml,previousBinary);p.setStateInformation(previousBinary.getData(),int(previousBinary.getSize()));
    for(int i=0;i<skl::kAdvancedCount;++i)require(std::abs(p.apvts.getRawParameterValue(p.advancedId(1,i))->load()-skl::advancedDefault(i))<1e-6f,"Legacy state retained advanced setting");
    auto old=p.apvts.copyState();
    for(int i=old.getNumChildren();--i>=0;)
        if(old.getChild(i).getProperty("id").toString().endsWith("_extra")) old.removeChild(i,nullptr);
    auto xml=old.createXml(); juce::MemoryBlock oldState;
    juce::AudioProcessor::copyXmlToBinary(*xml,oldState);
    p.setStateInformation(oldState.getData(),(int)oldState.getSize());
    require(p.slotType(1)==skl::Empty,"Loading old state retained stale extension");
    for(int s=0;s<skl::kNumSlots;++s) require(p.apvts.getRawParameterValue(p.extraId(s))->load()==0,"Missing extension default was not zero");
    set(p.typeId(0),(float)skl::Eq); set(p.extraId(0),1);
    require(p.slotType(0)==skl::Eq,"Extension overrode legacy selection");
    // A real Jet meter must match the output of a unity-gain single-slot
    // rack, consume its peak once and clear on bypass/removal.
    for(int meterType:{skl::Flanger,skl::SkellMixHead,skl::SkellSSL,skl::SkellDope}){
    p.clearRack();require(p.addModule(meterType,0),"Peak-meter module not selectable");
    p.soloSlot.store(-1);set("in",0);set("out",0);set("bypass",0);set(p.onId(0),1);
    juce::AudioBuffer<float> jet(2,63);juce::MidiBuffer jetMidi;
    auto fillJet=[&]{for(int c=0;c<2;++c)for(int n=0;n<63;++n)
        jet.setSample(c,n,(meterType==skl::Flanger&&c==1?.29f:.15f)*std::sin(float(n)*.17f));};
    for(int block=0;block<64;++block){fillJet();p.processBlock(jet,jetMidi);}
    (void)p.takeJetPeak(0);
    fillJet();p.processBlock(jet,jetMidi);
    const float observed=p.takeJetPeak(0);
    const float expected=meterType==skl::Flanger?(std::max)(jet.getMagnitude(0,0,63),jet.getMagnitude(1,0,63)):jet.getMagnitude(0,63);
    require(observed>0.f&&std::abs(observed-expected)<.0001f,"Module peak differs from real post-effect output");
    require(p.takeJetPeak(0)==0.f,"Module meter did not consume peak");
    fillJet();p.processBlock(jet,jetMidi);set(p.onId(0),0);
    fillJet();p.processBlock(jet,jetMidi);
    require(p.takeJetPeak(0)==0.f,"Bypassed module retained stale peak");
    p.removeSlot(0);fillJet();p.processBlock(jet,jetMidi);
    require(p.takeJetPeak(0)==0.f,"Removed module retained stale peak");
    }
    // Bypass All skips every module, so a stored gain reduction must not be shown.
    p.clearRack();require(p.addModule(skl::Comp,0),"Opto not selectable");
    set(p.onId(0),1);set("bypass",0);set(p.knobId(0,0),0.f);set(p.knobId(0,1),1.f);   // lowest threshold, highest ratio (normalized)
    juce::AudioBuffer<float> loud(2,512);juce::MidiBuffer loudMidi;
    for(int block=0;block<200;++block){
        for(int c=0;c<2;++c)for(int n=0;n<512;++n)loud.setSample(c,n,.8f*std::sin(float(n)*.13f));
        p.processBlock(loud,loudMidi);
    }
    require(p.gainReduction(0)>1.f,"Opto test signal produced no gain reduction");
    set(p.onId(0),0);require(p.gainReduction(0)==0.f,"Disabled slot displayed stale gain reduction");
    set(p.onId(0),1);p.soloSlot.store(1);require(p.gainReduction(0)==0.f,"Solo-muted slot displayed stale gain reduction");
    p.soloSlot.store(-1);
    set("bypass",1);
    require(p.gainReduction(0)==0.f,"Bypass All displayed stale gain reduction");
    set("bypass",0);
    // Structural editing preserves finish and history; older strip XML remains accepted.
    p.clearRack();p.addModule(skl::Comp,0);p.addModule(skl::Eq,1);
    p.artworkChoices[0]=3;p.artworkChoices[1]=2;
    p.moveSlot(0,1,false);
    require(p.slotType(1)==skl::Comp&&p.artworkChoices[1]==3&&p.artworkChoices[0]==2,"Move did not carry finish");
    p.undo();require(p.slotType(0)==skl::Comp&&p.artworkChoices[0]==3,"Undo lost finish");
    p.redo();require(p.slotType(1)==skl::Comp&&p.artworkChoices[1]==3,"Redo lost finish");
    p.moveSlot(1,2,true);require(p.slotType(2)==skl::Comp&&p.artworkChoices[2]==3,"Duplicate lost finish");
    p.soloSlot.store(1);require(p.addModule(skl::Gate,1),"Insert failed");
    require(p.slotType(2)==skl::Comp&&p.artworkChoices[2]==3&&p.soloSlot.load()==2,"Insert did not move finish/solo");
    p.clearRack();for(int i=0;i<skl::kNumSlots;++i)require(p.addModule(skl::Trim,i),"Full rack setup failed");
    const int finalBay=skl::kNumSlots-1;const auto lastRevision=p.slotRevision(finalBay);const auto neighbourRevision=p.slotRevision(1);
    set(p.extraId(finalBay),skl::FastComp);require(p.slotRevision(finalBay)!=lastRevision&&p.slotRevision(1)==neighbourRevision,"Two-digit slot revision");set(p.extraId(finalBay),0);
    // All 21 crypts must actually process audio, not just exist in the editor.
    set("in",0);set("out",0);set("bypass",0);set("output_guard",0);
    for(int i=0;i<skl::kNumSlots;++i){require(p.slotType(i)==skl::Trim,"21-stage trim fixture");set(p.knobId(i,0),skl::toNorm(skl::info(skl::Trim).knobs[0],.5f));}
    {juce::AudioBuffer<float> a(2,257);juce::MidiBuffer midi;for(int b=0;b<32;++b){for(int c=0;c<2;++c)for(int n=0;n<257;++n)a.setSample(c,n,.1f);p.processBlock(a,midi);}
     const float expected=.1f*std::pow(10.f,(.5f*skl::kNumSlots)/20.f);require(std::abs(a.getSample(0,256)-expected)<.0005f&&std::abs(a.getSample(1,256)-expected)<.0005f,"All 21 crypts must contribute to signal");}
    // Real processor, final Crypt, including blocks larger than prepareToPlay.
    {juce::AudioBuffer<float> a(2,257);juce::MidiBuffer midi;const float expected=.1f*std::pow(10.f,(.5f*skl::kNumSlots)/20.f);
     p.monitorCrypt(finalBay);
     for(int b=0;b<48;++b){for(int c=0;c<2;++c)for(int n=0;n<257;++n)a.setSample(c,n,.1f);p.processBlock(a,midi);}
     skl::CryptLevelProbe::Result levels;
     require(p.readCryptLevels(levels)&&levels.slot==finalBay&&std::abs(levels.inDb+10.f)<.005f&&std::abs(levels.outDb-levels.inDb-.5f)<.005f,"Final crypt measured gain");
     require(std::abs(a.getSample(0,256)-expected)<.0005f,"Level monitor modified audio");
     p.monitorCrypt(0);require(!p.readCryptLevels(levels),"Previous crypt reading survived selection");
     p.monitorCrypt(-1);require(!p.readCryptLevels(levels),"Disabled probe still published");}
    auto expandedRackFile=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("skelliere-21",".skellrack");
    require(p.saveRackPreset(expandedRackFile),"Save 21-crypt rack");p.clearRack();require(p.loadRackPreset(expandedRackFile)&&p.slotType(finalBay)==skl::Trim,"Recall 21-crypt rack");
    auto previousFormat=juce::XmlDocument::parse(expandedRackFile.loadFileAsString());require(previousFormat!=nullptr,"Parse rack");
    while(previousFormat->getNumChildElements()>skl::kPreviousSlots)previousFormat->removeChildElement(previousFormat->getChildElement(skl::kPreviousSlots),true);
    require(expandedRackFile.replaceWithText(previousFormat->toString())&&p.loadRackPreset(expandedRackFile)&&p.slotType(11)==skl::Trim&&p.slotType(12)==skl::Empty&&p.slotType(finalBay)==skl::Empty,"Twelve-slot rack import clears new crypts");
    while(previousFormat->getNumChildElements()>8)previousFormat->removeChildElement(previousFormat->getChildElement(8),true);
    require(expandedRackFile.replaceWithText(previousFormat->toString())&&p.loadRackPreset(expandedRackFile)&&p.slotType(7)==skl::Trim&&p.slotType(finalBay)==skl::Empty,"Eight-bay import leaves new bays empty");
    expandedRackFile.deleteFile();for(int i=8;i<skl::kNumSlots;++i)require(p.addModule(skl::Trim,i),"Restore full rack");
    std::puts("21-crypt serial signal path and rack preset recall passed");
    require(!p.addModule(skl::Eq),"Full 21-crypt rack must reject append");
    juce::MemoryBlock expandedState;p.getStateInformation(expandedState);p.clearRack();p.setStateInformation(expandedState.getData(),int(expandedState.getSize()));require(p.slotType(finalBay)==skl::Trim,"Crypt 21 state recall");
    p.removeSlot(finalBay);p.undo();require(p.canRedo(),"Missing redo before failed copy");
    p.moveSlot(0,1,true);require(p.canRedo(),"Failed copy discarded redo history");
    p.redo();require(p.slotType(finalBay)==skl::Empty,"Redo after failed copy failed");
    // Per-instance artwork must survive editor recreation and session save.
    auto otherStorage=std::make_unique<SkellierProcessor>();auto& other=*otherStorage; p.artworkChoices[0]=3;
    require(other.artworkChoices[0]==1,"Artwork leaked between instances");
    juce::MemoryBlock state; p.getStateInformation(state); p.artworkChoices[0]=0;
    p.setStateInformation(state.getData(),(int)state.getSize()); require(p.artworkChoices[0]==3,"Artwork state lost");
#if !SKELLIERE_NATIVE_IMPORTS
    // Identical processing with display telemetry enabled and disabled.
    p.releaseResources();
    {auto storageA=std::make_unique<SkellierProcessor>(),storageB=std::make_unique<SkellierProcessor>();auto& a=*storageA;auto& b=*storageB;for(auto* q:{&a,&b}){q->prepareToPlay(48000,7);require(q->addModule(skl::DeEsserUnified,0)&&q->addModule(skl::StereoUnified,1)&&q->addModule(skl::LevelUnified,2),"Identity telemetry rack");}
    b.addIdentityViewer();juce::AudioBuffer<float> x(2,63),y(2,63);juce::MidiBuffer midi;
    for(int block=0;block<100;++block){for(int c=0;c<2;++c)for(int n=0;n<63;++n)x.setSample(c,n,(c==0?.17f:-.29f)*std::sin(float(block*63+n)*.81f));y.makeCopyOf(x);a.processBlock(x,midi);b.processBlock(y,midi);for(int c=0;c<2;++c)for(int n=0;n<63;++n)require(x.getSample(c,n)==y.getSample(c,n),"Telemetry changed audio");}
    skl::ui::IdentitySignalFrame frame;require(b.readIdentitySignal(0,skl::DeEsserUnified,0,frame),"Missing real pre-effect spectrum frame");require(b.readIdentitySignal(1,skl::StereoUnified,0,frame),"Missing real post-effect stereo frame");require(!a.readIdentitySignal(0,skl::DeEsserUnified,0,frame),"Closed editor collected signal");require(b.takeJetPeak(2)>0.f,"Missing level meter signal");
    b.removeIdentityViewer();b.processBlock(y,midi);require(!b.readIdentitySignal(1,skl::StereoUnified,0,frame),"Closed editor retained signal");a.releaseResources();b.releaseResources();}
    std::puts("Identity telemetry: bit-exact viewer parity, real frames and closed-editor clearing passed");
#endif

}
