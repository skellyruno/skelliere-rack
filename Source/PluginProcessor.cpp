#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "RackPresets.h"
#include <cstdlib>
#include <unordered_map>
#include <SkellCore/LocalTuningBus.h>

using namespace skl;

// ------------------------------------------------------------------ factory racks
// Preset definitions are shared with the portable audio regression.


juce::StringArray SkellierProcessor::modulePresetNames(int type){juce::StringArray names;for(const auto& p:rackModulePresets(type))names.add(p.name);return names;}
bool SkellierProcessor::applyModulePreset(int slot,int expectedType,int preset){
    if(slot<0||slot>=kNumSlots||slotType(slot)!=expectedType)return false;
    const auto& list=rackModulePresets(expectedType);if(preset<0||preset>=int(list.size()))return false;
    const auto& values=list[size_t(preset)].values;const auto& m=info(expectedType);if(int(values.size())!=m.numKnobs)return false;
    pushUndo();for(int k=0;k<m.numKnobs;++k)setParam(knobId(slot,k),toNorm(m.knobs[k],values[size_t(k)]));return true;
}

int SkellierProcessor::matchingFactoryPreset() const {
    const auto& list=factory();
    auto close=[](float a,float b){return std::isfinite(a)&&std::abs(a-b)<1e-5f;};
    for(int index=0;index<int(list.size());++index){const auto& preset=list[size_t(index)];bool match=true;
        // Compare inexpensive type/power first. Only a matching layout needs
        // detailed parameter checks, at a low UI polling rate.
        for(int slot=0;slot<kNumSlots;++slot){const int t=slot<int(preset.slots.size())?preset.slots[size_t(slot)].type:Empty;if(slotType(slot)!=t||(t!=Empty&&slotOn(slot)!=preset.slots[size_t(slot)].on)){match=false;break;}}
        if(!match)continue;
        for(int slot=0;slot<int(preset.slots.size())&&match;++slot){const auto& fs=preset.slots[size_t(slot)];const int t=fs.type;if(t==Empty)continue;
            float want[kMaxKnobs]{};for(int j=0;j<kMaxKnobs;++j)want[j]=j<info(t).numKnobs?defaultNorm(t,j):.5f;
            for(const auto& kv:fs.set)want[kv.first]=toNorm(info(t).knobs[kv.first],kv.second);
            for(int j=0;j<info(t).numKnobs;++j)match&=close(kRaw[slot][j]->load(std::memory_order_relaxed),want[j]);
            match&=close(cryptMix(slot),1.f)&&close(cryptGain(slot),0.f)&&!externalKey(slot)&&compCharacter(slot)==0&&!resonancePrecision(slot)&&!echoRightFirst(slot);
            if(t==Tune)match&=close(humanizeRaw[slot]->load(std::memory_order_relaxed),0)&&close(kRaw[slot][5]->load(std::memory_order_relaxed),.5f);
            if(t==SkellSSL)for(int j=0;j<kSslExtraCount;++j)match&=close(sslRaw[slot][j]->load(std::memory_order_relaxed),sslDefault(j));
            if(hasAdvancedEngine(t))for(int j=0;j<kAdvancedCount;++j)match&=close(advancedRaw[slot][j]->load(std::memory_order_relaxed),advancedDefault(j));
            if(importedType(t))for(int j=0;j<kNativeControlCount;++j)match&=close(nativeRaw[slot][j]->load(std::memory_order_relaxed),nativeDefault(j));
        }
        if(match)return index;
    }
    return -1;
}

int SkellierProcessor::numFactory() { return (int) factory().size(); }
juce::String SkellierProcessor::factoryName(int i) { return factory()[(size_t) juce::jlimit(0, numFactory() - 1, i)].name; }

// ------------------------------------------------------------------ parameters
namespace {
struct CanonicalBoolParam final : juce::RangedAudioParameter {
    CanonicalBoolParam(const juce::ParameterID& idToUse, const juce::String& nameToUse, bool def)
        : juce::RangedAudioParameter(idToUse, nameToUse),
          value(def ? 1.0f : 0.0f),
          valueDefault(def ? 1.0f : 0.0f) {}

    bool get() const noexcept { return value.load(std::memory_order_relaxed) >= 0.5f; }
    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }
    float getValue() const override { return value.load(std::memory_order_relaxed) >= 0.5f ? 1.0f : 0.0f; }
    void setValue(float newValue) override {
        value.store(std::isfinite(newValue) && newValue >= 0.5f ? 1.0f : 0.0f, std::memory_order_relaxed);
    }
    float getDefaultValue() const override { return valueDefault; }
    int getNumSteps() const override { return 2; }
    bool isDiscrete() const override { return true; }
    bool isBoolean() const override { return true; }
    juce::String getText(float v, int) const override { return (std::isfinite(v) && v >= 0.5f) ? "On" : "Off"; }
    float getValueForText(const juce::String& text) const override {
        const auto lower = text.trim().toLowerCase();
        if (lower == "on" || lower == "yes" || lower == "true") return 1.0f;
        if (lower == "off" || lower == "no" || lower == "false") return 0.0f;
        return text.getIntValue() != 0 ? 1.0f : 0.0f;
    }

    const juce::NormalisableRange<float> range { 0.0f, 1.0f, 1.0f };
    std::atomic<float> value;
    const float valueDefault;
};
} // namespace
juce::AudioProcessorValueTreeState::ParameterLayout SkellierProcessor::createLayout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<AudioParameterFloat>(ParameterID{"in", 1}, "Input", NormalisableRange<float>(-24.0f, 12.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<AudioParameterFloat>(ParameterID{"out", 1}, "Output", NormalisableRange<float>(-24.0f, 12.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<CanonicalBoolParam>(ParameterID{"bypass", 1}, "Bypass All", false));
    StringArray names;
    for (int t = 0; t < kNumTypes; ++t) names.add(info(t).name);
    auto appendSlots=[&](int begin,int end){
    for (int s = begin; s < end; ++s) {
        const String slot = String::charToString((juce_wchar) ('A' + s));
        layout.add(std::make_unique<AudioParameterChoice>(ParameterID{typeId(s), 1}, "Slot " + slot + " Module", names, 0));
        layout.add(std::make_unique<CanonicalBoolParam>(ParameterID{onId(s), 1}, "Slot " + slot + " On", true));
        for (int k = 0; k < kMaxKnobs; ++k)
            layout.add(std::make_unique<AudioParameterFloat>(ParameterID{knobId(s, k), 1}, "Slot " + slot + " Knob " + String(k + 1),
                                                             NormalisableRange<float>(0.0f, 1.0f, 0.0f), 0.5f));
    }
    // Append extension parameters after every legacy parameter. An integer range
    // keeps extension automation stable when more effects are assigned later.
    for (int s = begin; s < end; ++s)
        layout.add(std::make_unique<AudioParameterInt>(ParameterID{extraId(s), 1},
            "Slot " + String(s + 1) + " Extra Effect", 0, 127, 0));
    for(int slot=begin;slot<end;++slot)for(int i=0;i<kSslExtraCount;++i){
        const auto& c=sslControl(i);
        layout.add(std::make_unique<AudioParameterFloat>(ParameterID{sslId(slot,i),1},
            "Slot "+String(slot+1)+" SSL "+c.id,NormalisableRange<float>(0.f,1.f,0.f),sslDefault(i)));
    }
    // Append, never reorder the original 243 host parameters. Engine defaults to legacy.
    for(int slot=begin;slot<end;++slot)for(int i=0;i<kAdvancedCount;++i){
        const auto k=advancedSpec(i);juce::String name="Slot "+juce::String(slot+1)+" Advanced ";
        if(i>=advCross&&i<advBand)name+="Crossover "+juce::String(i-advCross+1);
        else if(i>=advBand&&i<advFloating)name+="Band "+juce::String((i-advBand)/7+1)+" "+k.label;
        else if(i>=advFloating&&i<advVoice)name+="Floating "+juce::String((i-advFloating)/2+1)+" "+k.label;
        else if(i>=advVoice)name+="Voice "+juce::String((i-advVoice)/4+1)+" "+k.label;
        else name+=k.label;
        layout.add(std::make_unique<AudioParameterFloat>(ParameterID{advancedId(slot,i),1},name,NormalisableRange<float>(0.f,1.f,k.steps>1?1.f:0.f),advancedDefault(i)));
    }
    // Append after existing advanced parameters; preserve host IDs and order.
    for(int s=begin;s<end;++s)layout.add(std::make_unique<AudioParameterFloat>(ParameterID{humanizeId(s),1},"Slot "+String(s+1)+" Tune Humanize",NormalisableRange<float>(0.f,1.f,0.f),0.f));
    // Dedicated, append-only native controls; never change old knob IDs.
    for(int slot=begin;slot<end;++slot)for(int i=0;i<kNativeControlCount;++i){
        const auto spec=nativeSpec(i);auto name="Slot "+String(slot+1)+" Native "+spec.label;
        if(i>=nGlitchState)name+=" "+String((i>=nGlitchProbability?i-nGlitchProbability:i-nGlitchState)+1);
        layout.add(std::make_unique<AudioParameterFloat>(ParameterID{nativeId(slot,i),1},name,NormalisableRange<float>(0.f,1.f,spec.steps>1?1.f/float(spec.steps-1):0.f),nativeDefault(i)));
    }
    };
    appendSlots(0,kPreviousSlots);
    layout.add(std::make_unique<CanonicalBoolParam>(ParameterID{"output_guard",1}, "Output Peak Guard", false));
    // Append after every existing parameter, including the output guard.
    layout.add(std::make_unique<CanonicalBoolParam>(ParameterID{"recording_calibration",1}, "Recording Calibration", false));
    // New banks follow the entire previous host parameter list.
    appendSlots(kPreviousSlots,kNumSlots);
    for(int s=0;s<kNumSlots;++s){
        layout.add(std::make_unique<AudioParameterFloat>(ParameterID{cryptMixId(s),1},"Crypt "+String(s+1)+" Mix",NormalisableRange<float>(0.f,1.f,.01f),1.f));
        layout.add(std::make_unique<AudioParameterFloat>(ParameterID{cryptGainId(s),1},"Crypt "+String(s+1)+" Gain",NormalisableRange<float>(-24.f,12.f,.1f),0.f));
    }
    for(int s=0;s<kNumSlots;++s)layout.add(std::make_unique<CanonicalBoolParam>(ParameterID{cryptKeyId(s),1},"Crypt "+String(s+1)+" External Key",false));
    for(int s=0;s<kNumSlots;++s){
        layout.add(std::make_unique<AudioParameterChoice>(ParameterID{compCharacterId(s),1},"Crypt "+String(s+1)+" Compressor Character",StringArray{"Balanced","Peak Control","Smooth Leveling"},0));
        layout.add(std::make_unique<CanonicalBoolParam>(ParameterID{resonancePrecisionId(s),1},"Crypt "+String(s+1)+" Resonance Precision",false));
    }
    for(int s=0;s<kNumSlots;++s)layout.add(std::make_unique<CanonicalBoolParam>(ParameterID{echoRightFirstId(s),1},"Crypt "+String(s+1)+" Echo Right First",false));
    return layout;
}

SkellierProcessor::SkellierProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "SKELLIERE", createLayout()) {
    for (int s = 0; s < kNumSlots; ++s) {
        keyRaw[s]=apvts.getRawParameterValue(cryptKeyId(s));characterRaw[s]=apvts.getRawParameterValue(compCharacterId(s));precisionRaw[s]=apvts.getRawParameterValue(resonancePrecisionId(s));echoRightRaw[s]=apvts.getRawParameterValue(echoRightFirstId(s));
        mixRaw[s]=apvts.getRawParameterValue(cryptMixId(s));gainRaw[s]=apvts.getRawParameterValue(cryptGainId(s));
        bandSolo[s].store(-1);artworkChoices[s].store(1);nativeModel[s].store(-1);
        typeRaw[s] = apvts.getRawParameterValue(typeId(s));
        extraRaw[s] = apvts.getRawParameterValue(extraId(s));
        onRaw[s] = apvts.getRawParameterValue(onId(s));
        for (int k = 0; k < kMaxKnobs; ++k) kRaw[s][k] = apvts.getRawParameterValue(knobId(s, k));
        for(int i=0;i<kSslExtraCount;++i)sslRaw[s][i]=apvts.getRawParameterValue(sslId(s,i));
        for(int i=0;i<kAdvancedCount;++i)advancedRaw[s][i]=apvts.getRawParameterValue(advancedId(s,i));
        humanizeRaw[s]=apvts.getRawParameterValue(humanizeId(s));
        for(int i=0;i<kNativeControlCount;++i)nativeRaw[s][i]=apvts.getRawParameterValue(nativeId(s,i));
        lastType[s] = -1;
        apvts.addParameterListener(typeId(s), this);
        apvts.addParameterListener(extraId(s), this);
    }
    inRaw = apvts.getRawParameterValue("in");
    outRaw = apvts.getRawParameterValue("out");
    bypassRaw = apvts.getRawParameterValue("bypass");
    guardRaw = apvts.getRawParameterValue("output_guard");
    calibrationRaw = apvts.getRawParameterValue("recording_calibration");
    // Load user's preferred window size so new projects/instances remember it.
    {
        const auto prefs = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getChildFile("Skell Audio").getChildFile("Skelliere Rack").getChildFile("ui-scale.cfg");
        if (prefs.existsAsFile()) {
            const float z = prefs.loadFileAsString().trim().getFloatValue();
            if (std::isfinite(z) && z >= 0.60f && z <= 1.5f)
                editorScale.store(z, std::memory_order_relaxed);
        }
    }
    // New sessions start with empty APVTS slots. Saved states still override defaults.
    undoStack.clear(); redoStack.clear();
}

SkellierProcessor::~SkellierProcessor() {
    stopTimer();
    std::lock_guard<std::mutex> lock(nativeMutex);
    latencyUpdater.cancelPendingUpdate();
    for (int s = 0; s < kNumSlots; ++s) { apvts.removeParameterListener(typeId(s), this); apvts.removeParameterListener(extraId(s), this); }
}

float SkellierProcessor::advancedBandReduction(int slot,int band) const noexcept {
    if(slot<0||slot>=kNumSlots||slotType(slot)!=Multiband||!slotOn(slot)||bypassRaw->load()>.5f||!soloAllows(slot))return 0;
    if(band<0||band>=8||meterType[size_t(slot)].load(std::memory_order_acquire)!=Multiband)return 0;
    return bandReduction[size_t(slot)][size_t(band)].load(std::memory_order_relaxed);
}

float SkellierProcessor::takeExciterResidualPeak(int slot) noexcept {
    if(slot<0||slot>=kNumSlots)return 0;
    const float peak=exciterPeak[size_t(slot)].exchange(0.f,std::memory_order_relaxed);
    if(slotType(slot)!=Exciter||!slotOn(slot)||bypassRaw->load()>.5f||advancedRaw[slot][advMode]->load()<.5f||!soloAllows(slot))return 0;
    return peak;
}

void SkellierProcessor::parameterChanged(const juce::String& id, float) {
    // Only type/extra parameters register this listener. No string allocation,
    // locking or audio processing in this identity notification.
    int s=0,i=1;while(id[i]>='0'&&id[i]<='9'){s=s*10+int(id[i])-'0';++i;if(s>=kNumSlots)break;}if(i>1&&id[i]=='_'&&s>=0&&s<kNumSlots)slotRevisions[size_t(s)].fetch_add(1,std::memory_order_release);
    latencyUpdater.triggerAsyncUpdate();
}

bool SkellierProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    const auto in = l.getMainInputChannelSet();
    const auto key=l.getChannelSet(true,1);
    if(!key.isDisabled()&&key!=juce::AudioChannelSet::mono()&&key!=juce::AudioChannelSet::stereo())return false;
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo()) && in == l.getMainOutputChannelSet();
}

