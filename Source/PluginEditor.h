#pragma once
#include "EmptySlotMotion.h"
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "Look.h"
#include "OriginalPanel.h"
#include "RackGeometry.h"
#include "ArtworkMotion.h"
#include "TypedControl.h"
#include "KeySuggestion.h"
#include <optional>

namespace skl::ui {

class KnobCell final : public juce::Component {
public:
    using Fmt = std::function<juce::String(double)>;
    KnobCell(const juce::String& label, juce::RangedAudioParameter& param, Fmt fmt, juce::Colour cap, juce::Colour pointer,
             double resetValue, double step = 0.0, bool compact = false);
    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void openInlineEditor();
    void dismissInlineEditor(bool commit);
    void setLightFace(bool light);
    void setSprite(int id);
    void setNativeFace(bool native, bool side=false) { nativeFace_=native; sideReadout_=side; resized(); repaint(); }
    bool controlGeometryValid() const noexcept;
    void refreshReadout(){const auto next=fmt_(slider.getValue());if(next!=text_){text_=next;repaint();}}
    const juce::String& readout() const noexcept{return text_;}
    void setBipolarLegend(float low,float high){if(low<0.f&&high>0.f){rangeLow=juce::String(low,0);rangeHigh="+"+juce::String(high,0);}}
    // Preserve the same host attachment while providing direct binary switches.
    struct ControlSlider final : juce::Slider {
        bool isSwitch() { return bool(getProperties().getWithDefault("colorSwitch",false)); }
        bool isChoice(){return getProperties().contains("modeChoices");}
        bool choicePopupGesture=false;
        std::function<bool(const juce::String&,float&)> typedParser;
        std::function<void()> onInlineEdit;
        std::function<void(bool coalesce)> onBeforeDiscreteEdit;
        void showTypedEntry(){
            if (onInlineEdit) { onInlineEdit(); return; }
            auto* dialog=new juce::AlertWindow(getTitle(),"Enter an exact value with its unit",juce::MessageBoxIconType::NoIcon,this);
            dialog->setAccessible(false);
            dialog->addTextEditor("value",getTextFromValue(getValue()));
            dialog->addButton("Apply",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
            juce::Component::SafePointer<ControlSlider> safe(this);juce::Component::SafePointer<juce::AlertWindow> box(dialog);
            dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,box](int result){
                if(result!=1||safe==nullptr||box==nullptr||!safe->typedParser)return;
                float value=0.f;if(safe->typedParser(box->getTextEditorContents("value"),value)){
                    if(std::abs(double(value)-safe->getValue())>1e-6&&safe->onBeforeDiscreteEdit)safe->onBeforeDiscreteEdit(false);
                    safe->setValue(value,juce::sendNotificationSync);
                }
                else juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Invalid value","Use a valid number and unit within the control's range.");
            }),true);
        }
        // Clicking a labeled position is idempotent, not a toggle. The
        // horizontal MixHead and compact SSL switches use left/right; other
        // binary keys use top/bottom. Keep the same Slider attachment/ID.
        void selectSwitchAt(juce::Point<float> point) {
            const bool horizontal=bool(getProperties().getWithDefault("tapeSelector",false))||bool(getProperties().getWithDefault("sslSwitch",false));
            const auto selected=skl::ui::rackgeo::binaryPosition(point.x,point.y,float(getWidth()),float(getHeight()),horizontal);
            if(selected>=0){
                if(std::abs(double(selected)-getValue())>1e-6&&onBeforeDiscreteEdit)onBeforeDiscreteEdit(false);
                setValue(double(selected),juce::sendNotificationSync);
            }
        }
        void mouseDown(const juce::MouseEvent& e) override {
            choicePopupGesture=false;
            if(getProperties().contains("fetRatio")&&!e.mods.isPopupMenu()){
                grabKeyboardFocus();
                const double next=std::clamp(int(e.position.y*5/std::max(1,getHeight())),0,4)*.25;
                if(std::abs(next-getValue())>1e-6&&onBeforeDiscreteEdit)onBeforeDiscreteEdit(false);
                setValue(next,juce::sendNotificationSync);
            }
            else if(isChoice()&&e.mods.isPopupMenu()){
                choicePopupGesture=true;
                const auto labels=juce::StringArray::fromTokens(getProperties()["modeChoices"].toString(),",","");
                juce::PopupMenu menu;menu.setLookAndFeel(&getLookAndFeel());
                for(int j=0;j<labels.size();++j)menu.addItem(j+1,labels[j],true,std::abs(getValue()-double(j)/std::max(1,labels.size()-1))<.001);
                juce::Component::SafePointer<ControlSlider> safe(this);
                auto options=juce::PopupMenu::Options().withTargetComponent(this);
                if(auto* parent=findParentComponentOfClass<juce::AudioProcessorEditor>())options=options.withParentComponent(parent);
                menu.showMenuAsync(options,[safe,count=labels.size()](int item){
                    if(safe!=nullptr&&item>0&&item<=count&&count>1){
                        const double next=double(item-1)/(count-1);
                        if(std::abs(next-safe->getValue())>1e-6&&safe->onBeforeDiscreteEdit)safe->onBeforeDiscreteEdit(false);
                        safe->setValue(next,juce::sendNotificationSync);
                    }
                });
            }
            else if(e.mods.isPopupMenu()&&typedParser){choicePopupGesture=true;showTypedEntry();}
            else if(isSwitch() && !e.mods.isPopupMenu()){grabKeyboardFocus();selectSwitchAt(e.position);}
            else juce::Slider::mouseDown(e);
        }
        void mouseDrag(const juce::MouseEvent& e) override {
            if(isSwitch()&&bool(getProperties().getWithDefault("tapeSelector",false))&&!e.mods.isPopupMenu()){
                selectSwitchAt({std::clamp(e.position.x,0.f,float(std::max(0,getWidth()-1))),float(getHeight())*.5f});
            }else if(!isSwitch()&&!choicePopupGesture&&!e.mods.isPopupMenu()&&!getProperties().contains("fetRatio"))juce::Slider::mouseDrag(e);
        }
        void mouseUp(const juce::MouseEvent& e) override { if(!isSwitch()&&!choicePopupGesture&&!e.mods.isPopupMenu()&&!getProperties().contains("fetRatio"))juce::Slider::mouseUp(e);choicePopupGesture=false; }
        void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override {
            if (getProperties().contains("tuneDetune") && isEnabled() && !e.mods.isAnyMouseButtonDown()) {
                const float raw = std::abs(wheel.deltaX) > std::abs(wheel.deltaY) ? -wheel.deltaX : wheel.deltaY;
                const float dir = raw * (wheel.isReversed ? -1.0f : 1.0f);
                if (std::abs(dir) > 1e-4f) {
                    const double notches = juce::jlimit(0.15, 2.0, std::abs(double(dir)) / 0.125);
                    const double stepHz = (e.mods.isShiftDown() ? 0.5 : 1.0) * (std::abs(double(dir)) >= 0.08 ? std::max(1.0, std::round(notches)) : notches);
                    const double stepNorm = (stepHz / 80.0) * (dir > 0.f ? 1.0 : -1.0);
                    const double next = juce::jlimit(0.0, 1.0, getValue() + stepNorm);
                    if (std::abs(next - getValue()) > 1e-6 && onBeforeDiscreteEdit) onBeforeDiscreteEdit(true);
                    setValue(next, juce::sendNotificationSync);
                    return;
                }
            }
            if (isScrollWheelEnabled() && isEnabled() && !e.mods.isAnyMouseButtonDown() && (std::abs(wheel.deltaX) > 1e-4f || std::abs(wheel.deltaY) > 1e-4f)) {
                if (onBeforeDiscreteEdit) onBeforeDiscreteEdit(true);
            }
            juce::Slider::mouseWheelMove(e, wheel);
        }
        void mouseDoubleClick(const juce::MouseEvent& e) override {
            if (getProperties().contains("tuneDetune") && !e.mods.isPopupMenu()) {
                if (isEnabled()) {
                    if (std::abs(0.5 - getValue()) > 1e-6 && onBeforeDiscreteEdit) onBeforeDiscreteEdit(false);
                    setValue(0.5, juce::sendNotificationSync);
                }
                return;
            }
            if(!isSwitch()&&!isChoice()&&!getProperties().contains("fetRatio")){
                if (isDoubleClickReturnEnabled() && isEnabled() && std::abs(getDoubleClickReturnValue() - getValue()) > 1e-6 && onBeforeDiscreteEdit)
                    onBeforeDiscreteEdit(false);
                juce::Slider::mouseDoubleClick(e);
            }
        }
    } slider;
