#pragma once
#include "OutputPeakGuard.h"
#include "RecordingCalibration.h"
#include "RecordingLevelLearn.h"
#include "IdentitySignal.h"
#include "CryptLevelProbe.h"
#include "CryptBlend.h"
#include "CryptSpectrum.h"
#include <JuceHeader.h>
#include "RackModuleFactory.h"
#include <SkellCore/WorldTuning.h>
#include <SkellCore/PresetWriteWorker.h>
#include <SkellCore/PresetIndexWorker.h>
#include <memory>
namespace skellcore::world { class LocalTuningBus; }
#include <mutex>
class SkellierProcessor final : public juce::AudioProcessor,
                                private juce::AudioProcessorValueTreeState::Listener, private juce::Timer {
public:
    SkellierProcessor();
    ~SkellierProcessor() override;
    void prepareToPlay(double,int) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Skelliere Rack"; }
    bool acceptsMidi() const override;
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String typeId(int s) { return "s"+juce::String(s)+"_type"; }
    static juce::String onId(int s) { return "s"+juce::String(s)+"_on"; }
    static juce::String knobId(int s,int k) { return "s"+juce::String(s)+"_k"+juce::String(k); }
    // Appended host parameters select new effects only while legacy type is Empty.
    // This leaves all original choice normalisation and parameter ordering intact.
    static juce::String extraId(int s) { return "s"+juce::String(s)+"_extra"; }
    static juce::String sslId(int s,int k) { return "s"+juce::String(s)+"_ssl_"+skl::sslControl(k).id; }
    static juce::String advancedId(int s,int k) { return "s"+juce::String(s)+"_adv_"+juce::String(k); }
    static juce::String humanizeId(int s) { return "s"+juce::String(s)+"_tune_humanize"; }
    static juce::String nativeId(int s,int k) { return "s"+juce::String(s)+"_native_"+juce::String(k); }
    static juce::String cryptMixId(int s) {return "s"+juce::String(s)+"_mix";}
    static juce::String cryptGainId(int s) {return "s"+juce::String(s)+"_gain";}
    static juce::String cryptKeyId(int s) {return "s"+juce::String(s)+"_ext_key";}
    bool externalKey(int s) const noexcept {return keyRaw[s]->load(std::memory_order_relaxed)>.5f;}
    bool setExternalKey(int slot,int expectedType,bool enabled);
    static juce::String echoRightFirstId(int s) {return "s"+juce::String(s)+"_echo_right_first";}
    bool echoRightFirst(int s) const noexcept {return echoRightRaw[s]->load(std::memory_order_relaxed)>.5f;}
    bool setEchoRightFirst(int s,int expectedType,bool enabled);
    static juce::String compCharacterId(int s) {return "s"+juce::String(s)+"_comp_character";}
    static juce::String resonancePrecisionId(int s) {return "s"+juce::String(s)+"_res_precision";}
    int compCharacter(int s) const noexcept {const float v=characterRaw[s]->load(std::memory_order_relaxed);return std::isfinite(v)?int(std::clamp(v,0.f,2.f)):0;}
    bool resonancePrecision(int s) const noexcept {return precisionRaw[s]->load(std::memory_order_relaxed)>.5f;}
    bool setCompCharacter(int s,int expectedType,int choice);
    bool setResonanceEngine(int s,int expectedType,int choice);
    float cryptMix(int s) const noexcept {return mixRaw[s]->load(std::memory_order_relaxed);}
    float cryptGain(int s) const noexcept {return gainRaw[s]->load(std::memory_order_relaxed);}
    bool setCryptBalance(int slot,int expectedType,float mix,float db);
    void editNativeControl(int slot,int effect,int control,float value);
    void triggerNativeGlitch(int slot) noexcept;
    skl::NativeValues nativeDisplayValues(int slot) const noexcept;
    int nativeDelayModel(int slot) const noexcept;
    bool nativeDelayBlocked(int slot) const noexcept;
    void serviceNative(); // non-audio thread; also used by real editor regression harness
    float advancedBandReduction(int slot,int band) const noexcept;
    float takeExciterResidualPeak(int slot) noexcept;
    float advancedGraphTop() const noexcept {return graphTop.load(std::memory_order_relaxed); }
    float quadGraphRate() const noexcept {return graphRate.load(std::memory_order_relaxed);}
    void setRackTheme(int choice);
    int rackTheme() const noexcept;
    std::array<std::atomic<int>,skl::kNumSlots> bandSolo{};
    int slotType(int) const;
    // Non-persistent identity stamp for delayed UI actions. Ordinary knob
    // automation does not invalidate a menu; replacing a slot does.
    uint32_t slotRevision(int s) const noexcept { return s>=0&&s<skl::kNumSlots?slotRevisions[size_t(s)].load(std::memory_order_acquire):0; }
    bool slotOn(int) const;
    float gainReduction(int) const;
    float takeJetPeak(int slot) noexcept { return jetPeak[static_cast<size_t>(slot)].exchange(0.0f,std::memory_order_relaxed); }
    int monitoredCrypt() const noexcept {return cryptProbe.selected();}
    bool monitoringDynamics() const noexcept {return monitorMode.load(std::memory_order_relaxed)==1;}
    void monitorCrypt(int slot,bool dynamics=false) noexcept {monitorMode.store(dynamics?1:0,std::memory_order_relaxed);cryptProbe.select(slot);}
    bool monitoringSpectrum() const noexcept {return monitorMode.load(std::memory_order_relaxed)==2;}
    void monitorSpectrum(int slot) noexcept {monitorMode.store(2,std::memory_order_relaxed);cryptProbe.select(slot);}
    bool readCryptSpectrum(skl::CryptSpectrum::Result& out) {const auto token=cryptProbe.request();const int slot=skl::CryptLevelProbe::slot(token);const auto rev=slotRevision(slot);return spectrum.read(token,rev,out)&&cryptProbe.request()==token&&slotRevision(slot)==rev;}
    bool readCryptLevels(skl::CryptLevelProbe::Result& out) const noexcept {
        const int slot=monitoredCrypt();return slot>=0&&cryptProbe.read(slotRevision(slot),out)&&out.slot==slot&&slotRevision(slot)==out.revision;
    }
    void addIdentityViewer() noexcept {identityViewers.fetch_add(1,std::memory_order_relaxed);}
    void removeIdentityViewer() noexcept {identityViewers.fetch_sub(1,std::memory_order_relaxed);}
    bool readIdentitySignal(int slot,int type,uint32_t after,skl::ui::IdentitySignalFrame& out) const noexcept {return slot>=0&&slot<skl::kNumSlots&&identitySignals[size_t(slot)].read(out,type,slotRevision(slot),after);}
    // Capture raw input without altering audio. Apply only on explicit UI action.
    void beginInputLearn() noexcept {inputLearn.begin();}
    void cancelInputLearn() noexcept {inputLearn.cancel();}
    skl::RecordingLevelLearn::Result inputLearnResult() const noexcept {return inputLearn.result();}
    bool applyInputLearn(skl::RecordingLevelLearn::Result);
    float takeInputPeak() { return inPeak.exchange(0); }
    float takeOutputPeak() { return outPeak.exchange(0); }
    std::atomic<int> soloSlot{-1};
    std::atomic<uint32_t> soloMask{0};
    bool isSlotSoloed(int s) const noexcept {
        if (s < 0 || s >= skl::kNumSlots) return false;
        const uint32_t m = soloMask.load(std::memory_order_relaxed);
        if (m != 0) return (m & (1u << unsigned(s))) != 0;
        return soloSlot.load(std::memory_order_relaxed) == s;
    }
    bool anySolo() const noexcept {
        return soloMask.load(std::memory_order_relaxed) != 0 || soloSlot.load(std::memory_order_relaxed) >= 0;
    }
    bool soloAllows(int s) const noexcept { return !anySolo() || isSlotSoloed(s); }
    void toggleSolo(int s) noexcept {
        if (s < 0 || s >= skl::kNumSlots) return;
        uint32_t cur = soloMask.load(std::memory_order_relaxed);
        const int legacy = soloSlot.load(std::memory_order_relaxed);
        if (cur == 0 && legacy >= 0 && legacy < skl::kNumSlots) cur = (1u << unsigned(legacy));
        cur ^= (1u << unsigned(s));
        soloMask.store(cur, std::memory_order_relaxed);
        int first = -1;
        if (cur != 0) for (int i = 0; i < skl::kNumSlots; ++i) if (cur & (1u << unsigned(i))) { first = i; break; }
        soloSlot.store(first, std::memory_order_relaxed);
    }
    void clearSolo() noexcept {
        soloMask.store(0, std::memory_order_relaxed);
        soloSlot.store(-1, std::memory_order_relaxed);
    }
    void setSoloMask(uint32_t m) noexcept {
        m &= ((1u << unsigned(skl::kNumSlots)) - 1u);
        soloMask.store(m, std::memory_order_relaxed);
        int first = -1;
        if (m != 0) for (int i = 0; i < skl::kNumSlots; ++i) if (m & (1u << unsigned(i))) { first = i; break; }
        soloSlot.store(first, std::memory_order_relaxed);
    }
    std::array<std::atomic<int>,skl::kNumSlots> artworkChoices{};
    bool addModule(int,int slot=-1);
    bool replaceModule(int type,int slot);
    void removeSlot(int);
    bool insertEmptyCrypt(int);
    bool removeCrypt(int);
    bool reorderCrypt(int from,int boundary);
    bool resetSlotControls(int slot,int expectedType);
    bool toggleSlotPower(int slot,int expectedType);
    bool copySlotControls(int slot,int expectedType);
    bool canPasteSlotControls(int slot,int expectedType) const;
    bool pasteSlotControls(int slot,int expectedType);
    int copiedEffectType() const;
    bool pasteCopiedEffect(int emptySlot,int expectedType);
    void moveSlot(int,int,bool);
    void clearRack();
    void applyFactory(int);
    bool applyReceivedTuning(int slot,const skellcore::world::MusicalTuning& tuning);
    bool receiveSkellKey(int slot);
    bool applySuggestedKey(int slot,int root,int mode);
    // Called only by the message-thread timer; identical heartbeat packets are ignored.
    bool acceptSkellKeyPacket(const skellcore::world::MusicalTuning* tuning);
    bool saveRackPreset(const juce::File&) const;
    bool loadRackPreset(const juce::File&);
    bool saveEffectPreset(int slot,int expectedType,const juce::File&) const;
    juce::String effectPresetSignature(int slot,int expectedType) const;
    // Non-realtime only; processor outlives editor so accepted saves survive editor close.
    skellcore::presets::PresetWriteWorker presetWriter;
    skellcore::presets::PresetIndexWorker presetIndex;
    void refreshPresetIndex();
    bool loadEffectPreset(int slot,int expectedType,const juce::File&);
    int matchingFactoryPreset() const;
    // Message-thread only, for the selected user preset label (no filesystem access).
    juce::String rackPresetSignature() const { return captureRack(); }
    using RackPresetIdentity=std::array<float,2+skl::kNumSlots*(10+skl::kMaxKnobs+skl::kSslExtraCount+skl::kAdvancedCount+skl::kNativeControlCount)>;
    RackPresetIdentity rackPresetIdentity() const noexcept;
    static int numFactory();
    static juce::String factoryName(int);
    static juce::StringArray modulePresetNames(int type);
    bool applyModulePreset(int slot,int expectedType,int preset);
    std::atomic<float> editorScale{.8f}; // per-instance display preference, not an automation parameter
    std::atomic<bool> tuneFlats{false}; // display preference, never a DSP parameter
    bool canUndo() const { return !undoStack.empty(); }
    bool canRedo() const { return !redoStack.empty(); }
    void undo();
    void redo();
    std::atomic<int> displayedCrypts{4};
    juce::String captureRackForUndo() const { return captureRack(true, true); }
    void commitUndoSnapshot(const juce::String& snapshot) {
        if (snapshot.isEmpty()) return;
        undoStack.push_back(snapshot);
        if (undoStack.size() > 50) undoStack.erase(undoStack.begin());
        redoStack.clear();
    }
    int currentSnapshot() const { return curSnap; }
    void switchSnapshot(int);
    void copySnapshotToOther();
    static juce::File stripsFolder();
    juce::StringArray listStrips() const;
    bool saveStrip(const juce::String&);
    bool loadStrip(const juce::String&);
    void deleteStrip(const juce::String&);
    int latencyOfTune() const;
    int rackLatency() const;
private:
    static std::unique_ptr<skl::ModuleBase> makeModule(int t) { return skl::makeRackModule(t); }
    struct SlotValues { int type=0; int artwork=-1; bool on=true; bool externalKey=false; int compCharacter=0; bool resonancePrecision=false; bool echoRightFirst=false; float k[skl::kMaxKnobs]={.5f,.5f,.5f,.5f,.5f,.5f}; std::array<float,skl::kSslExtraCount> ssl=skl::sslDefaults(); skl::AdvancedValues advanced=skl::advancedDefaults(); float humanize=0.f; float mix=1.f,gain=0.f; skl::NativeValues native=skl::nativeDefaults(); };
    void timerCallback() override {serviceLazyModulesIfNeeded();serviceNative();pollSkellKey();}
    void pollSkellKey();
    std::unique_ptr<skellcore::world::LocalTuningBus> keyBus;
    std::uint64_t lastKeyPayload=0;
    int keyAppliedSlot=-1;
    bool keyManualOverride=false;
    void serviceNativeLocked();
    void releasePreparedStorage();
    void clearMeterTelemetry() noexcept;
    std::mutex nativeMutex; // prepare/release and non-RT producer only
    std::array<std::atomic<bool>,skl::kNumSlots> glitchTrigger{};
    std::array<std::atomic<int>,skl::kNumSlots> nativeModel{};
    std::array<std::atomic<bool>,skl::kNumSlots> nativeBlocked{};
    std::atomic<float>* nativeRaw[skl::kNumSlots][skl::kNativeControlCount]={};
    void parameterChanged(const juce::String&,float) override;
    void setParam(const juce::String&,float);
    SlotValues readSlot(int) const;
    void writeSlot(int,const SlotValues&);
    void writeEmpty(int);
    juce::String captureRack(bool includeInput=false,bool includeGlobals=false) const;
    void restoreRack(const juce::String&,bool restoreInput=false,bool restoreGlobals=false);
    void pushUndo(bool includeInput=false);
    void updateLatency();
    skl::ModuleBase* moduleFor(int,int,int) const;
    void serviceSkellay();
    void serviceSkellayLocked();
    void serviceSkellayIfNeeded();
    void ensureSlotModuleLocked(int slot, int type);
    void serviceLazyModules();
    void serviceLazyModulesLocked();
    void serviceLazyModulesIfNeeded();
    struct LatencyUpdater final : juce::AsyncUpdater {
        explicit LatencyUpdater(SkellierProcessor& o):owner(o){}
        void handleAsyncUpdate() override { owner.serviceLazyModules(); owner.updateLatency(); }
        SkellierProcessor& owner;
    } latencyUpdater{*this};
    std::array<std::atomic<uint32_t>,skl::kNumSlots> slotRevisions{};
    // Allocated at construction, never on the audio thread. Keep processor
    // objects small enough for hosts and the Windows verification executable.
    std::unique_ptr<skl::ui::IdentitySignalCapture[]> identitySignals=std::make_unique<skl::ui::IdentitySignalCapture[]>(skl::kNumSlots);
    std::atomic<unsigned> identityViewers{0};
    std::atomic<float>* typeRaw[skl::kNumSlots]={};
    std::atomic<float>* extraRaw[skl::kNumSlots]={};
    std::atomic<float>* onRaw[skl::kNumSlots]={};
    std::atomic<float>* kRaw[skl::kNumSlots][skl::kMaxKnobs]={};
    std::atomic<float>* sslRaw[skl::kNumSlots][skl::kSslExtraCount]={};
    std::atomic<float>* advancedRaw[skl::kNumSlots][skl::kAdvancedCount]={};
    std::atomic<float>* humanizeRaw[skl::kNumSlots]={};
    std::atomic<float>* inRaw=nullptr;
    std::atomic<float>* outRaw=nullptr;
    std::atomic<float>* bypassRaw=nullptr;
    std::atomic<float>* guardRaw=nullptr;
    skl::OutputPeakGuard outputGuard;
    std::atomic<float>* calibrationRaw=nullptr;
    skl::RecordingCalibration recordingCalibration;
    skl::RecordingLevelLearn inputLearn;
    skl::CryptLevelProbe cryptProbe;
    std::atomic<int> monitorMode{0};
    skl::CryptSpectrum spectrum;
    std::array<skl::CryptBlend,skl::kNumSlots> cryptBlends;
    std::atomic<float>* keyRaw[skl::kNumSlots]{},*characterRaw[skl::kNumSlots]{},*precisionRaw[skl::kNumSlots]{},*echoRightRaw[skl::kNumSlots]{};
    std::atomic<float>* mixRaw[skl::kNumSlots]{}, *gainRaw[skl::kNumSlots]{};
    std::vector<float> calibrationOutput;
    std::atomic<unsigned> calibrationEpoch{0};
    unsigned seenCalibrationEpoch=0;
    std::unique_ptr<skl::ModuleBase> mods[skl::kNumSlots][skl::kNumRackTypes];
    std::array<std::array<std::atomic<skl::ModuleBase*>,skl::kNumRackTypes>,skl::kNumSlots> modsLive{};
    std::array<std::atomic<bool>,skl::kNumSlots> lazyNeedAlloc{};
    std::unique_ptr<skl::ModuleBase> tuneModule;
    skl::LatencyAlignedBypass bypassDelay;
    int lastType[skl::kNumSlots];
    int maxBlock=512, preparedChannels_=2;
    double sampleRate_=48000;
    std::atomic<bool> prepared{false};
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> inputGain, outputGain;
    std::atomic<float> inPeak{0},outPeak{0},graphTop{16000},graphRate{48000};
    std::array<std::atomic<float>,skl::kNumSlots> jetPeak{},exciterPeak{};
    std::array<std::atomic<int>,skl::kNumRackTypes> typeLatency{};
    std::array<std::atomic<int>,skl::kNumSlots> meterType{};
    std::array<std::atomic<float>,skl::kNumSlots> rackReduction{};
    std::array<std::array<std::atomic<float>,8>,skl::kNumSlots> bandReduction{};
    // UI-only shared clipboard; never accessed from the audio callback.
    struct EffectClipboard { std::mutex lock; SlotValues value; };
    static EffectClipboard& effectClipboard();
    std::vector<juce::String> undoStack,redoStack;
    juce::String snaps[2];
    int curSnap=0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SkellierProcessor)
};