// ------------------------------------------------------------------ audio
skl::ModuleBase* SkellierProcessor::moduleFor(int slot, int type, int tuneSlot) const {
    if (type <= 0 || type >= kNumRackTypes) return nullptr;
    if (type == Tune) return slot == tuneSlot ? tuneModule.get() : nullptr;   // a second Tune slot stays silent
    return modsLive[size_t(slot)][size_t(type)].load(std::memory_order_acquire);
}

void SkellierProcessor::clearMeterTelemetry() noexcept {
    cryptProbe.reset();spectrum.reset();
    for(int s=0;s<kNumSlots;++s)identitySignals[s].reset();
    for(int s=0;s<kNumSlots;++s){meterType[size_t(s)].store(Empty,std::memory_order_release);rackReduction[size_t(s)].store(0,std::memory_order_relaxed);for(auto& b:bandReduction[size_t(s)])b.store(0,std::memory_order_relaxed);jetPeak[size_t(s)].store(0,std::memory_order_relaxed);exciterPeak[size_t(s)].store(0,std::memory_order_relaxed);}
}
void SkellierProcessor::releasePreparedStorage(){
    // Host lifecycle: processing is stopped before prepare/release. Clear atomic
    // pointers before destroying owned module objects.
    prepared=false;inputLearn.cancel();clearMeterTelemetry();
    for(int s=0;s<kNumSlots;++s){
        lazyNeedAlloc[size_t(s)].store(false,std::memory_order_release);
        for(int t=0;t<kNumRackTypes;++t)modsLive[size_t(s)][size_t(t)].store(nullptr,std::memory_order_release);
    }
    for(auto& slot:mods)for(auto& module:slot)module.reset();
    tuneModule.reset();bypassDelay=LatencyAlignedBypass{};
    for(auto& b:cryptBlends)b=CryptBlend{};
    for(auto& v:nativeModel)v.store(-1,std::memory_order_relaxed);
    for(auto& v:nativeBlocked)v.store(false,std::memory_order_relaxed);
}
void SkellierProcessor::releaseResources(){stopTimer();std::lock_guard<std::mutex> lock(nativeMutex);releasePreparedStorage();}
void SkellierProcessor::editNativeControl(int slot,int effect,int control,float value){
    if(slot<0||slot>=kNumSlots||slotType(slot)!=effect||!hasNativePanel(effect)||control<0||control>=kNativeControlCount||!std::isfinite(value))return;
    pushUndo();if(auto* param=apvts.getParameter(nativeId(slot,control))){param->beginChangeGesture();setParam(nativeId(slot,control),std::clamp(value,0.f,1.f));param->endChangeGesture();}
}
void SkellierProcessor::triggerNativeGlitch(int slot) noexcept {if(slot>=0&&slot<kNumSlots&&slotType(slot)==GlitchNative)glitchTrigger[size_t(slot)].store(true,std::memory_order_release);}
bool SkellierProcessor::acceptsMidi() const {return SKELLIERE_NATIVE_IMPORTS!=0;}
NativeValues SkellierProcessor::nativeDisplayValues(int slot) const noexcept {
    auto v=nativeDefaults();if(slot>=0&&slot<kNumSlots)for(int i=0;i<kNativeControlCount;++i)v[i]=nativeRaw[slot][i]->load(std::memory_order_relaxed);return v;
}
int SkellierProcessor::nativeDelayModel(int slot) const noexcept {return slot>=0&&slot<kNumSlots?nativeModel[size_t(slot)].load(std::memory_order_relaxed):-1;}
bool SkellierProcessor::nativeDelayBlocked(int slot) const noexcept {return slot>=0&&slot<kNumSlots&&nativeBlocked[size_t(slot)].load(std::memory_order_relaxed);}
void SkellierProcessor::serviceNative(){std::unique_lock<std::mutex> lock(nativeMutex,std::try_to_lock);if(lock.owns_lock()&&prepared)serviceNativeLocked();}
void SkellierProcessor::serviceNativeLocked(){
#if SKELLIERE_NATIVE_IMPORTS
    for(int s=0;s<kNumSlots;++s){auto* m=static_cast<NativeDelayRack*>(mods[s][DelayNative].get());if(!m)continue;
        NativeValues ext{};for(int j=0;j<kNativeControlCount;++j)ext[j]=nativeRaw[s][j]->load(std::memory_order_relaxed);
        float k[kMaxKnobs]{};for(int j=0;j<kMaxKnobs;++j)k[j]=kRaw[s][j]->load(std::memory_order_relaxed);
        const bool selected=slotType(s)==DelayNative;
        const bool ok=m->service(ext,k,selected);
        nativeBlocked[size_t(s)].store(selected&&!ok,std::memory_order_relaxed);
    }
#endif
}
void SkellierProcessor::serviceSkellay() { serviceLazyModules(); }
void SkellierProcessor::serviceSkellayIfNeeded() { serviceLazyModulesIfNeeded(); }
void SkellierProcessor::serviceSkellayLocked() { serviceLazyModulesLocked(); }
void SkellierProcessor::ensureSlotModuleLocked(int s, int t) {
    if (s < 0 || s >= kNumSlots || t <= Empty || t >= kNumRackTypes || t == Tune) return;
    if (auto* existing = mods[s][t].get()) {
        if (t == Skellay) static_cast<SkellayRack*>(existing)->ensureAllocated();
        return;
    }
    SlotDelayArena arena;
    auto m = makeModule(t);
    if (t == Skellay) static_cast<SkellayRack*>(m.get())->setLazyPrepare(false);
    {
        SlotDelayPreparation scope(arena);
        m->prepare(sampleRate_, maxBlock, preparedChannels_);
    }
    arena.storage->shrink_to_fit();
    const int lat = m->latency();
    if (lat > typeLatency[size_t(t)].load(std::memory_order_relaxed))
        typeLatency[size_t(t)].store(lat, std::memory_order_relaxed);
    auto* raw = m.get();
    mods[s][t] = std::move(m);
    modsLive[size_t(s)][size_t(t)].store(raw, std::memory_order_release);
}
void SkellierProcessor::serviceLazyModules() {
    if (!prepared.load(std::memory_order_acquire)) return;
    std::lock_guard<std::mutex> lock(nativeMutex);
    serviceLazyModulesLocked();
}
void SkellierProcessor::serviceLazyModulesIfNeeded() {
    if (!prepared.load(std::memory_order_acquire)) return;
    std::unique_lock<std::mutex> lock(nativeMutex, std::try_to_lock);
    if (!lock.owns_lock() || !prepared.load(std::memory_order_acquire)) return;
    serviceLazyModulesLocked();
}
void SkellierProcessor::serviceLazyModulesLocked() {
    if (!prepared.load(std::memory_order_acquire)) return;
    for (int s = 0; s < kNumSlots; ++s) {
        lazyNeedAlloc[size_t(s)].store(false, std::memory_order_release);
        const int t = slotType(s);
        if (t > Empty && t < kNumRackTypes && t != Tune)
            ensureSlotModuleLocked(s, t);
    }
}
void SkellierProcessor::prepareToPlay(double sr, int samplesPerBlock) {
    stopTimer();std::lock_guard<std::mutex> lock(nativeMutex);
    releasePreparedStorage(); // avoid overlapping old/new high-rate allocations
#if SKELLIERE_NATIVE_IMPORTS
    auto delayBudget=std::make_shared<native_delay::RackBudget>();
#endif
    sampleRate_ = std::isfinite(sr) && sr > 1000.0 ? sr : 48000.0;
    graphTop.store(float(std::min(16000.,std::clamp(sampleRate_,8000.,384000.)*.4)),std::memory_order_relaxed);
    graphRate.store(float(std::clamp(sampleRate_,8000.,384000.)),std::memory_order_relaxed);
    maxBlock = juce::jmax(1, samplesPerBlock);
    preparedChannels_ = juce::jlimit(1, 2, getMainBusNumInputChannels());
    const int ch = preparedChannels_;
    for (auto& v : typeLatency) v.store(0, std::memory_order_relaxed);
    tuneModule = makeModule(Tune);
    tuneModule->prepare(sampleRate_, maxBlock, ch);
    typeLatency[Tune].store(tuneModule->latency(), std::memory_order_relaxed);
    // Probe latency once for the 4 non-Tune latency-bearing modules instead of eagerly
    // allocating all 21 x 56 = 1,176 modules (cuts prepareToPlay / FL Undo lag dramatically).
    for (int t : {SkellDemon, SkellMixHead, ClipUnified, LookaheadLimit}) {
        if (t > Empty && t < kNumRackTypes) {
            SlotDelayArena arena;
            auto probe = makeModule(t);
            { SlotDelayPreparation scope(arena); probe->prepare(sampleRate_, maxBlock, ch); }
            typeLatency[size_t(t)].store(probe->latency(), std::memory_order_relaxed);
        }
    }
#if SKELLIERE_NATIVE_IMPORTS
    for (int s = 0; s < kNumSlots; ++s) {
        SlotDelayArena arena;
        auto m = makeModule(DelayNative);
        static_cast<NativeDelayRack*>(m.get())->setBudget(delayBudget);
        { SlotDelayPreparation scope(arena); m->prepare(sampleRate_, maxBlock, ch); }
        arena.storage->shrink_to_fit();
        auto* raw = m.get();
        mods[s][DelayNative] = std::move(m);
        modsLive[size_t(s)][DelayNative].store(raw, std::memory_order_release);
    }
#endif
    int maxModuleLatency=0;for(int t=1;t<kNumRackTypes;++t)if(t!=Tune)maxModuleLatency=std::max(maxModuleLatency,typeLatency[size_t(t)].load());
    bypassDelay.prepare(tuneModule->latency()+kNumSlots*maxModuleLatency);
    for(auto& b:cryptBlends)b.prepare(sampleRate_,maxBlock,std::max(maxModuleLatency,tuneModule->latency()));
    for (int s = 0; s < kNumSlots; ++s) {lastType[s] = -1;jetPeak[static_cast<size_t>(s)].store(0,std::memory_order_relaxed);exciterPeak[size_t(s)].store(0,std::memory_order_relaxed);}
    outputGuard.prepare(sampleRate_);
    inputLearn.prepare(sampleRate_);
    recordingCalibration.prepare(sampleRate_);calibrationOutput.resize(size_t(maxBlock));
    seenCalibrationEpoch=calibrationEpoch.load(std::memory_order_acquire);
    inputGain.reset(sampleRate_, .020); outputGain.reset(sampleRate_, .020);
    inputGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(inRaw->load()));
    outputGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(outRaw->load()));
    for(auto& v:nativeModel)v.store(-1,std::memory_order_relaxed);
    prepared = true;
    serviceLazyModulesLocked();