private:
    juce::String label_, text_, rangeLow, rangeHigh;
    Fmt fmt_;
    bool compact_, lightFace_ = false, nativeFace_ = false, sideReadout_ = false;
    bool a4Dragging_ = false;
    float a4DragStartY_ = 0.f;
    double a4DragStartVal_ = 0.5;
    juce::String pendingUndoSnap_;
    double pendingUndoVal_ = 0.0;
    juce::RangedAudioParameter* a4Param_ = nullptr;
    std::unique_ptr<juce::TextEditor> inlineEditor;
    struct OutsideClickCatcher;
    std::unique_ptr<OutsideClickCatcher> outsideCatcher;
    juce::SliderParameterAttachment attachment;
};

class LcdDisplay final : public juce::Component {
public:
    void setText(const juce::String& t) { idle=t.toUpperCase();clearNotice(); }
    void setIdleText(const juce::String& t) {idle=t.toUpperCase();if(expires==0.)setDisplay(idle);}
    void setSpectrum(const std::array<float,skl::CryptSpectrum::graphBins>& values){spectrum=values;showSpectrum=true;repaint();}
    void clearSpectrum(){if(showSpectrum){showSpectrum=false;repaint();}}
    void setNotice(const juce::String& t,double now) { expires=now+3500.;setDisplay(t.toUpperCase()); }
    void update(double now){if(expires>0.&&now>=expires)clearNotice();}
    void clearNotice(){expires=0.;setDisplay(idle);}
    const juce::String& currentText()const noexcept{return text;}
    void paint(juce::Graphics&) override;
private:
    void setDisplay(const juce::String& value){if(text!=value){text=value;repaint();}}
    juce::String text,idle;
    std::array<float,skl::CryptSpectrum::graphBins> spectrum{};bool showSpectrum=false;
    double expires=0.;
};