#if SKELLIERE_NATIVE_IMPORTS
    serviceNativeLocked();
#endif
    startTimerHz(10);
    updateLatency();
}

void SkellierProcessor::updateLatency() {
    setLatencySamples(rackLatency());
}

int SkellierProcessor::latencyOfTune() const {
    for (int s = 0; s < kNumSlots; ++s)
        if (slotType(s) == Tune) return typeLatency[Tune].load(std::memory_order_relaxed);
    return 0;
}

int SkellierProcessor::rackLatency() const {
    int latency=latencyOfTune();
    for(int s=0;s<kNumSlots;++s){const auto t=slotType(s);if(t!=Tune&&t>0&&t<kNumRackTypes)latency+=typeLatency[size_t(t)].load(std::memory_order_relaxed);}
    return latency;
}

void SkellierProcessor::processBlock(juce::AudioBuffer<float>& hostBuffer, juce::MidiBuffer& midi) {
#if !SKELLIERE_NATIVE_IMPORTS
    juce::ignoreUnused(midi);
#endif
    juce::ScopedNoDenormals noDenormals;
    // The host buffer may include the auxiliary input after the main channels.
    // Never trim, bypass-delay or process that auxiliary input as rack audio.
    auto buffer=getBusBuffer(hostBuffer,false,0);
    const int total = buffer.getNumSamples(), ch = buffer.getNumChannels();
    const int offset=getChannelIndexInProcessBlockBuffer(true,1,0),keyChannels=getChannelCountOfBus(true,1);
    const float* keyL=keyChannels>0&&offset>=0&&hostBuffer.getNumChannels()>offset?hostBuffer.getReadPointer(offset):nullptr;
    const float* keyR=keyChannels>1&&offset>=0&&hostBuffer.getNumChannels()>offset+1?hostBuffer.getReadPointer(offset+1):nullptr;
    if (!prepared.load(std::memory_order_acquire) || total <= 0 || ch < 1) return;

    const float inDbRaw = inRaw->load(), outDbRaw = outRaw->load();
    const float inG = juce::Decibels::decibelsToGain(juce::jlimit(-24.0f, 12.0f, std::isfinite(inDbRaw) ? inDbRaw : 0.0f));
    const float outG = juce::Decibels::decibelsToGain(juce::jlimit(-24.0f, 12.0f, std::isfinite(outDbRaw) ? outDbRaw : 0.0f));
    const bool bypass = bypassRaw->load() > 0.5f;
    // One coherent type and enable snapshot for audio routing, bypass delay and meters.
    int tuneSlot=-1,latency=0;int types[kNumSlots];bool slotOnNow[kNumSlots];
    for(int s=0;s<kNumSlots;++s){const int t=types[s]=slotType(s);slotOnNow[s]=onRaw[s]->load()>0.5f;if(t==Tune){if(tuneSlot<0){tuneSlot=s;latency+=typeLatency[Tune].load(std::memory_order_relaxed);}}else if(t>0&&t<kNumRackTypes)latency+=typeLatency[size_t(t)].load(std::memory_order_relaxed);}
    // Advance the untouched input's shadow delay for *both* modes. JUCE's reported
    // latency remains the same when the user toggles Bypass All, avoiding a dry
    // timing jump relative to other tracks when a Tune module is present.
    const auto stereoPeak=[&](){return buffer.getMagnitude(0,total);};
    const float rawPeak = bypass ? stereoPeak() : 0.f;
    inputLearn.observe(buffer.getReadPointer(0),ch>1?buffer.getReadPointer(1):nullptr,total);
    bypassDelay.process(buffer, latency, bypass);
    const auto epoch=calibrationEpoch.load(std::memory_order_acquire);
    if(epoch!=seenCalibrationEpoch){recordingCalibration.reset();seenCalibrationEpoch=epoch;}
    if (bypass) {
        recordingCalibration.reset();outputGuard.reset();
        for(auto& b:cryptBlends)b.reset();
        clearMeterTelemetry();
        inPeak.store(juce::jmax(inPeak.load(), rawPeak));
        outPeak.store(juce::jmax(outPeak.load(), stereoPeak()));
        return;
    }

    inputGain.setTargetValue(inG); outputGain.setTargetValue(outG);
    float calibratedInputPeak=0.f;

    double bpm=120.,ppq=0.;int sigNum=4,sigDen=4;bool validPpq=false;
    if(auto* ph=getPlayHead())if(auto pos=ph->getPosition()){
        if(auto value=pos->getBpm())bpm=*value;
        if(auto value=pos->getPpqPosition()){ppq=*value;validPpq=pos->getIsPlaying()&&std::isfinite(ppq);}
        if(auto value=pos->getTimeSignature()){sigNum=value->numerator;sigDen=value->denominator;}
    }
    bpm=std::clamp(std::isfinite(bpm)?bpm:120.,30.,300.);
    const bool hasSolo = anySolo();
    const bool calibrate=calibrationRaw->load(std::memory_order_relaxed)>.5f&&!hasSolo;
    float measuredJet[kNumSlots]{},measuredExciter[kNumSlots]{};
    const bool identityOpen=identityViewers.load(std::memory_order_relaxed)>0;
    const auto probeToken=cryptProbe.request();
    const int probeSlot=CryptLevelProbe::slot(probeToken);
    const auto probeRevision=slotRevision(probeSlot);
    CryptEnergy probeIn,probeOut;
    const bool spectral=probeSlot>=0&&monitoringSpectrum();
    if(spectral&&slotOn(probeSlot)&&soloAllows(probeSlot)&&types[probeSlot]!=Empty)spectrum.begin(probeToken,probeRevision,sampleRate_);else spectrum.reset();
    // Scope covers every module path, including sample-accurate Glitch MIDI.
    struct ProbeScope {
        juce::AudioBuffer<float>& audio;CryptEnergy* output;CryptSpectrum* spectral;
        ProbeScope(juce::AudioBuffer<float>& b,CryptEnergy* in,CryptEnergy* out,CryptSpectrum* sp):audio(b),output(out),spectral(sp){if(in)in->add(b.getReadPointer(0),b.getNumChannels()>1?b.getReadPointer(1):nullptr,b.getNumSamples());}
        ~ProbeScope(){if(output)output->add(audio.getReadPointer(0),audio.getNumChannels()>1?audio.getReadPointer(1):nullptr,audio.getNumSamples());if(spectral)spectral->feed(audio.getReadPointer(0),audio.getNumChannels()>1?audio.getReadPointer(1):nullptr,audio.getNumSamples());}
    };

    for (int start = 0; start < total; start += maxBlock) {
        const int len = juce::jmin(maxBlock, total - start);
        juce::AudioBuffer<float> chunk(buffer.getArrayOfWritePointers(), ch, start, len);
        // Match the per-sample portable reference, even if the host gives us
        // more samples than prepareToPlay promised. Scratch was preallocated.
        auto* calL=chunk.getWritePointer(0);auto* calR=ch>1?chunk.getWritePointer(1):nullptr;
        const bool useCalibration=calibrate||!recordingCalibration.idle();
        // Avoid running the smoother per sample once manual gain has settled.
        if(!useCalibration&&!inputGain.isSmoothing()){
            const float manual=inputGain.getCurrentValue();
            if(manual!=1.f)chunk.applyGain(manual);
        }else for(int i=0;i<len;++i){
            const float manual=inputGain.getNextValue();
            calL[i]*=manual;if(calR)calR[i]*=manual;
            if(useCalibration){
                const float gain=recordingCalibration.input(calL[i],calR?calR[i]:calL[i],calibrate);
                if(gain!=1.f){calL[i]*=gain;if(calR)calR[i]*=gain;}
                calibrationOutput[size_t(i)]=recordingCalibration.output();
            }
        }
        calibratedInputPeak=std::max(calibratedInputPeak,chunk.getMagnitude(0,len));
        for (int s = 0; s < kNumSlots; ++s) {
            const int type = types[s];
            if (type != lastType[s]) {
                identitySignals[s].reset();cryptBlends[s].reset();
                if(type==LevelUnified||lastType[s]==LevelUnified)jetPeak[size_t(s)].store(0.f,std::memory_order_relaxed);
#if SKELLIERE_NATIVE_IMPORTS
                if(lastType[s]==DelayNative){if(auto* nd=static_cast<NativeDelayRack*>(modsLive[size_t(s)][DelayNative].load(std::memory_order_acquire)))nd->leaveSlot();nativeModel[size_t(s)].store(-1,std::memory_order_relaxed);}
                if(type!=GlitchNative)glitchTrigger[size_t(s)].store(false,std::memory_order_relaxed);
                const bool alreadyPrepared=type==DelayNative;
                if(type==DelayNative&&lastType[s]!=-1){if(auto* nd=static_cast<NativeDelayRack*>(modsLive[size_t(s)][DelayNative].load(std::memory_order_acquire)))nd->activateSlot();}
#else
                const bool alreadyPrepared=false;
#endif
                if (auto* mReady = moduleFor(s, type, tuneSlot)) {
                    lastType[s] = type;
                    if (!alreadyPrepared) mReady->reset();
                } else if (type == Empty || type == Tune) {
                    lastType[s] = type;
                }
            }
#if SKELLIERE_NATIVE_IMPORTS
            if(type!=DelayNative){if(auto* nd=static_cast<NativeDelayRack*>(modsLive[size_t(s)][DelayNative].load(std::memory_order_acquire)))nd->drain(len);}
#endif
            auto* m = moduleFor(s, type, tuneSlot);
            if (m == nullptr) {
                if (type > Empty && type < kNumRackTypes && type != Tune) {
                    lazyNeedAlloc[size_t(s)].store(true, std::memory_order_release);
                    const int waitLat = typeLatency[size_t(type)].load(std::memory_order_relaxed);
                    if (waitLat > 0) {
                        // active=true with wet=0.f keeps CryptBlend on the latency-aligned dry tap;
                        // leaving lastType[s] unset ensures cryptBlends[s].reset() runs when m arrives.
                        auto& blend = cryptBlends[s];
                        blend.begin(chunk.getReadPointer(0), ch > 1 ? chunk.getReadPointer(1) : nullptr, len, waitLat, 0.f, 0.f, true);
                        blend.finish(chunk.getWritePointer(0), ch > 1 ? chunk.getWritePointer(1) : nullptr, len);
                    }
                }
                continue;
            }
            float k[kMaxKnobs];
            for (int i = 0; i < kMaxKnobs; ++i) k[i] = kRaw[s][i]->load();
            const bool active=slotOnNow[s] && soloAllows(s);
            const bool monitor=active&&s==probeSlot;
            ProbeScope probe(chunk,monitor?&probeIn:nullptr,monitor?&probeOut:nullptr,monitor&&spectral?&spectrum:nullptr);
            auto& blend=cryptBlends[s];blend.begin(chunk.getReadPointer(0),ch>1?chunk.getReadPointer(1):nullptr,len,m->latency(),cryptMix(s),cryptGain(s),active);
            // Finish even on the MIDI-triggered Glitch early continue.
            struct BlendScope {CryptBlend& blend;juce::AudioBuffer<float>& b;
                ~BlendScope(){blend.finish(b.getWritePointer(0),b.getNumChannels()>1?b.getWritePointer(1):nullptr,b.getNumSamples());}
            } blendScope{blend,chunk};
            if(type==SkellSSL){std::array<float,kSslExtraCount> ext{};for(int j=0;j<kSslExtraCount;++j)ext[j]=sslRaw[s][j]->load(std::memory_order_relaxed);static_cast<RecoveredSSL*>(m)->setExtended(ext);}
            if(hasAdvancedEngine(type)){AdvancedValues ext{};for(int j=0;j<kAdvancedCount;++j)ext[j]=advancedRaw[s][j]->load(std::memory_order_relaxed);static_cast<AdvancedRackModule*>(m)->setExtended(ext,bandSolo[size_t(s)].load(std::memory_order_relaxed));}
            if(type==Tune){auto* tune=static_cast<skl::SkellyTune*>(m);tune->setHumanize(humanizeRaw[s]->load(std::memory_order_relaxed));tune->setReferenceA(tuneReferenceHz(k[5]));}
            if(type==EchoUnified||type==DelayNative||type==Skellay)m->setTempo(bpm);
            if(type==GlitchNative)m->setTransport(bpm,ppq+double(start)*bpm/(60.*sampleRate_),sigNum,sigDen,validPpq);
#if SKELLIERE_NATIVE_IMPORTS
            if(type==GlitchNative||type==DelayNative){
                NativeValues ext{};for(int j=0;j<kNativeControlCount;++j)ext[j]=nativeRaw[s][j]->load(std::memory_order_relaxed);
                if(type==DelayNative)static_cast<NativeDelayRack*>(m)->setExtended(ext);
                else {
                    auto* g=static_cast<NativeGlitchRack*>(m);g->setExtended(ext);
                    const int source=int(nativeReal(nGlitchSource,ext[nGlitchSource]));
                    if(glitchTrigger[size_t(s)].exchange(false,std::memory_order_acq_rel)&&source==2)g->trigger();
                    if(source==1){
                        // Audio buffer slices split exactly at MIDI note-on sample positions.
                        int cursor=0;for(const auto e:midi){const int at=e.samplePosition-start;if(at<0)continue;if(at>=len)break;
                            if(e.numBytes<3||!e.data||(e.data[0]&0xf0U)!=0x90U||e.data[2]==0)continue;
                            if(at>cursor){juce::AudioBuffer<float> part(chunk.getArrayOfWritePointers(),ch,cursor,at-cursor);g->process(part,k,active);}
                            g->trigger(e.data[2]/127.f,e.data[1]&0x7f);cursor=at;
                        }
                        if(cursor<len){juce::AudioBuffer<float> part(chunk.getArrayOfWritePointers(),ch,cursor,len-cursor);g->process(part,k,active);}continue;
                    }
                }
            }
#endif
            if(identityOpen&&active&&type==DeEsserUnified)identitySignals[s].feed(chunk.getReadPointer(0),ch==2?chunk.getReadPointer(1):nullptr,len,float(sampleRate_),type,slotRevision(s));
            if(type==VocalComp){auto* compressor=static_cast<VocalCompressor*>(m);compressor->setCharacter(compCharacter(s));
                if(externalKey(s)&&keyL)compressor->processKeyed(chunk,k,active,keyL+start,keyR?keyR+start:nullptr);else compressor->process(chunk,k,active);
            }else if(type==Resonance){auto* soother=static_cast<AdvancedRackModule*>(m);soother->setResonancePrecision(resonancePrecision(s));soother->processKeyed(chunk,k,active,externalKey(s)&&keyL?keyL+start:nullptr,externalKey(s)&&keyL&&keyR?keyR+start:nullptr);
            }else if(type==Multiband&&externalKey(s)&&keyL){static_cast<AdvancedRackModule*>(m)->processKeyed(chunk,k,active,keyL+start,keyR?keyR+start:nullptr);
            }else if(type==EchoUnified){auto* echo=static_cast<ConsolidatedModule*>(m);echo->setEchoRightFirst(echoRightFirst(s));echo->processKeyed(chunk,k,active,externalKey(s)&&keyL?keyL+start:nullptr,externalKey(s)&&keyL&&keyR?keyR+start:nullptr);
            }else if((type==RoomUnified||type==DynamicEQ)&&externalKey(s)&&keyL){static_cast<ConsolidatedModule*>(m)->processKeyed(chunk,k,active,keyL+start,keyR?keyR+start:nullptr);
            }else if((type==SmartGate||type==NoiseGateUnified)&&externalKey(s)&&keyL){static_cast<SmartGateModule*>(m)->processKeyed(chunk,k,active,keyL+start,keyR?keyR+start:nullptr);
            }else m->process(chunk,k,active);
            if(identityOpen&&active&&type==StereoUnified)identitySignals[s].feed(chunk.getReadPointer(0),ch==2?chunk.getReadPointer(1):nullptr,len,float(sampleRate_),type,slotRevision(s));
            else if(!identityOpen||!active||type!=DeEsserUnified)identitySignals[s].reset();
            if(identityOpen&&active&&type==LevelUnified)measuredJet[s]=std::max(measuredJet[s],chunk.getMagnitude(0,len));
            if(type==Exciter){const float peak=static_cast<AdvancedRackModule*>(m)->takeResidualPeak();if(active)measuredExciter[s]=std::max(measuredExciter[s],peak);}
#if SKELLIERE_NATIVE_IMPORTS
            if(type==DelayNative)nativeModel[size_t(s)].store(static_cast<NativeDelayRack*>(m)->renderedModel(),std::memory_order_relaxed);
#endif
            // Real post-effect peak telemetry for Jet, MixHead and SSL Strip. No audio changes,
            // allocations or locking; the existing buffer is read once.
            if(hasOutputPeak(type)&&active)measuredJet[s]=juce::jmax(measuredJet[s],chunk.getMagnitude(0,len));
        }
        if(useCalibration)for(int i=0;i<len;++i)if(calibrationOutput[size_t(i)]!=1.f){
            calL[i]*=calibrationOutput[size_t(i)];if(calR)calR[i]*=calibrationOutput[size_t(i)];
        }
    }
    if(probeSlot>=0&&slotRevision(probeSlot)==probeRevision)cryptProbe.finish(probeToken,probeRevision,sampleRate_,probeIn,probeOut);
    else {cryptProbe.reset();spectrum.reset();}
    inPeak.store(juce::jmax(inPeak.load(),calibratedInputPeak));

    for(int s=0;s<kNumSlots;++s) {
        const int t=types[s];const bool live=slotOnNow[s]&&soloAllows(s);
        auto* measured=live&&t!=Tune?moduleFor(s,t,tuneSlot):nullptr;
        if(meterType[size_t(s)].load(std::memory_order_relaxed)!=t)meterType[size_t(s)].store(Empty,std::memory_order_release);
        rackReduction[size_t(s)].store(measured?sane(measured->meter()):0.f,std::memory_order_relaxed);
        if(t==Multiband)for(int j=0;j<8;++j)bandReduction[size_t(s)][size_t(j)].store(measured?static_cast<AdvancedRackModule*>(measured)->bandReduction(j):0.f,std::memory_order_relaxed);
        meterType[size_t(s)].store(t,std::memory_order_release);
        auto& residual=exciterPeak[size_t(s)];
        if(types[s]!=Exciter||!slotOnNow[s]||advancedRaw[s][advMode]->load()<.5f||!soloAllows(s))residual.store(0,std::memory_order_relaxed);
        else {auto old=residual.load(std::memory_order_relaxed);for(int attempt=0;attempt<2&&measuredExciter[s]>old;++attempt)if(residual.compare_exchange_strong(old,measuredExciter[s],std::memory_order_relaxed))break;}
        if((!hasOutputPeak(types[s]) && !(identityOpen&&types[s]==LevelUnified)) || !slotOnNow[s] || !soloAllows(s))
            jetPeak[static_cast<size_t>(s)].store(0,std::memory_order_relaxed);
        else {
            auto& peak=jetPeak[static_cast<size_t>(s)];
            auto old=peak.load(std::memory_order_relaxed);
            // Single writer, single exchange reader: do not lose a peak
            // while the UI consumes the preceding one.
            // At most two attempts; the UI may consume the peak between
            // load and CAS. Audio never waits for the reader.
            for(int attempt=0;attempt<2&&measuredJet[s]>old;++attempt)
                if(peak.compare_exchange_strong(old,measuredJet[s],std::memory_order_relaxed))break;
        }
    }
    auto* left=buffer.getWritePointer(0);auto* right=ch>1?buffer.getWritePointer(1):nullptr;
    if(!outputGain.isSmoothing()){
        const float gain=outputGain.getCurrentValue();
        if(gain!=1.f)buffer.applyGain(gain);
    }else for(int i=0;i<total;++i) {
        const float gain=outputGain.getNextValue();
        left[i]*=gain;if(right)right[i]*=gain;
    }
    const bool protect=guardRaw->load(std::memory_order_relaxed)>.5f;
    outputGuard.processBlock(left,right,total,protect);
    outPeak.store(juce::jmax(outPeak.load(), stereoPeak()));
}

// ------------------------------------------------------------------ reading
int SkellierProcessor::slotType(int s) const {
    s = juce::jlimit(0, kNumSlots - 1, s);
    return resolveRackType(typeRaw[s]->load(), extraRaw[s]->load());
}
bool SkellierProcessor::slotOn(int s) const { return onRaw[juce::jlimit(0, kNumSlots - 1, s)]->load() > 0.5f; }
float SkellierProcessor::gainReduction(int s) const {
    // Bypass All returns from processBlock before any module runs, so each module
    // keeps its last stored reduction. Never present that stale value as live.
    if(bypassRaw->load()>.5f||!slotOn(s)||!soloAllows(s))return 0.f;
    const int t = slotType(s);
    if(s<0||s>=kNumSlots||t==Tune||t<=0||meterType[size_t(s)].load(std::memory_order_acquire)!=t)return 0.f;
    return rackReduction[size_t(s)].load(std::memory_order_relaxed);
}

// ------------------------------------------------------------------ editing (message thread)
bool SkellierProcessor::applyInputLearn(skl::RecordingLevelLearn::Result result) {
    const int tenths=inputLearn.consume(result);
    if(tenths<0)return false;
    pushUndo(true);
    // Set auto OFF and invalidate its learned state before publishing the
    // fixed manual gain. Same existing host parameters, no extra DSP stage.
    auto* autoParam=apvts.getParameter("recording_calibration");
    autoParam->beginChangeGesture();setParam("recording_calibration",0.f);autoParam->endChangeGesture();
    calibrationEpoch.fetch_add(1,std::memory_order_release);
    auto* inputParam=apvts.getParameter("in");
    inputParam->beginChangeGesture();setParam("in",float(tenths)*.1f);inputParam->endChangeGesture();
    return true;
}