class LevelMeter final : public juce::Component, public juce::SettableTooltipClient {
public:
    void setLevels(float inDb, float outDb,bool guard=false) {
        if(std::abs(inDb-inDb_)<.05f && std::abs(outDb-outDb_)<.05f&&guard==guard_)return;
        inDb_=inDb;outDb_=outDb;guard_=guard;repaint();
    }
    void paint(juce::Graphics&) override;
private:
    bool guard_=false;
    float inDb_ = -90.0f, outDb_ = -90.0f;
};

class PowerButton final : public juce::Button {
public:
    PowerButton() : juce::Button("Power") { setClickingTogglesState(true); }
    std::function<void(bool shiftHeld)> onRightClick;
    std::function<void()> onBeforeLeftClick;
    bool soloed = false;
    bool dimmedBySolo = false;
    void mouseDown(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu()) {
            if (onRightClick) onRightClick(e.mods.isShiftDown());
            return;
        }
        if (e.mods.isLeftButtonDown() && onBeforeLeftClick) onBeforeLeftClick();
        juce::Button::mouseDown(e);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu()) return;
        juce::Button::mouseUp(e);
    }
    void paintButton(juce::Graphics&, bool hover, bool down) override;
};

class SlotComponent final : public juce::Component, public juce::DragAndDropTarget {
public:
    static constexpr int kWidth = rackgeo::width(true), kHeight = 662, kHeaderHeight = 20;
    int preferredWidth() const { return getWidth()>0?getWidth():kWidth; }
    SlotComponent(SkellierProcessor&, int index);
    ~SlotComponent() override;
    int currentType() const { return type; }
    void rebuild();
    void setEditMode(bool enabled);
    void setMeter(float gainReductionDb);
    void setOutputPeak(float peak);
    void pollIdentitySignal(bool visible,bool enabled,double now);
    void syncSolo();
    void syncPowerVisual();
    void advanceArtworkMotion(float seconds,bool visible,bool enabled,float signal=0.f);
    juce::Rectangle<int> artworkMotionBounds() const;
    bool advanceEmptyLid(float seconds,bool visible,bool open);
    // Shared by the live selector, session restore and real editor harness.
    void setArtworkChoice(int choice);
    void syncArtwork();
    bool artworkLayoutIsValid() const;
    bool exerciseSpriteBindings();
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }
    void clearDragFeedback();
    int insertionBoundary() const noexcept;
    int dragPreviewType() const noexcept { return draggedModule; }
    void syncTransientState();
    juce::String rackDragDescription() const;
    bool acceptsDrop(const SourceDetails&,bool copy) const;
    void showSlotMenu(juce::Point<int> anchor={-1,-1},bool context=false);
    void setSelectedCrypt(bool selected){if(selectedCrypt!=selected){selectedCrypt=selected;repaint();}}
    void prewarmPanelWidth(int width);
    void setFastResize(bool fast) noexcept { fastResize=fast; }
    std::function<void(int)> onRemoveCrypt;
    void showModulePresetMenu();
    void chooseEffectPresetFile(bool save);
    void saveNamedEffectPreset();
    void pollPresetWrite();
    skellcore::presets::PresetWriteWorker::Ticket pendingEffectWrite;
    int pendingEffectType=skl::Empty;
    std::unique_ptr<juce::AlertWindow> namedEffectDialog;
    bool beginKeyAnalysis(const juce::File& file); // shared file-picker and native QA entrypoint
    std::unique_ptr<juce::FileChooser> effectPresetChooser;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent& e) override { mouseMove(e);if(type==skl::Empty)repaint(); }
    void mouseExit(const juce::MouseEvent&) override { if(type==skl::Empty||tuneHover>=0){tuneHover=-1;repaint();} }
    std::function<void(int)> onSelected;
    std::function<void(const juce::String&)> onNotice;
    void mouseDrag(const juce::MouseEvent&) override;
    bool isInterestedInDragSource(const SourceDetails&) override;
    void itemDragEnter(const SourceDetails&) override;
    void itemDragMove(const SourceDetails&) override;
    void itemDragExit(const SourceDetails&) override;
    void itemDropped(const SourceDetails&) override;