bool SkellierProcessor::setCryptBalance(int s,int expectedType,float mix,float db){
    if(s<0||s>=kNumSlots||expectedType==Empty||slotType(s)!=expectedType||!std::isfinite(mix)||!std::isfinite(db))return false;
    mix=std::clamp(mix,0.f,1.f);db=std::clamp(db,-24.f,12.f);
    if(mix==cryptMix(s)&&db==cryptGain(s))return true;
    pushUndo();for(auto pair:{std::make_pair(cryptMixId(s),mix),std::make_pair(cryptGainId(s),db)}){
        auto* p=apvts.getParameter(pair.first);p->beginChangeGesture();setParam(pair.first,pair.second);p->endChangeGesture();
    }return true;
}
bool SkellierProcessor::setExternalKey(int s,int expectedType,bool enabled) {
    if(s<0||s>=kNumSlots||!supportsExternalKey(expectedType)||slotType(s)!=expectedType)return false;
    if(externalKey(s)==enabled)return true;
    pushUndo();auto* param=apvts.getParameter(cryptKeyId(s));param->beginChangeGesture();setParam(cryptKeyId(s),enabled?1.f:0.f);param->endChangeGesture();return true;
}
bool SkellierProcessor::setEchoRightFirst(int s,int expectedType,bool enabled){
    if(s<0||s>=kNumSlots||expectedType!=EchoUnified||slotType(s)!=expectedType)return false;
    if(echoRightFirst(s)==enabled)return true;
    pushUndo();auto* param=apvts.getParameter(echoRightFirstId(s));param->beginChangeGesture();setParam(echoRightFirstId(s),enabled?1.f:0.f);param->endChangeGesture();return true;
}
bool SkellierProcessor::setCompCharacter(int s,int expectedType,int choice){
    if(s<0||s>=kNumSlots||expectedType!=VocalComp||slotType(s)!=expectedType||choice<0||choice>2)return false;
    if(compCharacter(s)==choice)return true;
    pushUndo();auto* param=apvts.getParameter(compCharacterId(s));param->beginChangeGesture();setParam(compCharacterId(s),float(choice));param->endChangeGesture();return true;
}
bool SkellierProcessor::setResonanceEngine(int s,int expectedType,int choice){
    if(s<0||s>=kNumSlots||expectedType!=Resonance||slotType(s)!=expectedType||choice<0||choice>2)return false;
    if((advancedRaw[s][advMode]->load()>=.5f)==(choice!=0)&&resonancePrecision(s)==(choice==2))return true;
    pushUndo();for(auto pair:{std::make_pair(advancedId(s,advMode),choice?1.f:0.f),std::make_pair(resonancePrecisionId(s),choice==2?1.f:0.f)}){auto* param=apvts.getParameter(pair.first);param->beginChangeGesture();setParam(pair.first,pair.second);param->endChangeGesture();}return true;
}
void SkellierProcessor::setParam(const juce::String& id, float realValue) {
    if (auto* p = apvts.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(realValue));
}

SkellierProcessor::SlotValues SkellierProcessor::readSlot(int s) const {
    SlotValues v; v.type = slotType(s); v.on = slotOn(s);v.mix=cryptMix(s);v.gain=cryptGain(s);v.externalKey=externalKey(s);v.compCharacter=compCharacter(s);v.resonancePrecision=resonancePrecision(s);v.echoRightFirst=echoRightFirst(s);
    v.artwork=artworkChoices[static_cast<size_t>(s)].load();
    for (int k = 0; k < kMaxKnobs; ++k) v.k[k] = kRaw[s][k]->load();
    for(int i=0;i<kSslExtraCount;++i)v.ssl[i]=sslRaw[s][i]->load();
    for(int i=0;i<kAdvancedCount;++i)v.advanced[i]=advancedRaw[s][i]->load(std::memory_order_relaxed);
    v.humanize=humanizeRaw[s]->load(std::memory_order_relaxed);
    for(int i=0;i<kNativeControlCount;++i)v.native[i]=nativeRaw[s][i]->load(std::memory_order_relaxed);
    return v;
}

void SkellierProcessor::writeSlot(int s, const SlotValues& v) {
    const auto cur = readSlot(s);
    const bool sameKnobs = std::equal(cur.k, cur.k + kMaxKnobs, v.k);
    const bool sameSsl = cur.ssl == v.ssl;
    const bool sameAdv = cur.advanced == v.advanced;
    const bool sameNative = cur.native == v.native;
    const bool sameArt = v.artwork < 0 || cur.artwork == juce::jlimit(0, 3, v.artwork);
    if (cur.type == v.type && cur.on == v.on && cur.mix == v.mix && cur.gain == v.gain
        && cur.externalKey == v.externalKey && cur.compCharacter == v.compCharacter
        && cur.resonancePrecision == v.resonancePrecision && cur.echoRightFirst == v.echoRightFirst
        && cur.humanize == v.humanize && sameKnobs && sameSsl && sameAdv && sameNative && sameArt)
        return;
    slotRevisions[size_t(s)].fetch_add(1,std::memory_order_release);
    auto setIfChanged = [&](const juce::String& id, std::atomic<float>* raw, float value) {
        if (!raw || std::fabs(raw->load(std::memory_order_relaxed) - value) > 1e-6f)
            setParam(id, value);
    };
    const bool typeChanged = cur.type != v.type;
    // Switch the slot off only while changing type or rewriting active DSP parameters.
    const bool needMute = cur.on && (typeChanged || !sameKnobs || !sameSsl || !sameAdv || !sameNative
        || cur.humanize != v.humanize || cur.compCharacter != v.compCharacter
        || cur.resonancePrecision != v.resonancePrecision || cur.echoRightFirst != v.echoRightFirst
        || cur.externalKey != v.externalKey);
    if (needMute) setParam(onId(s), 0.0f);
    setIfChanged(cryptMixId(s), mixRaw[s], v.mix);
    setIfChanged(cryptGainId(s), gainRaw[s], v.gain);
    setIfChanged(cryptKeyId(s), keyRaw[s], v.externalKey?1.f:0.f);
    setIfChanged(compCharacterId(s), characterRaw[s], float(v.compCharacter));
    setIfChanged(resonancePrecisionId(s), precisionRaw[s], v.resonancePrecision?1.f:0.f);
    setIfChanged(echoRightFirstId(s), echoRightRaw[s], v.echoRightFirst?1.f:0.f);
    for (int k = 0; k < kMaxKnobs; ++k) setIfChanged(knobId(s, k), kRaw[s][k], v.k[k]);
    for(int i=0;i<kSslExtraCount;++i) setIfChanged(sslId(s,i), sslRaw[s][i], v.ssl[i]);
    for(int i=0;i<kAdvancedCount;++i) setIfChanged(advancedId(s,i), advancedRaw[s][i], v.advanced[i]);
    setIfChanged(humanizeId(s), humanizeRaw[s], v.humanize);
    for(int i=0;i<kNativeControlCount;++i) setIfChanged(nativeId(s,i), nativeRaw[s][i], v.native[i]);
    glitchTrigger[size_t(s)].store(false,std::memory_order_relaxed);
    bandSolo[size_t(s)].store(-1,std::memory_order_relaxed);
    if (typeChanged) {
        if (cur.type >= kNumTypes || v.type >= kNumTypes) setIfChanged(extraId(s), extraRaw[s], 0.0f);
        setIfChanged(typeId(s), typeRaw[s], v.type < kNumTypes ? (float) v.type : 0.0f);
        if (v.type >= kNumTypes) setIfChanged(extraId(s), extraRaw[s], (float) (v.type - kNumTypes + 1));
        if (v.type > Empty && v.type != Tune) serviceLazyModules();
        updateLatency();
    }
    if(v.artwork>=0)artworkChoices[static_cast<size_t>(s)].store(juce::jlimit(0,3,v.artwork));
    if (needMute || cur.on != v.on) setParam(onId(s), v.on ? 1.0f : 0.0f);
}

void SkellierProcessor::writeEmpty(int s) {
    SlotValues v; v.type = Empty; v.on = true;
    writeSlot(s, v);
}

void SkellierProcessor::pushUndo(bool includeInput) {
    undoStack.push_back(captureRack(includeInput, true));
    if (undoStack.size() > 50) undoStack.erase(undoStack.begin());
    redoStack.clear();
}

bool SkellierProcessor::addModule(int type, int slot) {
    if (type <= 0 || type >= kNumRackTypes || !importedAvailable(type)) return false;
    int target = slot;
    if (target < 0 || target >= kNumSlots) {
        target = -1;
        for (int s = 0; s < kNumSlots; ++s) if (slotType(s) == Empty) { target = s; break; }
        if (target < 0) return false;
    } else if (slotType(target) != Empty) {
        // Make room: find an empty slot to the right and shift everything between one place right.
        int empty = -1;
        for (int s = target + 1; s < kNumSlots; ++s) if (slotType(s) == Empty) { empty = s; break; }
        if (empty < 0) return false;
        pushUndo();
        for (int s = empty; s > target; --s) writeSlot(s, readSlot(s - 1));
        uint32_t m = soloMask.load(std::memory_order_relaxed), next = 0;
        for (int i = 0; i < kNumSlots; ++i) if (m & (1u << unsigned(i))) {
            const int ni = (i >= target && i < empty) ? i + 1 : i;
            if (ni < kNumSlots) next |= (1u << unsigned(ni));
        }
        setSoloMask(next);
        SlotValues v; v.type = type;
        if(type==GlitchNative)v.native[nGlitchTrim]=(24.f-1.3f)/24.f;
        for (int k = 0; k < kMaxKnobs; ++k) v.k[k] = k < info(type).numKnobs ? defaultNorm(type, k) : 0.5f;
        writeSlot(target, v);
        return true;
    }
    pushUndo();
    SlotValues v; v.type = type;
        if(type==GlitchNative)v.native[nGlitchTrim]=(24.f-1.3f)/24.f;
    for (int k = 0; k < kMaxKnobs; ++k) v.k[k] = k < info(type).numKnobs ? defaultNorm(type, k) : 0.5f;
    writeSlot(target, v);
    return true;
}

bool SkellierProcessor::replaceModule(int type,int slot){
    if(slot<0||slot>=kNumSlots||slotType(slot)==Empty||type<=Empty||type>=kNumRackTypes||!importedAvailable(type))return false;
    SlotValues v;v.type=type;
    if(type==GlitchNative)v.native[nGlitchTrim]=(24.f-1.3f)/24.f;
    for(int k=0;k<kMaxKnobs;++k)v.k[k]=k<info(type).numKnobs?defaultNorm(type,k):.5f;
    pushUndo();writeSlot(slot,v);return true;
}
bool SkellierProcessor::resetSlotControls(int slot,int expectedType){
    if(slot<0||slot>=kNumSlots||expectedType<=Empty||slotType(slot)!=expectedType||!importedAvailable(expectedType))return false;
    const auto current=readSlot(slot);SlotValues defaults;defaults.type=expectedType;defaults.on=current.on;defaults.artwork=current.artwork;
    for(int k=0;k<kMaxKnobs;++k)defaults.k[k]=k<info(expectedType).numKnobs?defaultNorm(expectedType,k):.5f;
    if(expectedType==GlitchNative)defaults.native[nGlitchTrim]=(24.f-1.3f)/24.f;
    pushUndo();writeSlot(slot,defaults);return true;
}
bool SkellierProcessor::toggleSlotPower(int slot,int expectedType){
    if(slot<0||slot>=kNumSlots||expectedType<=Empty||slotType(slot)!=expectedType)return false;
    pushUndo();auto* p=apvts.getParameter(onId(slot));p->beginChangeGesture();p->setValueNotifyingHost(slotOn(slot)?0.f:1.f);p->endChangeGesture();return true;
}
SkellierProcessor::EffectClipboard& SkellierProcessor::effectClipboard(){static EffectClipboard clipboard;return clipboard;}
bool SkellierProcessor::copySlotControls(int slot,int expectedType){
    if(slot<0||slot>=kNumSlots||expectedType<=Empty||slotType(slot)!=expectedType)return false;
    auto value=readSlot(slot);if(value.type!=expectedType)return false;
    auto& clipboard=effectClipboard();const std::lock_guard<std::mutex> guard(clipboard.lock);clipboard.value=value;return true;
}
int SkellierProcessor::copiedEffectType() const{
    auto& clipboard=effectClipboard();const std::lock_guard<std::mutex> guard(clipboard.lock);return clipboard.value.type;
}
bool SkellierProcessor::canPasteSlotControls(int slot,int expectedType) const{
    return slot>=0&&slot<kNumSlots&&expectedType>Empty&&copiedEffectType()==expectedType&&slotType(slot)==expectedType;
}
bool SkellierProcessor::pasteSlotControls(int slot,int expectedType){
    if(!canPasteSlotControls(slot,expectedType))return false;
    SlotValues value;{auto& clipboard=effectClipboard();const std::lock_guard<std::mutex> guard(clipboard.lock);value=clipboard.value;}
    if(value.type!=expectedType||slotType(slot)!=expectedType)return false;
    value.on=slotOn(slot);value.artwork=artworkChoices[size_t(slot)].load();pushUndo();writeSlot(slot,value);return true;
}
bool SkellierProcessor::pasteCopiedEffect(int slot,int expectedType){
    if(slot<0||slot>=kNumSlots||slotType(slot)!=Empty)return false;
    SlotValues value;{auto& clipboard=effectClipboard();const std::lock_guard<std::mutex> guard(clipboard.lock);value=clipboard.value;}
    if(value.type!=expectedType||value.type<=Empty||value.type>=kNumRackTypes||!importedAvailable(value.type))return false;
    // Host sidechain routing belongs to the destination track.
    value.externalKey=false;pushUndo();writeSlot(slot,value);return true;
}

bool SkellierProcessor::insertEmptyCrypt(int slot){
    if(slot<0||slot>=kNumSlots||slotType(kNumSlots-1)!=Empty)return false;
    pushUndo();for(int i=kNumSlots-1;i>slot;--i)writeSlot(i,readSlot(i-1));writeEmpty(slot);
    uint32_t m = soloMask.load(std::memory_order_relaxed), next = 0;
    for (int i = 0; i < kNumSlots; ++i) if (m & (1u << unsigned(i))) {
        const int ni = i >= slot ? i + 1 : i;
        if (ni < kNumSlots) next |= (1u << unsigned(ni));
    }
    setSoloMask(next);
    return true;
}
bool SkellierProcessor::removeCrypt(int slot){
    if(slot<0||slot>=kNumSlots)return false;
    pushUndo();for(int i=slot;i<kNumSlots-1;++i)writeSlot(i,readSlot(i+1));writeEmpty(kNumSlots-1);
    uint32_t m = soloMask.load(std::memory_order_relaxed), next = 0;
    for (int i = 0; i < kNumSlots; ++i) if (i != slot && (m & (1u << unsigned(i))))
        next |= (1u << unsigned(i > slot ? i - 1 : i));
    setSoloMask(next);
    return true;
}
bool SkellierProcessor::reorderCrypt(int from,int boundary){
    if(from<0||from>=kNumSlots||boundary<0||boundary>kNumSlots||slotType(from)==Empty)return false;
    const int to=boundary-(from<boundary?1:0);if(from==to)return true;
    pushUndo();const auto moving=readSlot(from);
    const uint32_t m = soloMask.load(std::memory_order_relaxed);
    uint32_t next = 0;
    if(from<to){for(int i=from;i<to;++i)writeSlot(i,readSlot(i+1));
        for(int i=0;i<kNumSlots;++i)if(m&(1u<<unsigned(i))){const int ni=i==from?to:(i>from&&i<=to)?i-1:i;next|=(1u<<unsigned(ni));}
    }else{for(int i=from;i>to;--i)writeSlot(i,readSlot(i-1));
        for(int i=0;i<kNumSlots;++i)if(m&(1u<<unsigned(i))){const int ni=i==from?to:(i>=to&&i<from)?i+1:i;next|=(1u<<unsigned(ni));}
    }
    writeSlot(to,moving);setSoloMask(next);return true;
}
void SkellierProcessor::removeSlot(int slot) {
    if (slot < 0 || slot >= kNumSlots || slotType(slot) == Empty) return;
    pushUndo();
    // Compact only on an explicit removal; loading older racks never rewrites slot IDs.
    const uint32_t oldMask = soloMask.load(std::memory_order_relaxed);
    uint32_t newMask = 0;
    for(int i=0;i<slot;++i)if(oldMask&(1u<<unsigned(i)))newMask|=(1u<<unsigned(i));
    int dest=slot;
    for(int src=slot+1;src<kNumSlots;++src){
        if(slotType(src)==Empty)continue;
        const auto value=readSlot(src);
        writeSlot(dest,value);
        if(oldMask&(1u<<unsigned(src)))newMask|=(1u<<unsigned(dest));
        ++dest;
    }
    for(int s=dest;s<kNumSlots;++s)if(slotType(s)!=Empty)writeEmpty(s);
    setSoloMask(newMask);
}

void SkellierProcessor::moveSlot(int from, int to, bool copy) {
    if (from < 0 || from >= kNumSlots || to < 0 || to >= kNumSlots || from == to || slotType(from) == Empty) return;
    const auto a = readSlot(from);
    if (copy) {
        int target = to;
        if (slotType(target) != Empty) {
            target = -1;
            for (int s = 0; s < kNumSlots; ++s) if (slotType(s) == Empty) { target = s; break; }
            if (target < 0) return; // no mutation: preserve both history stacks
        }
        pushUndo();
        writeSlot(target, a);
    } else {
        pushUndo();
        const auto b = readSlot(to);
        writeSlot(to, a);
        writeSlot(from, b);
        uint32_t m = soloMask.load(std::memory_order_relaxed);
        const bool sf = (m & (1u << unsigned(from))) != 0, st = (m & (1u << unsigned(to))) != 0;
        m &= ~((1u << unsigned(from)) | (1u << unsigned(to)));
        if (sf) m |= (1u << unsigned(to));
        if (st) m |= (1u << unsigned(from));
        setSoloMask(m);
    }
}

void SkellierProcessor::clearRack() {
    inputLearn.cancel();
    pushUndo();
    setParam("recording_calibration",0.f);
    calibrationEpoch.fetch_add(1,std::memory_order_release);
    clearSolo();
    for (int s = 0; s < kNumSlots; ++s) writeEmpty(s);
}

int SkellierProcessor::rackTheme() const noexcept {
    const int choice=artworkChoices[0].load(std::memory_order_relaxed);
    for(const auto& value:artworkChoices)if(value.load(std::memory_order_relaxed)!=choice)return -1;
    return choice;
}
void SkellierProcessor::setRackTheme(int choice){
    if(choice<0||choice>3||rackTheme()==choice)return;
    pushUndo();for(auto& value:artworkChoices)value.store(choice,std::memory_order_relaxed);
}
void SkellierProcessor::applyFactory(int index) {
    inputLearn.cancel();
    const auto& list = factory();
    const int chosen=juce::jlimit(0,numFactory()-1,index);
    const auto& p=list[size_t(chosen)];
    pushUndo();
    // Recording recipes opt in to existing stereo-linked sample peak protection.
    // Legacy presets and previously saved projects retain their guard setting.
    if(chosen>=7)setParam("output_guard",1.f);
    // Only an explicit new main-preset load opts into the calibrated sound.
    setParam("recording_calibration",chosen>=7&&chosen<14?1.f:0.f);
    calibrationEpoch.fetch_add(1,std::memory_order_release);
    clearSolo();
    for (int s = 0; s < kNumSlots; ++s) {
        if (s >= (int) p.slots.size()) { writeEmpty(s); continue; }
        const auto& fs = p.slots[(size_t) s];
        SlotValues v; v.type = fs.type; v.on = fs.on;
        for (int k = 0; k < kMaxKnobs; ++k) v.k[k] = k < info(fs.type).numKnobs ? defaultNorm(fs.type, k) : 0.5f;
        for (const auto& kv : fs.set) v.k[kv.first] = toNorm(info(fs.type).knobs[kv.first], kv.second);
        writeSlot(s, v);
    }
}

// Validated key import. Heartbeat filtering happens on the message thread.
bool SkellierProcessor::applyReceivedTuning(int slot,const skellcore::world::MusicalTuning& tuning) {
    if(slot<0||slot>=kNumSlots||slotType(slot)!=Tune||!tuning.valid()||
       tuning.mask!=skellcore::world::diatonicMask(tuning.root,tuning.mode))return false;
    pushUndo();
    const float values[]={float(tuning.root)/11.f,float(tuning.mode+1)/2.f,float((tuning.a4Hz()-400.)/80.)};
    for(int j=0;j<3;++j)if(auto* param=apvts.getParameter(knobId(slot,3+j))){
        param->beginChangeGesture();setParam(knobId(slot,3+j),values[j]);param->endChangeGesture();
    }
    return true;
}
bool SkellierProcessor::applySuggestedKey(int slot,int root,int mode){
    if(slot<0||slot>=kNumSlots||slotType(slot)!=Tune||root<0||root>11||mode<0||mode>1)return false;
    const float values[]={float(root)/11.f,float(mode+1)/2.f};
    if(std::abs(kRaw[slot][3]->load()-values[0])<1.e-6f&&std::abs(kRaw[slot][4]->load()-values[1])<1.e-6f)return true;
    pushUndo();for(int j=0;j<2;++j)if(auto* param=apvts.getParameter(knobId(slot,3+j))){
        param->beginChangeGesture();setParam(knobId(slot,3+j),values[j]);param->endChangeGesture();}
    return true;
}
bool SkellierProcessor::receiveSkellKey(int slot) {
    skellcore::world::LocalTuningBus bus;
    skellcore::world::MusicalTuning tuning;std::uint32_t version=0;
    return bus.open()&&bus.latest(tuning,version)&&applyReceivedTuning(slot,tuning);
}

bool SkellierProcessor::acceptSkellKeyPacket(const skellcore::world::MusicalTuning* tuning) {
    if(!tuning){lastKeyPayload=0;keyAppliedSlot=-1;keyManualOverride=false;return false;}
    if(!tuning->valid()||tuning->mask!=skellcore::world::diatonicMask(tuning->root,tuning->mode))return false;
    const auto payload=skellcore::world::packMusicalTuning(*tuning,1);
    // A manual edit (including host automation) wins for the remainder of this
    // send session, even if the publisher subsequently detects another key.
    if(lastKeyPayload&&keyAppliedSlot>=0&&slotType(keyAppliedSlot)==Tune){
        skellcore::world::MusicalTuning previous;std::uint32_t unused=0;
        if(skellcore::world::unpackMusicalTuning(lastKeyPayload,previous,unused)){
            const float want[]={float(previous.root)/11.f,float(previous.mode+1)/2.f,float((previous.a4Hz()-400.)/80.)};
            for(int j=0;j<3;++j)if(std::abs(kRaw[keyAppliedSlot][3+j]->load(std::memory_order_relaxed)-want[j])>1e-5f)keyManualOverride=true;
        }
    }
    if(keyManualOverride||payload==lastKeyPayload)return false;
    for(int s=0;s<kNumSlots;++s)if(slotType(s)==Tune){
        if(!applyReceivedTuning(s,*tuning))return false;
        lastKeyPayload=payload;keyAppliedSlot=s;return true;
    }
    return false;
}
void SkellierProcessor::pollSkellKey(){
#if JUCE_WINDOWS
    skellcore::world::MusicalTuning tuning;std::uint32_t version=0;
    if(!keyBus)keyBus=std::make_unique<skellcore::world::LocalTuningBus>();
    if(keyBus->open()&&keyBus->latest(tuning,version))acceptSkellKeyPacket(&tuning);
    else acceptSkellKeyPacket(nullptr);
#endif
}