private:
    void paintEmpty(juce::Graphics&, juce::Rectangle<float>);
    void paintFaceplate(juce::Graphics&, juce::Rectangle<float>);
    void paintNativeFace(juce::Graphics&);
    void ensurePanelCached(int width,int height,bool editMode,juce::Image& out) const;
    void selectPanelCache(int width,int height);

    SkellierProcessor& proc;
    int index, type = 0, tuneHover=-1, draggedModule=0;
    bool selectTuneKey(juce::Point<float>,bool commit);
    bool showTuneMenu(juce::Point<float>);
    void chooseKeyAnalysisFile();
    void pollKeyAnalysis();
    struct KeyAnalysisState {
        std::atomic<bool> cancelled{false}, complete{false};
        KeySuggestion result; uint32_t revision=0; float root=0,scale=0;
    };
    std::shared_ptr<KeyAnalysisState> keyAnalysis;
    std::unique_ptr<juce::ThreadPool> keyWorker;
    std::unique_ptr<juce::FileChooser> keyChooser;
    enum class DropAction { none, add, move, swap, copy, replace, insertBefore, insertAfter };
    DropAction libraryDropAction(juce::Point<int>) const;
    DropAction dropAction=DropAction::none;
    int shownKeyState=0;
    bool selectedCrypt=false, dimmedBySolo=false;
    bool dragOver = false, dragging = false, shownPower=true, editing=false, fastResize=false;
    uint32_t observedRevision=0, calloutRevision=0;
    juce::Component::SafePointer<juce::CallOutBox> activeCallout;
    bool actionStillValid(int expected,uint32_t revision) const noexcept {return proc.slotType(index)==expected&&proc.slotRevision(index)==revision;}
    float needle = 0.0f, shownNeedle = -1.0f;
    double lastMeterTime=0;
    float outputDb=-60.f;
    ArtworkMotion artworkMotion;
    float busRunner=0.f;int busTarget=0;
    IdentitySignalDisplay identityDisplay;
    double lastIdentityFrame=0.;
    uint32_t lastIdentitySequence=0;
    EmptySlotMotion emptyLid;
    skl::NativeValues shownNative{};int shownNativeModel=-2;bool shownNativeBlocked=false;
    std::vector<std::unique_ptr<KnobCell>> cells;
    std::vector<juce::Rectangle<int>> sectionRects;
    juce::Rectangle<int> vuRect, footRect;
    int appliedArtworkChoice = -1, nativeChoice = 0;
    juce::Rectangle<int> panelBounds;
    juce::Image panelCache, alternateEditCache;
    juce::TextButton artButton{"FINISH"}, advancedButton{"ENGINE"}, modulePresetButton{"PRESET"}, setupButton{"SETUP"};
    struct ModeHitButton final:juce::Button {
        ModeHitButton():juce::Button("Flang mode"){setMouseCursor(juce::MouseCursor::PointingHandCursor);}
        void paintButton(juce::Graphics& g,bool hover,bool down) override {
            if(hover||down){g.setColour(juce::Colours::white.withAlpha(down?.13f:.07f));g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(2),2.f);}
        }
    };
    std::array<ModeHitButton,4> flangModes;
    std::array<ModeHitButton,2> skellayModes;
    PowerButton powerBtn;
    std::unique_ptr<juce::ButtonParameterAttachment> powerAtt;
    juce::TextButton leftBtn{"<"}, rightBtn{">"}, removeBtn{"x"}, soloBtn{"S"};
};

class RackStrip final : public juce::Component, public juce::DragAndDropTarget {
public:
    explicit RackStrip(SkellierProcessor&);
    static constexpr int kGap = rackgeo::gap, kPad = rackgeo::pad;
    void setLibraryMode(bool visible){if(libraryMode!=visible){libraryMode=visible;resized();}}
    void resized() override;
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    rackgeo::PackedRack geometry() const;
    int displayedCount=4;
    void expose(int slot){displayedCount=std::clamp(std::max(displayedCount,slot+1),4,skl::kNumSlots);resized();}
    bool isInterestedInDragSource(const SourceDetails&) override;
    void itemDragMove(const SourceDetails&) override;
    void itemDragExit(const SourceDetails&) override;
    void itemDropped(const SourceDetails&) override;
    bool libraryMode=true;
    std::array<std::unique_ptr<SlotComponent>, skl::kNumSlots> slots;
};

class ModuleTile final : public juce::Component {
public:
    ModuleTile(int moduleType, std::function<void(int)> onSelect, std::function<void(int)> onAdd);
    int type;
    bool selected = false;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent& e) override { if (e.mods.isLeftButtonDown()&&!e.mods.isPopupMenu()){grabKeyboardFocus();if(onSelect)onSelect(type);} }
    bool keyPressed(const juce::KeyPress& key) override {if(key==juce::KeyPress::returnKey){activate();return true;}return false;}
    void focusGained(FocusChangeType) override {repaint();}
    void focusLost(FocusChangeType) override {repaint();}
    void mouseDoubleClick(const juce::MouseEvent& e) override { if(e.mods.isLeftButtonDown()&&!e.mods.isPopupMenu())activate(); }
    void mouseEnter(const juce::MouseEvent&) override {repaint();}
    void mouseExit(const juce::MouseEvent&) override {repaint();}
    void activate(){if(onAdd)onAdd(type);}
    void mouseDrag(const juce::MouseEvent&) override;
    juce::Image dragPreview();
private:
    std::function<void(int)> onSelect, onAdd;
};

class LibraryPanel final : public juce::Component {
public:
    explicit LibraryPanel(SkellierProcessor&);
    void resized() override;
    void paint(juce::Graphics&) override;
    std::function<void(int)> onAdded;
    void selectCategory(int button,bool extend);
    std::function<void(const juce::String&)> onNotice;
private:
    static constexpr int rowHeight=54, listTop=142;
    void refresh(bool restart=false);
    void select(int type);
    void paintHardware(juce::Graphics&);
    juce::Image hardwareCache;
    SkellierProcessor& proc;
    juce::TextButton cats[5];
    juce::TextEditor search;
    juce::Component tileContent;
    juce::Viewport tileViewport;
    juce::OwnedArray<ModuleTile> tiles;
    juce::Label infoLabel,emptyResults;
    unsigned categoryMask=0;
    int selectedType = 0;
};

class PathStrip final : public juce::Component {
public:
    explicit PathStrip(SkellierProcessor& p);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void resized() override;
    void setVisibleRange(int first,int last);
    void setFocusedSlot(int slot){if(focusedSlot!=slot){focusedSlot=slot;repaint();}}
    std::function<void(int)> onNavigate;
    std::function<void(int)> onPage;
    int slotAt(juce::Point<int>) const;
private:
    void updateHitRects();
    SkellierProcessor& proc;
    std::array<juce::Rectangle<int>,skl::kNumSlots> hitRects{};
    juce::TextButton previous{"<"}, next{">"};
    juce::String rangeText{"A - D"};
    int focusedSlot=0;
};