// ------------------------------------------------------------------ undo, snapshots, strips
// Compare the exact values exported by captureRack without generating strings,
// XML nodes or numeric text every few UI timer ticks. Unused extension values
// are deliberately ignored, as they are absent from the portable rack file.
SkellierProcessor::RackPresetIdentity SkellierProcessor::rackPresetIdentity() const noexcept {
    RackPresetIdentity result{};size_t n=0;
    result[n++]=guardRaw->load(std::memory_order_relaxed)>.5f?1.f:0.f;
    result[n++]=calibrationRaw->load(std::memory_order_relaxed)>.5f?1.f:0.f;
    for(int s=0;s<kNumSlots;++s){
        const int type=slotType(s);
        result[n++]=float(type);result[n++]=slotOn(s)?1.f:0.f;
        result[n++]=float(artworkChoices[size_t(s)].load(std::memory_order_relaxed));
        result[n++]=cryptMix(s);result[n++]=cryptGain(s);
        result[n++]=externalKey(s)?1.f:0.f;result[n++]=float(compCharacter(s));
        result[n++]=resonancePrecision(s)?1.f:0.f;
        result[n++]=type==EchoUnified&&echoRightFirst(s)?1.f:0.f;
        for(int k=0;k<kMaxKnobs;++k)result[n++]=kRaw[s][k]->load(std::memory_order_relaxed);
        for(int k=0;k<kSslExtraCount;++k)result[n++]=type==SkellSSL?sslRaw[s][k]->load(std::memory_order_relaxed):0.f;
        for(int k=0;k<kAdvancedCount;++k)result[n++]=hasAdvancedEngine(type)?advancedRaw[s][k]->load(std::memory_order_relaxed):0.f;
        for(int k=0;k<kNativeControlCount;++k)result[n++]=importedType(type)?nativeRaw[s][k]->load(std::memory_order_relaxed):0.f;
        result[n++]=type==Tune?humanizeRaw[s]->load(std::memory_order_relaxed):0.f;
    }
    jassert(n==result.size());return result;
}

juce::String SkellierProcessor::captureRack(bool includeInput,bool includeGlobals) const {
    juce::XmlElement root("RACK");
    root.setAttribute("tuneControlVersion",tuneControlVersion);
    root.setAttribute("outputGuard",guardRaw->load(std::memory_order_relaxed)>.5f?1:0);
    root.setAttribute("recordingCalibration",calibrationRaw->load(std::memory_order_relaxed)>.5f?1:0);
    // Internal level-aware history only; portable rack files stay trim-free.
    if(includeInput)root.setAttribute("historyInputDb",double(inRaw->load(std::memory_order_relaxed)));
    if(includeGlobals){
        root.setAttribute("historyOutputDb",double(outRaw->load(std::memory_order_relaxed)));
        root.setAttribute("historyBypass",bypassRaw->load(std::memory_order_relaxed)>.5f?1:0);
        root.setAttribute("historyDisplayedCrypts",displayedCrypts.load(std::memory_order_relaxed));
    }
    for (int s = 0; s < kNumSlots; ++s) {
        const auto v = readSlot(s);
        auto* e = root.createNewChildElement("SLOT");
        e->setAttribute("i", s); e->setAttribute("type", v.type); e->setAttribute("on", v.on ? 1 : 0);
        e->setAttribute("art",v.artwork);
        e->setAttribute("mix",double(v.mix));e->setAttribute("gainDb",double(v.gain));e->setAttribute("externalKey",v.externalKey?1:0);e->setAttribute("compCharacter",v.compCharacter);e->setAttribute("resPrecision",v.resonancePrecision?1:0);if(v.type==EchoUnified)e->setAttribute("echoRightFirst",v.echoRightFirst?1:0);
        for (int k = 0; k < kMaxKnobs; ++k) e->setAttribute("k" + juce::String(k), (double) v.k[k]);
        if(v.type==SkellSSL)for(int i=0;i<kSslExtraCount;++i)e->setAttribute("ssl_"+juce::String(sslControl(i).id),double(v.ssl[i]));
        if(v.type==Tune)e->setAttribute("humanize",double(v.humanize));
        if(hasAdvancedEngine(v.type))for(int i=0;i<kAdvancedCount;++i)e->setAttribute("adv_"+juce::String(i),double(v.advanced[i]));
        if(importedType(v.type))for(int i=0;i<kNativeControlCount;++i)e->setAttribute("native_"+juce::String(i),double(v.native[i]));
    }
    return root.toString(juce::XmlElement::TextFormat().singleLine());
}

void SkellierProcessor::restoreRack(const juce::String& text,bool restoreInput,bool restoreGlobals) {
    const auto xml = juce::XmlDocument::parse(text);
    if (xml == nullptr || !xml->hasTagName("RACK")) return;
    inputLearn.cancel();
    SlotValues vals[kNumSlots];
    for (auto* e : xml->getChildWithTagNameIterator("SLOT")) {
        const int i = e->getIntAttribute("i", -1);
        if (i < 0 || i >= kNumSlots) continue;
        vals[i].type = juce::jlimit(0, (int) kNumRackTypes - 1, e->getIntAttribute("type", 0));
        vals[i].on = e->getIntAttribute("on", 1) != 0;
        vals[i].externalKey=e->getIntAttribute("externalKey",0)==1;vals[i].compCharacter=std::clamp(e->getIntAttribute("compCharacter",0),0,2);vals[i].resonancePrecision=e->getIntAttribute("resPrecision",0)==1;vals[i].echoRightFirst=vals[i].type==EchoUnified&&e->getIntAttribute("echoRightFirst",0)==1;
        const float mix=float(e->getDoubleAttribute("mix",1.)),gain=float(e->getDoubleAttribute("gainDb",0.));
        vals[i].mix=std::isfinite(mix)?std::clamp(mix,0.f,1.f):1.f;
        vals[i].gain=std::isfinite(gain)?std::clamp(gain,-24.f,12.f):0.f;
        // Older dream strips have no finish field: preserve the receiving slot finish.
        vals[i].artwork = juce::jlimit(-1,3,e->getIntAttribute("art",-1));
        for (int k = 0; k < kMaxKnobs; ++k) vals[i].k[k] = juce::jlimit(0.0f, 1.0f, (float) e->getDoubleAttribute("k" + juce::String(k), 0.5));
        if(vals[i].type==Tune&&xml->getIntAttribute("tuneControlVersion",0)<tuneControlVersion){
            vals[i].k[0]=migrateTuneRetune(float(e->getDoubleAttribute("k0",.125)));
            vals[i].k[5]=migrateTuneReference(float(e->getDoubleAttribute("k5",.5)));
        }
        for(int k=0;k<kSslExtraCount;++k){const float v=float(e->getDoubleAttribute("ssl_"+juce::String(sslControl(k).id),sslDefault(k)));vals[i].ssl[k]=std::isfinite(v)?std::clamp(v,0.f,1.f):sslDefault(k);}
        for(int k=0;k<kNativeControlCount;++k){const float v=float(e->getDoubleAttribute("native_"+juce::String(k),nativeDefault(k)));vals[i].native[k]=std::isfinite(v)?std::clamp(v,0.f,1.f):nativeDefault(k);}
        const float h=float(e->getDoubleAttribute("humanize",0.));vals[i].humanize=std::isfinite(h)?std::clamp(h,0.f,1.f):0.f;
        for(int k=0;k<kAdvancedCount;++k){const float v=float(e->getDoubleAttribute("adv_"+juce::String(k),advancedDefault(k)));vals[i].advanced[k]=std::isfinite(v)?std::clamp(v,0.f,1.f):advancedDefault(k);}
    }
    clearSolo();
    for (int s = 0; s < kNumSlots; ++s) writeSlot(s, vals[s]);
    // Absent on historical rack files: leave the host guard untouched.
    if(xml->hasAttribute("outputGuard")){const float g=xml->getIntAttribute("outputGuard")!=0?1.f:0.f;if(guardRaw->load(std::memory_order_relaxed)!=g)setParam("output_guard",g);}
    // Old rack files must not inherit the receiving rack's automatic gain.
    {const float cal=xml->getIntAttribute("recordingCalibration",0)==1?1.f:0.f;if(calibrationRaw->load(std::memory_order_relaxed)!=cal)setParam("recording_calibration",cal);}
    if(restoreInput&&xml->hasAttribute("historyInputDb")){
        const auto gain=xml->getDoubleAttribute("historyInputDb",0.);
        if(std::isfinite(gain)&&gain>=-24.&&gain<=12.&&std::fabs(inRaw->load(std::memory_order_relaxed)-float(gain))>1e-5f)setParam("in",float(gain));
    }
    if(restoreGlobals){
        if(xml->hasAttribute("historyOutputDb")){
            const auto outGain=xml->getDoubleAttribute("historyOutputDb",0.);
            if(std::isfinite(outGain)&&outGain>=-24.&&outGain<=12.&&std::fabs(outRaw->load(std::memory_order_relaxed)-float(outGain))>1e-5f)setParam("out",float(outGain));
        }
        if(xml->hasAttribute("historyBypass")){
            const float bp=xml->getIntAttribute("historyBypass",0)!=0?1.f:0.f;
            if(bypassRaw->load(std::memory_order_relaxed)!=bp)setParam("bypass",bp);
        }
        if(xml->hasAttribute("historyDisplayedCrypts")){
            const int dc=std::clamp(xml->getIntAttribute("historyDisplayedCrypts",4),4,kNumSlots);
            displayedCrypts.store(dc,std::memory_order_relaxed);
        }
    }
    calibrationEpoch.fetch_add(1,std::memory_order_release);
}

void SkellierProcessor::undo() {
    if (undoStack.empty()) return;
    const auto last = undoStack.back(); undoStack.pop_back();
    const bool withInput = last.contains("historyInputDb");
    const bool withGlobals = last.contains("historyOutputDb") || last.contains("historyBypass") || last.contains("historyDisplayedCrypts");
    redoStack.push_back(captureRack(withInput, withGlobals));
    restoreRack(last, withInput, withGlobals);
}
void SkellierProcessor::redo() {
    if (redoStack.empty()) return;
    const auto next = redoStack.back(); redoStack.pop_back();
    const bool withInput = next.contains("historyInputDb");
    const bool withGlobals = next.contains("historyOutputDb") || next.contains("historyBypass") || next.contains("historyDisplayedCrypts");
    undoStack.push_back(captureRack(withInput, withGlobals));
    restoreRack(next, withInput, withGlobals);
}

void SkellierProcessor::switchSnapshot(int to) {
    to = juce::jlimit(0, 1, to);
    if (to == curSnap) return;
    snaps[curSnap] = captureRack(true);
    curSnap = to;
    if (snaps[to].isNotEmpty()) { pushUndo(snaps[to].contains("historyInputDb")); restoreRack(snaps[to],true); }
    else snaps[to] = captureRack(true);
}
void SkellierProcessor::copySnapshotToOther() { snaps[1 - curSnap] = captureRack(true); }

juce::File SkellierProcessor::stripsFolder() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("SkellAudio").getChildFile("SkellierRack").getChildFile("DreamStrips");
}
juce::StringArray SkellierProcessor::listStrips() const {
    juce::StringArray names;
    for (const auto& f : stripsFolder().findChildFiles(juce::File::findFiles, false, "*.xml")) names.add(f.getFileNameWithoutExtension());
    names.sort(true);
    return names;
}
bool SkellierProcessor::saveStrip(const juce::String& name) {
    const auto clean = juce::File::createLegalFileName(name.trim());
    if (clean.isEmpty()) return false;
    const auto dir = stripsFolder();
    return dir.createDirectory().wasOk() && dir.getChildFile(clean + ".xml").replaceWithText(captureRack());
}
bool SkellierProcessor::loadStrip(const juce::String& name) {
    const auto f = stripsFolder().getChildFile(juce::File::createLegalFileName(name) + ".xml");
    if (!f.existsAsFile()) return false;
    const auto text=f.loadFileAsString();
    const auto xml=juce::XmlDocument::parse(text);
    if(xml==nullptr||!xml->hasTagName("RACK")||xml->getChildByName("SLOT")==nullptr)return false;
    pushUndo();
    restoreRack(text);
    return true;
}
void SkellierProcessor::deleteStrip(const juce::String& name) {
    stripsFolder().getChildFile(juce::File::createLegalFileName(name) + ".xml").deleteFile();
}