class StripButton final : public juce::TextButton {
public:
    std::function<void()> onDelete;
    void mouseDown(const juce::MouseEvent& e) override;
};

class RackUI final : public juce::Component,
                     private juce::AudioProcessorValueTreeState::Listener,
                     private juce::AsyncUpdater,
                     private juce::Timer,
                     private juce::ScrollBar::Listener {
public:
    static constexpr int kW = 1260, kH = 842;
    // Logical geometry: zoom never alters parameter state.
    static constexpr int rackY=110, rackH=666, libraryX=8, libraryY=103, libraryW=224, libraryH=675;
    static constexpr int visibleRackX=rackgeo::left(true), hiddenRackX=rackgeo::left(false);
    bool fittedRackIsValid() const;
    explicit RackUI(SkellierProcessor&);
    ~RackUI() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    std::function<void(float)> onScale;
    // Same live update used by the timer; lets the real-editor test capture measured I/O.
    void refreshLiveState(){const juce::ScopedValueSetter<bool> capture(captureIdentitySignal,true);timerCallback();}
    void clearNotice(){lcd.clearNotice();}
    void clearDragFeedback();
    void syncAllSolo();
    void syncScaleButtons(float);
    void setFastResizeMode(bool fast);
    void ensureChassisCached(bool libVisible);
    void setEditMode(bool enabled);
    void setLibraryVisible(bool visible);
    bool isLibraryVisible() const noexcept { return libraryVisible; }
    bool libraryLayoutIsValid() const;
    void revealSlot(int slot);
    bool slotIsFullyVisible(int slot) const;
    void snapRackScroll();
private:
    void refreshRackNavigation();
    void selectCrypt(int);
    void removeCryptAt(int);
    int selectedSlot=-1;
    void scrollBarMoved(juce::ScrollBar*,double start) override;
    void pageRack(int direction);
    void paintChassis(juce::Graphics&);
    std::array<juce::Image,2> chassisCaches;
    void parameterChanged(const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override;
    void timerCallback() override;
    double lastArtworkTick=0.0;
    bool captureIdentitySignal=false;
    void say(const juce::String&);
    void rebuildStripButtons();
    void showMoreStrips();
    void closeStripDrawer();
    void saveNamedStrip(const juce::String&);
    void refreshPresetDisplay(bool force=false);
    void rebuildRackPresetMenu(bool scan=true);
    std::vector<juce::File> savedRackPresets;
    juce::File activeRackPreset;
    std::optional<SkellierProcessor::RackPresetIdentity> activeRackIdentity;
    void saveNamedRackPreset();
    void pollRackPresetWrite();
    skellcore::presets::PresetWriteWorker::Ticket pendingRackWrite;
    juce::String pendingRackSnapshot;
    std::unique_ptr<juce::AlertWindow> namedRackDialog;
    SkellierProcessor& proc;
    int shownSolo=-1,presetRefreshTicks=0,scrollSettleTicks=0;
    float inShown = -90.0f, outShown = -90.0f;
    juce::TextButton prevPreset{"<"}, nextPreset{">"}, snapA{"A"}, snapB{"B"}, snapCopy{"COPY"},
        undoBtn{"UNDO"}, redoBtn{"REDO"}, clearBtn{"CLEAR"}, bypassBtn{"BYPASS"};
    juce::TextButton scaleBtn{"SIZE"}, outputOptions{"LEVELS"},themeBtn{"THEME"};
    juce::TextButton updateBtn{"UPDATE"};
    int shownTheme=-2;
    float currentScale=.8f;
    juce::TextButton stripsToggle{"STRIPS"}, editToggle{"EDIT"}, libraryToggle{"HIDE LIBRARY"}, soloClearBtn{"SOLO"};
    bool editing=false, libraryVisible=true, fastResize=false;
    struct StripDrawer final : juce::Component {
        void paint(juce::Graphics& g) override {
            if(getWidth()<=0||getHeight()<=0)return;
            if(!shell.isValid()||shell.getWidth()!=getWidth()*2||shell.getHeight()!=getHeight()*2){
                shell=juce::Image(juce::Image::ARGB,getWidth()*2,getHeight()*2,true,juce::SoftwareImageType());
                juce::Graphics cached(shell);cached.addTransform(juce::AffineTransform::scale(2.f));
                auto r=getLocalBounds().toFloat();paintHardwarePlate(cached,r.reduced(1.f),Colour(0xff3b342b),true,5.f,3.f);
                paintRecessedWindow(cached,r.reduced(5.f),3.f);
                paintScrew(cached,8.f,r.getCentreY(),3.f,.9f);paintScrew(cached,r.getRight()-8.f,r.getCentreY(),3.f,1.4f);
            }
            g.drawImage(shell,getLocalBounds().toFloat());
        }
        juce::Image shell;
    } stripDrawer;
    struct RackMemoryBox final:juce::ComboBox {
        std::function<void()> beforeShow;
        void showPopup() override {if(beforeShow)beforeShow();juce::ComboBox::showPopup();}
    } presetBox;
    void chooseRackPresetFile(bool save);
    std::unique_ptr<juce::FileChooser> rackPresetChooser;
    std::unique_ptr<juce::ButtonParameterAttachment> bypassAtt;
    std::unique_ptr<juce::MouseListener> bypassUndoListener;
    LcdDisplay lcd;
    uint32_t lastProbeSequence=0;double lastProbeTime=0.,lastSpectralTime=0.;int lastProbeSlot=-1;
    LevelMeter meters;
    KnobCell inKnob, outKnob;
    juce::Label stripsLabel;
    juce::TextButton defaultStrip{"DEFAULT"}, saveStripBtn{"SAVE STRIP"},moreStrips{"MORE"};
    juce::TextEditor stripName;
    juce::OwnedArray<StripButton> stripButtons;
    LibraryPanel library;
    RackStrip strip;
    struct RackViewport final : juce::Viewport {
        std::function<void()> onViewChanged;
        void paint(juce::Graphics& g) override { g.fillAll(Colour(0xff070605)); }
        void visibleAreaChanged(const juce::Rectangle<int>&) override {if(onViewChanged)onViewChanged();}
    } viewport;
    struct RackScroll final : juce::ScrollBar {
        RackScroll():juce::ScrollBar(false){}
        std::function<void()> onRelease;
        void mouseUp(const juce::MouseEvent& e) override {juce::ScrollBar::mouseUp(e);if(onRelease)onRelease();}
        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override {
            if (!isEnabled() || getMaximumRangeLimit() <= getCurrentRangeSize()) return;
            const float raw = std::abs(wheel.deltaX) > std::abs(wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
            const float d = raw * (wheel.isReversed ? -1.0f : 1.0f);
            if (std::abs(d) > 1e-4f)
                setCurrentRangeStart(getCurrentRangeStart() - double(d) * 360.0);
        }
    } rackScroll;
    juce::TextButton rackPrev{"<"}, rackNext{">"};
    juce::Label rackPosition;
    juce::TextButton addCrypt{"+"}, removeCrypt{"-"};
};

} // namespace skl::ui

class SkellierEditor final : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::Timer {
public:
    explicit SkellierEditor(SkellierProcessor&);
    ~SkellierEditor() override;
    void paint(juce::Graphics& g) override { g.fillAll(skl::ui::pal::chassis); }
    void resized() override;
    void dragOperationEnded(const juce::DragAndDropTarget::SourceDetails&) override;
    void parentHierarchyChanged() override;
private:
    void timerCallback() override;
    void applyScale(float z, bool persist = false);
    static void saveUserUiScale(float z);
    struct ResizeOverlay final : juce::Component {
        ResizeOverlay() { setOpaque(true); setInterceptsMouseClicks(false, false); }
        void setImage(juce::Image im) { snap = std::move(im); }
        void clear() { snap = {}; }
        void paint(juce::Graphics& g) override {
            if (!snap.isValid()) { g.fillAll(skl::ui::pal::chassis); return; }
            g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
            g.setOpacity(1.f);
            g.drawImage(snap, getLocalBounds().toFloat());
        }
        juce::Image snap;
    } resizeOverlay;
    float pendingResizeScale = 1.0f;
    bool hasPendingResizeScale = false;
    bool applyingScale = false, scaleDirty = false, resizingOverlay = false;
    skl::ui::SkellierLook look;
    std::unique_ptr<skl::ui::RackUI> ui;
};