// Portable user presets: bounded XML, explicit format and module type.
// Rack exports contain the rack's slots, not host automation or global trim.
namespace {
bool validNumber(const juce::XmlElement& xml,const juce::String& key,double lo,double hi){
    if(!xml.hasAttribute(key))return false;
    const auto v=xml.getStringAttribute(key);if(v.isEmpty()||!v.containsOnly("0123456789.eE+-"))return false;
    const auto* begin=v.toRawUTF8();char* end=nullptr;const double d=std::strtod(begin,&end);
    return end!=begin&&*end=='\0'&&std::isfinite(d)&&d>=lo&&d<=hi;
}
bool validUnit(const juce::XmlElement& xml,const juce::String& key){return validNumber(xml,key,0.,1.);}
bool validBalance(const juce::XmlElement& e){return (!e.hasAttribute("echoRightFirst")||e.getStringAttribute("echoRightFirst")=="0"||e.getStringAttribute("echoRightFirst")=="1")&&(!e.hasAttribute("compCharacter")||e.getStringAttribute("compCharacter")=="0"||e.getStringAttribute("compCharacter")=="1"||e.getStringAttribute("compCharacter")=="2")&&(!e.hasAttribute("resPrecision")||e.getStringAttribute("resPrecision")=="0"||e.getStringAttribute("resPrecision")=="1")&&(!e.hasAttribute("externalKey")||e.getStringAttribute("externalKey")=="0"||e.getStringAttribute("externalKey")=="1")&&(!e.hasAttribute("mix")||validUnit(e,"mix"))&&(!e.hasAttribute("gainDb")||validNumber(e,"gainDb",-24.,12.));}
std::unique_ptr<juce::XmlElement> readPresetXml(const juce::File& file){
    if(!file.existsAsFile()||file.getSize()<=0||file.getSize()>262144)return {};
    return juce::XmlDocument::parse(file.loadFileAsString());
}
}
bool SkellierProcessor::saveRackPreset(const juce::File& file) const {
    return file.replaceWithText(captureRack());
}
bool SkellierProcessor::loadRackPreset(const juce::File& file){
    auto xml=readPresetXml(file);if(!xml||!xml->hasTagName("RACK"))return false;
    const int importedSlots=xml->getNumChildElements();if(importedSlots!=8&&importedSlots!=kPreviousSlots&&importedSlots!=kNumSlots)return false;
    if(xml->hasAttribute("outputGuard")&&xml->getStringAttribute("outputGuard")!="0"&&xml->getStringAttribute("outputGuard")!="1")return false;
    if(xml->hasAttribute("recordingCalibration")&&xml->getStringAttribute("recordingCalibration")!="0"&&xml->getStringAttribute("recordingCalibration")!="1")return false;
    bool seen[kNumSlots]{};
    for(auto* e:xml->getChildWithTagNameIterator("SLOT")){
        const auto iStr=e->getStringAttribute("i"),tStr=e->getStringAttribute("type");
        if(iStr.isEmpty()||!iStr.containsOnly("0123456789")||tStr.isEmpty()||!tStr.containsOnly("0123456789"))return false;
        const int slot=e->getIntAttribute("i",-1),t=e->getIntAttribute("type",-1);
        if(slot<0||slot>=importedSlots||seen[slot]||t<0||t>=kNumRackTypes||!importedAvailable(t))return false;
        if(!validBalance(*e))return false;
        seen[slot]=true;for(int k=0;k<kMaxKnobs;++k)if(!validUnit(*e,"k"+juce::String(k)))return false;
    }
    for(int slot=0;slot<importedSlots;++slot)if(!seen[slot])return false;
    pushUndo();restoreRack(xml->toString());return true;
}
bool SkellierProcessor::saveEffectPreset(int slot,int expectedType,const juce::File& file) const {
    const auto snapshot=effectPresetSignature(slot,expectedType);return snapshot.isNotEmpty()&&file.replaceWithText(snapshot);
}
juce::String SkellierProcessor::effectPresetSignature(int slot,int expectedType) const {
    if(slot<0||slot>=kNumSlots||expectedType<=Empty||slotType(slot)!=expectedType)return {};
    const auto v=readSlot(slot);juce::XmlElement e("SKELL_EFFECT");e.setAttribute("version",1);e.setAttribute("type",v.type);
    for(int k=0;k<kMaxKnobs;++k)e.setAttribute("k"+juce::String(k),double(v.k[k]));
    e.setAttribute("humanize",double(v.humanize));e.setAttribute("mix",double(v.mix));e.setAttribute("gainDb",double(v.gain));e.setAttribute("externalKey",v.externalKey?1:0);e.setAttribute("compCharacter",v.compCharacter);e.setAttribute("resPrecision",v.resonancePrecision?1:0);if(v.type==EchoUnified)e.setAttribute("echoRightFirst",v.echoRightFirst?1:0);
    for(int k=0;k<kSslExtraCount;++k)e.setAttribute("ssl"+juce::String(k),double(v.ssl[k]));
    for(int k=0;k<kAdvancedCount;++k)e.setAttribute("adv"+juce::String(k),double(v.advanced[k]));
    for(int k=0;k<kNativeControlCount;++k)e.setAttribute("native"+juce::String(k),double(v.native[k]));
    return e.toString();
}
bool SkellierProcessor::loadEffectPreset(int slot,int expectedType,const juce::File& file){
    if(slot<0||slot>=kNumSlots||expectedType<=Empty||slotType(slot)!=expectedType||!importedAvailable(expectedType))return false;
    auto e=readPresetXml(file);if(!e||!e->hasTagName("SKELL_EFFECT")||e->getIntAttribute("version")!=1||e->getIntAttribute("type",-1)!=expectedType)return false;
    if(!validBalance(*e))return false;
    auto v=readSlot(slot);v.mix=float(e->getDoubleAttribute("mix",1.));v.gain=float(e->getDoubleAttribute("gainDb",0.));v.externalKey=e->getIntAttribute("externalKey",0)==1;v.compCharacter=std::clamp(e->getIntAttribute("compCharacter",0),0,2);v.resonancePrecision=e->getIntAttribute("resPrecision",0)==1;v.echoRightFirst=expectedType==EchoUnified&&e->getIntAttribute("echoRightFirst",0)==1;
    auto read=[&](const juce::String& key,float& target){if(!validUnit(*e,key))return false;target=float(e->getDoubleAttribute(key));return true;};
    for(int k=0;k<kMaxKnobs;++k)if(!read("k"+juce::String(k),v.k[k]))return false;
    if(!read("humanize",v.humanize))return false;
    for(int k=0;k<kSslExtraCount;++k)if(!read("ssl"+juce::String(k),v.ssl[k]))return false;
    for(int k=0;k<kAdvancedCount;++k)if(!read("adv"+juce::String(k),v.advanced[k]))return false;
    for(int k=0;k<kNativeControlCount;++k)if(!read("native"+juce::String(k),v.native[k]))return false;
    pushUndo();writeSlot(slot,v);return true;
}

// ------------------------------------------------------------------ state
void SkellierProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto state = apvts.copyState();
    for (int s = 0; s < kNumSlots; ++s)
        state.setProperty("art" + juce::String(s), artworkChoices[(size_t) s].load(), nullptr);
    state.setProperty("editorScale", editorScale.load(std::memory_order_relaxed), nullptr);
    state.setProperty("tuneFlats", tuneFlats.load(std::memory_order_relaxed), nullptr);
    state.setProperty("tuneControlVersion",tuneControlVersion,nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}
void SkellierProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType())) {
            inputLearn.cancel();
            auto state = juce::ValueTree::fromXml(*xml);
            for(auto& revision:slotRevisions)revision.fetch_add(1,std::memory_order_release);
            // Single O(N) index pass instead of ~3,929 linear getChildWithProperty scans (huge load/undo speedup).
            std::unordered_map<juce::String, juce::ValueTree> paramIndex;
            paramIndex.reserve(size_t(state.getNumChildren()) + 64);
            for (int ci = 0; ci < state.getNumChildren(); ++ci) {
                auto child = state.getChild(ci);
                if (child.hasProperty("id"))
                    paramIndex.emplace(child.getProperty("id").toString(), child);
            }
            auto addMissing = [&](const juce::String& id, float value) {
                if (paramIndex.find(id) == paramIndex.end()) {
                    juce::ValueTree parameter("PARAM");
                    parameter.setProperty("id", id, nullptr);
                    parameter.setProperty("value", value, nullptr);
                    state.appendChild(parameter, nullptr);
                    paramIndex.emplace(id, parameter);
                }
            };
            const int tuneVer = int(state.getProperty("tuneControlVersion", 0));
            for (int s = 0; s < kNumSlots; ++s) {
                addMissing(cryptMixId(s),1.f);addMissing(cryptGainId(s),0.f);addMissing(cryptKeyId(s),0.f);addMissing(compCharacterId(s),0.f);addMissing(resonancePrecisionId(s),0.f);addMissing(echoRightFirstId(s),0.f);
                addMissing(typeId(s),0.f);addMissing(onId(s),1.f);
                for(int k=0;k<kMaxKnobs;++k)addMissing(knobId(s,k),.5f);
                addMissing(extraId(s), 0.f);
                for(int i=0;i<kSslExtraCount;++i) addMissing(sslId(s,i), sslDefault(i));
                for(int i=0;i<kAdvancedCount;++i) addMissing(advancedId(s,i), advancedDefault(i));
                if(tuneVer<tuneControlVersion){
                    const auto typeIt=paramIndex.find(typeId(s));
                    if(typeIt!=paramIndex.end()&&int(typeIt->second.getProperty("value",0))==Tune){
                        for(int k:{0,5}){const auto id=knobId(s,k);auto it=paramIndex.find(id);
                            const float oldValue=it!=paramIndex.end()?float(it->second.getProperty("value",k==0?.125f:.5f)):(k==0?.125f:.5f);
                            juce::ValueTree param;
                            if(it==paramIndex.end()){param=juce::ValueTree("PARAM");param.setProperty("id",id,nullptr);state.appendChild(param,nullptr);paramIndex.emplace(id,param);}
                            else param=it->second;
                            param.setProperty("value",k==0?migrateTuneRetune(oldValue):migrateTuneReference(oldValue),nullptr);
                        }
                    }
                }
                for(int i=0;i<kNativeControlCount;++i) addMissing(nativeId(s,i), nativeDefault(i));
                glitchTrigger[size_t(s)].store(false,std::memory_order_relaxed);
                addMissing(humanizeId(s), 0.f);
                bandSolo[size_t(s)].store(-1,std::memory_order_relaxed);
                artworkChoices[(size_t) s] = juce::jlimit(0, 3,
                    (int) state.getProperty("art" + juce::String(s), 1));
            }
            const float savedScale=float(state.getProperty("editorScale",.8f));
            editorScale.store(std::isfinite(savedScale)?juce::jlimit(.60f,1.5f,savedScale):.8f,std::memory_order_relaxed);
            tuneFlats.store(bool(state.getProperty("tuneFlats",false)),std::memory_order_relaxed);
            state.setProperty("tuneControlVersion",tuneControlVersion,nullptr);
            addMissing("output_guard", 0.f);
            addMissing("recording_calibration", 0.f);
            clearSolo();
            apvts.replaceState(state);
            calibrationEpoch.fetch_add(1,std::memory_order_release);
            for(auto& revision:slotRevisions)revision.fetch_add(1,std::memory_order_release);
            serviceLazyModules();
            updateLatency();
        }
    latencyUpdater.triggerAsyncUpdate();
}

juce::AudioProcessorEditor* SkellierProcessor::createEditor() { return new SkellierEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SkellierProcessor(); }

