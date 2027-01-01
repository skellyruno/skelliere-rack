#include "PluginEditor.h"
#include <SkellCore/ReleaseUpdates.h>
#include "MeterCalibration.h"
#include "AdvancedPanel.h"
#include "NativePanel.h"
#include "IdentityPanels.h"
#include "CoffinBay.h"
#include "SignatureEffects.h"
#include "KeyFileAnalysis.h"
#include <map>
#include <SkellCore/PresetWorkflow.h>

using namespace skl;
using namespace skl::ui;
using juce::Graphics;
using juce::Rectangle;

static juce::String slotLetter(int i) { return juce::String(i+1); }
static int textWidth(const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidthInt(f, s); }

// Managed local directories are shared by the chooser and preset menus.
static juce::File presetFolder(bool effect){
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Skell Audio").getChildFile("Skelliere Rack")
        .getChildFile(effect?"Effect Presets":"Rack Presets");
}
static juce::File presetStartFile(bool save, bool effect){
    auto dir=presetFolder(effect);
    if(dir.createDirectory().failed())return juce::File::getSpecialLocation(juce::File::tempDirectory);
    return save?dir.getNonexistentChildFile(effect?"New effect":"New rack",effect?".skelleffect":".skellrack",false):dir;
}
// Menu opens use a completed snapshot and request the next scan. All disk
// enumeration and XML metadata reads happen on the processor-owned worker.
void SkellierProcessor::refreshPresetIndex(){
    presetIndex.request({{presetFolder(false),"*.skellrack","RACK",Empty,Empty+1,-1},
        {presetFolder(true),"*.skelleffect","SKELL_EFFECT",Empty+1,kNumRackTypes,1}});
}
static std::vector<juce::File> userPresetFiles(SkellierProcessor& proc,int type=Empty){
    proc.refreshPresetIndex();return proc.presetIndex.files(type,presetFolder(type!=Empty));
}
static constexpr int userPresetFirst=2000, saveNamedPresetId=1003;
static void preparePresetNameDialog(juce::AlertWindow& dialog,juce::Component& parent,const juce::String& initial){
    dialog.setColour(juce::AlertWindow::backgroundColourId,Colour(0xff211e19));
    dialog.setColour(juce::AlertWindow::textColourId,Colour(0xffe5d9bf));
    dialog.setColour(juce::AlertWindow::outlineColourId,Colour(0xff746348));
    skellcore::presets::prepareNamedDialog(dialog,parent,initial,false);
}

// A single measured aggregate output peak, not invented stereo channels.
static void paintMixHeadPeak(Graphics& g,Rectangle<float> r,float db,bool plate){
    const auto track=r.reduced(7.f,0.f).withTrimmedTop(31.f).withTrimmedBottom(31.f);
    constexpr int n=32;const float step=track.getHeight()/n;
    if(plate){
        paintHardwarePlate(g,r,Colour(0xff312521),false,3.f,2.5f);
        paintRecessedWindow(g,r.reduced(4.f),2.f);
        g.setColour(Colour(0xffe1cfb0));g.setFont(font(9.f,true));
        g.drawText("OUT",r.withTrimmedTop(8).withHeight(14),juce::Justification::centred);
        g.setFont(font(7.2f));
        for(int i=0;i<=5;++i){float y=track.getY()+i*track.getHeight()/5.f;g.drawText(juce::String(-i*12),Rectangle<float>(track.getRight()-13,y-5,15,10),juce::Justification::centred);}
        return;
    }
    const int lit=juce::jlimit(0,n,int(std::ceil((db+60.f)*n/60.f)));
    for(int i=0;i<n;++i){
        auto b=Rectangle<float>(track.getX(),track.getBottom()-(i+1)*step,track.getWidth()-15.f,step-1.2f);
        auto c=i>=29?Colour(0xffff4b25):i>=23?Colour(0xffffc45c):Colour(0xffd9b65a);
        if(i>=lit)c=Colour(0xff35291d);
        g.setGradientFill(juce::ColourGradient::vertical(c.brighter(.28f),b.getY(),c.darker(.46f),b.getBottom()));g.fillRoundedRectangle(b,.6f);
    }
    g.setColour(Colour(0xffe6d1a4));g.setFont(font(9.f,true));g.drawText(db<=-60.f?juce::String("-INF"):juce::String(db,1),r.withY(r.getBottom()-27).withHeight(13),juce::Justification::centred);
    g.setFont(font(7.5f));g.drawText("dBFS",r.withY(r.getBottom()-14).withHeight(10),juce::Justification::centred);
}

static void paintMixHeadBadge(Graphics& g,Rectangle<float> r){
    paintHardwarePlate(g,r,Colour(0xff372a22),false,4.f,3.f);
    const auto glass=r.reduced(5.f);paintRecessedWindow(g,glass,2.f);
    auto lcd=glass.reduced(4.f);g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff5b6025),lcd.getY(),Colour(0xff202b0f),lcd.getBottom()));g.fillRoundedRectangle(lcd,1.2f);
    g.setColour(Colour(0xffbbc96a).withAlpha(.20f));for(int y=int(lcd.getY()+1);y<int(lcd.getBottom());y+=3)g.drawHorizontalLine(y,lcd.getX()+2,lcd.getRight()-2);
    g.setColour(Colour(0xffa9b976));g.setFont(font(8.f,true).withExtraKerningFactor(.07f));g.drawFittedText("4X TAPE  /  12 SAMPLES",lcd.withY(lcd.getBottom()-12.f).withHeight(11.f).toNearestInt(),juce::Justification::centred,1);
    g.setColour(Colour(0xffe8ecd0).withAlpha(.13f));g.fillRect(lcd.reduced(1.f).withHeight(2.f));
}

static Rectangle<int> mixHeadBadgeBounds(int width){return {12,tallPanelY(100),width-24,tallPanelY(162)-tallPanelY(100)};}
static void paintMixHeadReadout(Graphics& g,Rectangle<float> r,float input,float drive,float output){
    auto lcd=r.reduced(9.f);const float cw=lcd.getWidth()/3.f;
    const juce::String labels[]={"IN dB","DRIVE %","OUT dB"};
    const juce::String vals[]={juce::String(input,1),juce::String(drive*100.f,0),juce::String(output,1)};
    for(int i=0;i<3;++i){auto col=lcd.withX(lcd.getX()+i*cw).withWidth(cw);g.setColour(Colour(0xffa9b976));g.setFont(font(8.f,true));g.drawFittedText(labels[i],col.withHeight(12.f).toNearestInt(),juce::Justification::centred,1);
        g.setColour(Colour(0xffe7f4a2));g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(),17.f,juce::Font::bold)));g.drawFittedText(vals[i],col.withY(col.getY()+13.f).withHeight(22.f).toNearestInt(),juce::Justification::centred,1);
        if(i<2){g.setColour(Colour(0xffa9b976).withAlpha(.22f));g.drawVerticalLine(int(col.getRight()),col.getY()+3.f,col.getY()+34.f);}
    }
}

static void paintHushMeter(Graphics& g,Rectangle<float> r,float db,bool plate,float maxDb=24.f){
    auto track=r.reduced(12,0).withTrimmedTop(27).withTrimmedBottom(22);track.setWidth(16.f);
    if(plate){paintHardwarePlate(g,r,Colour(0xff29343a),false,5.f,3.f);paintRecessedWindow(g,track,2);g.setFont(font(9.5f,true));g.setColour(Colour(0xffcbd5cf));g.drawText("GR dB",r.withHeight(24),juce::Justification::centred);for(int i=0;i<=4;++i){float y=track.getY()+track.getHeight()*i*.25f;g.setColour(Colour(0xff80908d));g.drawHorizontalLine(int(y),track.getRight()+3,track.getRight()+8);g.drawText(juce::String(int(i*maxDb*.25f)),Rectangle<float>(track.getRight()+10,y-7,22,14),juce::Justification::centredLeft);}}
    else {const float v=juce::jlimit(0.f,1.f,std::abs(db)/maxDb);auto bar=track.reduced(2).withHeight(track.reduced(2).getHeight()*v);g.setGradientFill(juce::ColourGradient::vertical(Colour(0xffe0ffad),bar.getY(),Colour(0xffa3d86b),bar.getBottom()));g.fillRoundedRectangle(bar,1);}
}
// Two independent real meter scales: gain reduction in dB and output peak in dBFS.
static void paintSSLReduction(Graphics& g,Rectangle<float> r,float db,float peak,bool plate){
    // Slim console-style LED banks, engraved directly into the panel. Both
    // lanes use measured telemetry: gain reduction and aggregate output peak.
    const float left=r.getX()+5.f,width=r.getWidth()-10.f;const int n=16;const float step=width/n;
    auto line=[&](float y,const char* label,float value,int lit,bool output){
        auto track=Rectangle<float>(left-1,y+12.f,width+2,7.f);
        if(plate){g.setColour(Colour(0xff090d0c));g.fillRoundedRectangle(track,1.2f);g.setColour(Colour(0xff565c54));g.drawRoundedRectangle(track.expanded(.65f),1.2f,.6f);return;}
        g.setColour(Colour(0xffd5d8cd));g.setFont(font(8.1f,true));
        g.drawText(label,left,y,width*.63f,11,juce::Justification::centredLeft);
        g.drawText((output&&value<=-60.f)?juce::String("-INF"):juce::String(value,1),left+width*.55f,y,width*.45f,11,juce::Justification::centredRight);
        for(int i=0;i<n;++i){const float d=juce::jmin(4.1f,step-1.f);const auto v=Rectangle<float>(left+i*step+(step-d)*.5f,y+13.3f,d,d);const bool on=i<lit;const auto c=output?(i>=14?Colour(0xffef6150):i>=11?Colour(0xffd8ae44):Colour(0xff73cb67)):Colour(0xffe6ad51);
            g.setGradientFill(juce::ColourGradient::vertical(on?c.brighter(.32f):Colour(0xff30342a),v.getY(),on?c.darker(.42f):Colour(0xff161915),v.getBottom()));g.fillEllipse(v);}
    };
    line(r.getY()+2,"GR dB",std::abs(db)<.05f?0.f:-std::abs(db),juce::jlimit(0,n,int(std::ceil(std::abs(db)*n/20.f))),false);
    line(r.getY()+27,"OUT dBFS",peak,juce::jlimit(0,n,int(std::ceil((peak+60.f)*n/60.f))),true);
    if(plate){g.setColour(Colour(0xff83897f).withAlpha(.67f));g.setFont(font(7.f));const char* ticks[]={"-60","-40","-20","0"};for(int i=0;i<4;++i){float x=left+i*width/3.f;auto label=Rectangle<float>(x-12,r.getY()+48.f,24,10);if(i==0)label.setX(left-1);if(i==3)label.setRight(left+width);g.drawFittedText(ticks[i],label.toNearestInt(),i==0?juce::Justification::centredLeft:i==3?juce::Justification::centredRight:juce::Justification::centred,1);}}
}
// Real post-effect aggregate peak, red LED ladder like the rack hardware.
static void paintDopePeak(Graphics& g,Rectangle<float> r,float db,bool plate){
    const auto track=r.reduced(10.f,0).withTrimmedTop(37.f).withTrimmedBottom(36.f);
    const int n=32;const float step=track.getHeight()/n;
    if(plate){paintHardwarePlate(g,r,Colour(0xff35322d),false,3.f,2.f);paintRecessedWindow(g,r.reduced(4.f),2.f);g.setColour(Colour(0xffddd7ce));g.setFont(font(10.f,true));g.drawText("OUTPUT",r.withY(r.getY()+9).withHeight(16),juce::Justification::centred);return;}
    const int lit=juce::jlimit(0,n,int(std::ceil((db+60.f)*n/60.f)));
    for(int i=0;i<n;++i){auto b=Rectangle<float>(track.getX(),track.getBottom()-(i+1)*step,track.getWidth()*.68f,step-1.2f);const auto c=i<lit?Colour(0xffff3e22):Colour(0xff391714);g.setGradientFill(juce::ColourGradient::vertical(c.brighter(.25f),b.getY(),c.darker(.55f),b.getBottom()));g.fillRoundedRectangle(b,.7f);}
    g.setColour(Colour(0xffbcb6a7));g.setFont(font(7.4f));for(int i=0;i<=3;++i){const float yy=track.getY()+i*track.getHeight()/3.f;g.drawText(juce::String(-i*20),Rectangle<float>(track.getX()+track.getWidth()*.70f,yy-5,track.getWidth()*.32f+3,11),juce::Justification::centredLeft);}
    g.setColour(Colour(0xfff1b8a0));g.setFont(font(9.f,true));g.drawText(db<=-60.f?"-INF":juce::String(db,1),r.withY(r.getBottom()-32).withHeight(14),juce::Justification::centred);
    g.setFont(font(8.f));g.drawText("dBFS",r.withY(r.getBottom()-18).withHeight(12),juce::Justification::centred);
}
// =================================================================== KnobCell
KnobCell::KnobCell(const juce::String& label, juce::RangedAudioParameter& param, Fmt fmt, juce::Colour cap, juce::Colour pointer,
                   double resetValue, double step, bool compact)
    : label_(label.toUpperCase()), fmt_(std::move(fmt)), compact_(compact), a4Param_(&param), attachment(param, slider) {
    slider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters(juce::degreesToRadians(225.0f), juce::degreesToRadians(495.0f), true);
    slider.setMouseDragSensitivity(180);
    slider.setScrollWheelEnabled(true);
    slider.setDoubleClickReturnValue(true, resetValue);
    slider.setTitle(label);
    slider.getProperties().set("cap", (int) cap.getARGB());
    slider.getProperties().set("ptr", (int) pointer.getARGB());
    if (step > 0.0) slider.setRange(slider.getMinimum(), slider.getMaximum(), step);
    slider.onValueChange = [this] { text_ = fmt_(slider.getValue()); repaint(); };
    text_ = fmt_(slider.getValue());
    addAndMakeVisible(slider);
}

void KnobCell::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) {
    if (slider.getProperties().contains("tuneDetune")) { slider.mouseWheelMove(e.getEventRelativeTo(&slider), wheel); return; }
    juce::Component::mouseWheelMove(e, wheel);
}
struct KnobCell::OutsideClickCatcher final : juce::MouseListener {
    KnobCell& owner;
    juce::Component::SafePointer<juce::Component> host;
    OutsideClickCatcher(KnobCell& o, juce::Component* h) : owner(o), host(h) {
        if (host != nullptr) host->addMouseListener(this, true);
    }
    ~OutsideClickCatcher() override {
        if (host != nullptr) host->removeMouseListener(this);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        if (!owner.inlineEditor) return;
        const auto* hit = e.originalComponent;
        if (hit != &owner && !owner.isParentOf(hit) && hit != owner.inlineEditor.get() && !owner.inlineEditor->isParentOf(hit))
            owner.dismissInlineEditor(false);
    }
};
void KnobCell::dismissInlineEditor(bool commit) {
    if (!inlineEditor) return;
    auto closing = std::move(inlineEditor);
    closing->onReturnKey = {};
    closing->onEscapeKey = {};
    closing->onFocusLost = {};
    outsideCatcher.reset();
    const auto txt = closing->getText();
    if (commit && slider.isEnabled() && slider.typedParser) {
        float norm = 0.f;
        if (slider.typedParser(txt, norm)) {
            if (std::abs(double(norm) - slider.getValue()) > 1e-6 && slider.onBeforeDiscreteEdit)
                slider.onBeforeDiscreteEdit(false);
            slider.setValue(norm, juce::sendNotificationSync);
        }
    }
    closing->setVisible(false);
    auto sharedClosing = std::make_shared<std::unique_ptr<juce::TextEditor>>(std::move(closing));
    juce::Component::SafePointer<KnobCell> safe(this);
    juce::MessageManager::callAsync([safe, sharedClosing] {
        sharedClosing->reset();
        if (safe != nullptr) safe->repaint();
    });
}
void KnobCell::openInlineEditor() {
    a4Dragging_ = false;
    if (!slider.getProperties().contains("tuneDetune") || !slider.isEnabled() || !slider.typedParser) return;
    if (inlineEditor) { inlineEditor->grabKeyboardFocus(); inlineEditor->selectAll(); return; }
    inlineEditor = std::make_unique<juce::TextEditor>("a4_inline");
    auto& ed = *inlineEditor;
    ed.setAccessible(false);
    ed.setMultiLine(false);
    ed.setReturnKeyStartsNewLine(false);
    ed.setFont(font(10.5f, true));
    ed.setColour(juce::TextEditor::backgroundColourId, Colour(0xff0b140d));
    ed.setColour(juce::TextEditor::textColourId, Colour(0xffc7f59a));
    ed.setColour(juce::TextEditor::highlightColourId, Colour(0xff355c32));
    ed.setColour(juce::TextEditor::highlightedTextColourId, Colour(0xfff2ffe0));
    ed.setColour(juce::TextEditor::outlineColourId, Colour(0xff6da360));
    ed.setColour(juce::TextEditor::focusedOutlineColourId, Colour(0xffc7f59a));
    ed.setJustification(juce::Justification::centred);
    ed.setIndents(2, 0);
    ed.setInputRestrictions(12, "0123456789.hzHZ ");
    ed.setText(slider.getTextFromValue(slider.getValue()), false);
    ed.setBounds(getLocalBounds().withTrimmedLeft(juce::jmax(0, getWidth() - 65)).reduced(2, 1));
    juce::Component::SafePointer<KnobCell> safe(this);
    ed.onReturnKey = [safe] { if (safe != nullptr) safe->dismissInlineEditor(true); };
    ed.onEscapeKey = [safe] { if (safe != nullptr) safe->dismissInlineEditor(false); };
    ed.onFocusLost = [safe] { if (safe != nullptr) safe->dismissInlineEditor(false); };
    addAndMakeVisible(ed);
    ed.grabKeyboardFocus();
    ed.selectAll();
    repaint();
    // Defer OutsideClickCatcher attachment to the next message-loop tick so the
    // mouseDown event that opened the inline editor doesn't immediately dismiss it.
    auto* edPtr = &ed;
    juce::MessageManager::callAsync([safe, edPtr] {
        if (safe == nullptr || safe->inlineEditor.get() != edPtr) return;
        safe->outsideCatcher = std::make_unique<OutsideClickCatcher>(*safe, safe->getTopLevelComponent());
    });
}
void KnobCell::mouseDown(const juce::MouseEvent& e) {
    if (slider.getProperties().contains("tuneDetune") && slider.isEnabled()) {
        if (e.mods.isPopupMenu()) { openInlineEditor(); return; }
        if (e.mods.isLeftButtonDown() && e.x >= getWidth() - 65) {
            a4Dragging_ = true;
            a4DragStartY_ = e.position.y;
            a4DragStartVal_ = slider.getValue();
            if (a4Param_ != nullptr) a4Param_->beginChangeGesture();
            if (slider.onDragStart) slider.onDragStart();
            return;
        }
    }
    juce::Component::mouseDown(e);
}
void KnobCell::mouseDrag(const juce::MouseEvent& e) {
    if (a4Dragging_ && slider.getProperties().contains("tuneDetune") && slider.isEnabled()) {
        const float dy = a4DragStartY_ - e.position.y;
        const double hzPerPx = e.mods.isShiftDown() ? 0.1 : 0.4;
        const double newVal = juce::jlimit(0.0, 1.0, a4DragStartVal_ + (double(dy) * hzPerPx) / 80.0);
        slider.setValue(newVal, juce::sendNotificationSync);
        return;
    }
    juce::Component::mouseDrag(e);
}
void KnobCell::mouseUp(const juce::MouseEvent& e) {
    if (a4Dragging_) {
        a4Dragging_ = false;
        if (slider.onDragEnd) slider.onDragEnd();
        if (a4Param_ != nullptr) a4Param_->endChangeGesture();
        return;
    }
    juce::Component::mouseUp(e);
}
void KnobCell::mouseDoubleClick(const juce::MouseEvent& e) {
    if (slider.getProperties().contains("tuneDetune")) {
        if (slider.isEnabled() && !e.mods.isPopupMenu()) {
            if (e.x >= getWidth() - 65) openInlineEditor();
            else {
                if (std::abs(0.5 - slider.getValue()) > 1e-6 && slider.onBeforeDiscreteEdit)
                    slider.onBeforeDiscreteEdit(false);
                slider.setValue(0.5, juce::sendNotificationSync);
            }
        }
        return;
    }
    juce::Component::mouseDoubleClick(e);
}
void KnobCell::setLightFace(bool light) {
    lightFace_ = light;
    slider.getProperties().set("lightFace", light);
    slider.repaint();
    repaint();
}

void KnobCell::setSprite(int) { slider.setSliderStyle(juce::Slider::RotaryVerticalDrag); }

void KnobCell::resized() {
    if(slider.getProperties().contains("tuneDetune")){slider.setBounds(getLocalBounds().withTrimmedLeft(35).withTrimmedRight(65).reduced(2,1));if(inlineEditor)inlineEditor->setBounds(getLocalBounds().withTrimmedLeft(juce::jmax(0,getWidth()-65)).reduced(2,1));return;}
    if(bool(slider.getProperties().getWithDefault("sslAux",false))&&!compact_){
        const int size=juce::jmax(1,juce::jmin(getWidth()/2,getHeight()-3,43));
        slider.setBounds(1,(getHeight()-size)/2,size,size);return;
    }
    if(bool(slider.getProperties().getWithDefault("sslSwitch",false))&&!compact_){
        const int size=juce::jmax(1,juce::jmin(getWidth()-4,getHeight()-11,43));
        slider.setBounds((getWidth()-size)/2,0,size,size);return;
    }
    if(bool(slider.getProperties().getWithDefault("sslOutput",false))&&!compact_){
        const int size=juce::jmax(1,juce::jmin(getWidth()-4,getHeight()-12,45));
        slider.setBounds((getWidth()-size)/2,0,size,size);return;
    }
    if(bool(slider.getProperties().getWithDefault("consoleCell",false))&&!compact_){
        const int size=juce::jmax(1,juce::jmin(getWidth()-2,getHeight()-20,bool(slider.getProperties().getWithDefault("dopeRow",false))?72:bool(slider.getProperties().getWithDefault("sslGain",false))?49:43));
        slider.setBounds((getWidth()-size)/2,juce::jmax(0,(getHeight()-size-20)/2),size,size);return;
    }
    if(bool(slider.getProperties().getWithDefault("hushFader",false))&&!compact_){slider.setBounds(5,3,getWidth()-10,getHeight()-36);return;}
    if(compact_){
        const int size=juce::jmax(1,juce::jmin(getHeight(),getWidth(),48));
        slider.setBounds(0,(getHeight()-size)/2,size,size);
    }else if(sideReadout_){
        const int size=juce::jmax(1,juce::jmin(getHeight()-4,getWidth()/2,96));
        slider.setBounds(6,(getHeight()-size)/2,size,size);
    }else{
        // Let the hardware dominate the smaller engraved legends. The
        // height cap leaves room for both label and value even in dense rows.
        const int limit=bool(slider.getProperties().getWithDefault("tapeSelector",false))?70:bool(slider.getProperties().getWithDefault("dopeSwitch",false))?76:getWidth()<90?62:getWidth()<125?86:104;
        const int size=juce::jmax(1,juce::jmin(getWidth()-4,getHeight()-30,limit));
        slider.setBounds((getWidth()-size)/2,juce::jmax(0,(getHeight()-size-30)/2),size,size);
    }
}
bool KnobCell::controlGeometryValid() const noexcept {
    const auto b=slider.getBounds();
    if(b.isEmpty()||!getLocalBounds().contains(b))return false;
    if(slider.getProperties().contains("tuneDetune"))return b.getWidth()>0;
    if(bool(slider.getProperties().getWithDefault("sslAux",false)))return b.getWidth()==b.getHeight()&&b.getRight()+15<getWidth();
    if(bool(slider.getProperties().getWithDefault("sslSwitch",false)))return b.getWidth()==b.getHeight()&&b.getBottom()+10<=getHeight();
    if(bool(slider.getProperties().getWithDefault("sslOutput",false)))return b.getWidth()==b.getHeight()&&b.getWidth()<=45&&b.getBottom()+11<=getHeight();
    if(bool(slider.getProperties().getWithDefault("consoleCell",false)))return b.getWidth()==b.getHeight()&&b.getWidth()<=(bool(slider.getProperties().getWithDefault("dopeRow",false))?72:bool(slider.getProperties().getWithDefault("sslGain",false))?49:43)&&b.getBottom()+18<=getHeight();
    if(bool(slider.getProperties().getWithDefault("hushFader",false))&&!compact_)return b.getBottom()+28<=getHeight();
    if(b.getWidth()!=b.getHeight())return false;
    if(compact_)return b.getWidth()<=48;
    if(sideReadout_)return b.getWidth()<=96&&b.getRight()+12<getWidth();
    const int limit=bool(slider.getProperties().getWithDefault("tapeSelector",false))?70:bool(slider.getProperties().getWithDefault("dopeSwitch",false))?76:getWidth()<90?62:getWidth()<125?86:104;
    return b.getWidth()<=limit&&b.getBottom()+29<=getHeight();
}

void KnobCell::paint(Graphics& g) {
    if(slider.getProperties().contains("tuneDetune")){auto b=getLocalBounds().toFloat();paintRecessedWindow(g,b,3);g.setColour(Colour(0xffc7f59a));g.setFont(font(10.f,true));g.drawText("A4",3,0,30,getHeight(),juce::Justification::centred);g.drawText(text_,getWidth()-65,0,63,getHeight(),juce::Justification::centred);return;}
    // The slider clips its own paint to its square. Render only the matching
    // outside portion of the cached knob shadow here, behind the child.
    // This keeps the original cap size while allowing a real cast shadow.
    if(!compact_&&!slider.isSwitch()&&!slider.getProperties().contains("fetRatio")&&!bool(slider.getProperties().getWithDefault("sslConsoleCap",false))&&!bool(slider.getProperties().getWithDefault("hushFader",false))&&!slider.getBounds().isEmpty()){
        juce::Graphics::ScopedSaveState save(g);
        const auto b=slider.getBounds().toFloat();
        const float capR=b.getWidth()*(b.getWidth()<61.f?.397f:.405f);
        const float shadowR=capR*192.f/132.f;
        g.excludeClipRegion(slider.getBounds());
        const int clipBottom=sideReadout_?getHeight():juce::jmin(getHeight(),slider.getBottom()+3);
        g.reduceClipRegion(0,0,getWidth(),clipBottom);
        g.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality);
        g.setOpacity(1.f);
        g.drawImage(capMount(),Rectangle<float>(b.getCentreX()-shadowR,b.getCentreY()-shadowR,2*shadowR,2*shadowR));
    }
    if (compact_) {
        auto r = getLocalBounds().withTrimmedLeft(slider.getRight() + 6);
        g.setColour(pal::ink); g.setFont(font(12.5f,false).withExtraKerningFactor(.065f));
        g.drawText(label_, r.removeFromTop(getHeight() / 2 + 2), juce::Justification::bottomLeft, false);
        g.setColour(pal::ink); g.setFont(font(12.0f));
        g.drawText(text_, r, juce::Justification::topLeft, false);
        return;
    }
    if(sideReadout_) {
        const auto readout=getLocalBounds().withTrimmedLeft(slider.getRight()+8).reduced(4,0);
        const int cy=getHeight()/2;
        g.setColour(lightFace_?Colour(0xff292219):pal::ink);g.setFont(font(13.5f,false).withExtraKerningFactor(.065f));
        g.drawFittedText(label_,readout.withY(cy-24).withHeight(21),juce::Justification::centred,1);
        auto pill=readout.withY(cy+1).withHeight(20).toFloat().reduced(4,0);
        paintRecessedWindow(g,pill,3.f);auto lens=pill.reduced(2.f);
        g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff101819),lens.getY(),Colour(0xff27332e),lens.getBottom()));g.fillRoundedRectangle(lens,2.f);
        paintRackLens(g,lens);
        g.setColour(Colour(0xffe0efcc));g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(),11.8f,juce::Font::plain)));
        g.drawFittedText(text_,pill.reduced(4,1).toNearestInt(),juce::Justification::centred,1);
        // Only display genuine bipolar endpoints. Bell's sweep and Q are
        // not relabeled as the reference concept's three shelving bands.
        if(rangeLow.isNotEmpty()&&slider.getY()>=8&&getHeight()-slider.getBottom()>=8){
            const auto b=slider.getBounds();
            g.setColour(lightFace_?Colour(0xff423426):Colour(0xffe0d6c3));g.setFont(font(10.5f));
            g.drawText("0",b.getX(),b.getY()-9,b.getWidth(),9,juce::Justification::centred,false);
            g.drawText(rangeLow,b.getX()-3,b.getBottom(),30,9,juce::Justification::centredLeft,false);
            g.drawText(rangeHigh,b.getRight()-27,b.getBottom(),30,9,juce::Justification::centredRight,false);
        }
        return;
    }
    const int y=juce::jmin(getHeight()-26,slider.getBottom()+3);
    if(bool(slider.getProperties().getWithDefault("sslAux",false))){
        auto text=getLocalBounds().withTrimmedLeft(slider.getRight()+2);const int cy=getHeight()/2;
        g.setColour(Colour(0xffe8e5d9));g.setFont(font(9.6f,true));g.drawFittedText(label_,text.withY(cy-10).withHeight(10),juce::Justification::centred,1);
        g.setColour(Colour(0xffe2e8db));g.setFont(font(9.4f));g.drawFittedText(text_,text.withY(cy).withHeight(11),juce::Justification::centred,1);return;
    }
    if(bool(slider.getProperties().getWithDefault("sslSwitch",false))){
        g.setColour(Colour(0xffece9dc));g.setFont(font(9.f,true));
        g.drawFittedText(label_,Rectangle<int>(0,getHeight()-11,getWidth(),11),juce::Justification::centred,1);return;
    }
    if(bool(slider.getProperties().getWithDefault("sslOutput",false))){
        g.setColour(Colour(0xffe3e1d9));g.setFont(font(9.5f,true));
        g.drawFittedText(label_+"  "+text_,Rectangle<int>(0,getHeight()-11,getWidth(),11),juce::Justification::centred,1);return;
    }
    if(bool(slider.getProperties().getWithDefault("consoleCell",false))){
        const int yy=juce::jmin(getHeight()-19,slider.getBottom()+1);
        const float fs=bool(slider.getProperties().getWithDefault("dopeRow",false))?12.f:getWidth()<40?8.9f:10.2f;
        g.setColour(lightFace_?Colour(0xff252322):Colour(0xffe3e1d9));g.setFont(font(fs,true));
        g.drawFittedText(label_,Rectangle<int>(0,yy,getWidth(),10),juce::Justification::centred,1);
        g.setColour(lightFace_?Colour(0xff37332a):Colour(0xffe2e8db));g.setFont(font(fs));
        g.drawFittedText(text_,Rectangle<int>(0,yy+10,getWidth(),9),juce::Justification::centred,1);return;
    }
    g.setColour(lightFace_?Colour(0xff211b14):Colour(0xffffecd1));g.setFont(font(13.0f,true).withExtraKerningFactor(.045f));
    g.drawFittedText(label_,Rectangle<int>(2,y,getWidth()-4,13),juce::Justification::centred,1);
    g.setColour(lightFace_?Colour(0xff30261b):Colour(0xfffff1d9));g.setFont(font(13.0f));
    g.drawFittedText(text_,Rectangle<int>(2,y+13,getWidth()-4,13),juce::Justification::centred,1);
}

// =================================================================== small displays
void LcdDisplay::paint(Graphics& g) {
    g.setColour(pal::inkDim);g.setFont(font(getWidth()>350?14.5f:10.5f).withExtraKerningFactor(.18f));
    auto area=getLocalBounds().reduced(3,0);
    if(showSpectrum&&expires==0.&&area.getWidth()>350){auto plot=area.removeFromRight(area.getWidth()/3).reduced(3,3);g.setColour(pal::inkDim.withAlpha(.23f));g.drawRect(plot,1);const float w=float(plot.getWidth())/float(spectrum.size());g.setColour(juce::Colour(0xff87b871));for(size_t i=0;i<spectrum.size();++i){const float h=std::clamp((spectrum[i]+90.f)/80.f,0.f,1.f)*float(plot.getHeight()-2);g.fillRect(float(plot.getX())+float(i)*w+1.f,float(plot.getBottom())-1.f-h,std::max(1.f,w-2.f),h);}}
    g.drawFittedText(text,area,juce::Justification::centredLeft,1);
}

void LevelMeter::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat();
    auto bar = [&](Rectangle<float> a, float db, const juce::String& name) {
        g.setColour(db>=0.f?Colour(0xfff36d61):pal::inkDim); g.setFont(font(10.5f,false));
        auto label=a.removeFromLeft(23.0f);
        g.drawText(name, label, juce::Justification::centredLeft, false);
        paintRecessedWindow(g,a,4.f);a=a.reduced(2.5f,1.2f);
        const int segs = 36;
        const float lit = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f) * (float) segs;
        const float sw = a.getWidth() / (float) segs;
        for (int i = 0; i < segs; ++i) {
            const float pos = (float) i / (float) segs;
            const Colour c=pos>.9f?Colour(0xfff28e31):pos>.72f?Colour(0xffebd05b):Colour(0xff71b54e);
            const bool on=i<(int)lit;
            auto seg=Rectangle<float>(a.getX()+float(i)*sw+.45f,a.getY()+.9f,sw-.9f,a.getHeight()-1.8f);
            g.setGradientFill(juce::ColourGradient::vertical(on?c.brighter(.25f):c.withAlpha(.13f),seg.getY(),on?c.darker(.35f):c.withAlpha(.05f),seg.getBottom()));
            g.fillRoundedRectangle(seg,.65f);
            if(on){g.setColour(c.brighter(.45f).withAlpha(.55f));g.drawHorizontalLine(int(seg.getY())+1,seg.getX()+.4f,seg.getRight()-.4f);}
        }
    };
    bar(r.removeFromTop(r.getHeight() * 0.5f).reduced(0.0f, 2.0f), inDb_, "IN");
    bar(r.reduced(0.0f, 2.0f), outDb_, "OUT");
}

void PowerButton::paintButton(Graphics& g, bool hover, bool down) {
    const auto b = getLocalBounds().toFloat().reduced(down ? 2.f : 1.f);
    const bool lit = getToggleState() && !dimmedBySolo;
    paintStatusLamp(g, b, lit, Colour(0xffa4df65), hover || hasKeyboardFocus(false));
    if (soloed) {
        const float r = std::min(b.getWidth(), b.getHeight()) * 0.44f;
        g.setColour(Colour(0xfff0c25a));
        g.drawEllipse(juce::Rectangle<float>(b.getCentreX() - r, b.getCentreY() - r, 2.f * r, 2.f * r), 1.6f);
    }
}

void StripButton::mouseDown(const juce::MouseEvent& e) {
    if (e.mods.isPopupMenu()) {
        juce::PopupMenu m;
        m.setLookAndFeel(&getLookAndFeel());
        m.addItem(1, "Delete strip");
        juce::Component::SafePointer<StripButton> safeThis(this);
        auto options=juce::PopupMenu::Options().withTargetComponent(this).withMinimumWidth(148);
        if(auto* parent=findParentComponentOfClass<RackUI>())options=options.withParentComponent(parent);
        m.showMenuAsync(options, [safeThis](int result) {
            if (result == 1 && safeThis != nullptr && safeThis->onDelete) safeThis->onDelete();
        });
        return;
    }
    juce::TextButton::mouseDown(e);
}

// =================================================================== SlotComponent
SlotComponent::SlotComponent(SkellierProcessor& p, int i) : proc(p), index(i) {
    setWantsKeyboardFocus(true);setMouseClickGrabsKeyboardFocus(false);
    setViewportIgnoreDragFlag(true);
    setBufferedToImage(true);
    addAndMakeVisible(powerBtn);
    const char* modeNames[]={"Chorus","Flanger","Flangus","Dimension"};
    for(int mode=0;mode<4;++mode){auto& b=flangModes[size_t(mode)];addChildComponent(b);b.setTitle(modeNames[mode]);b.setComponentID("flang.mode."+juce::String(mode));b.onClick=[this,mode]{
        if(type==FlangNative&&proc.slotType(index)==type&&!cells.empty()){const double next=double(mode)/3.;if(std::abs(next-cells[0]->slider.getValue())>1e-6&&cells[0]->slider.onBeforeDiscreteEdit)cells[0]->slider.onBeforeDiscreteEdit(false);cells[0]->slider.setValue(next,juce::sendNotificationSync);}
    };}
    for(int mode=0;mode<2;++mode){auto& b=skellayModes[size_t(mode)];addChildComponent(b);b.setTitle(mode==0?"Delay 2":"Delay 3");b.setComponentID("skellay.mode."+juce::String(mode));b.onClick=[this,mode]{if(type==Skellay&&proc.slotType(index)==type&&!cells.empty()){const double next=double(mode);if(std::abs(next-cells[0]->slider.getValue())>1e-6&&cells[0]->slider.onBeforeDiscreteEdit)cells[0]->slider.onBeforeDiscreteEdit(false);cells[0]->slider.setValue(next,juce::sendNotificationSync);}};}
    addChildComponent(modulePresetButton);modulePresetButton.setTooltip("Apply a starting-point preset to this effect only");modulePresetButton.getProperties().set("plain",true);modulePresetButton.getProperties().set("quiet",true);
    modulePresetButton.onClick=[this]{showModulePresetMenu();};
    addChildComponent(setupButton);setupButton.setComponentID("crypt.setup."+juce::String(index));
    setupButton.getProperties().set("moduleHeader",true);setupButton.getProperties().set("quiet",true);
    setupButton.setTooltip("Effect settings, mix, gain, routing and monitoring");
    setupButton.onClick=[this]{showSlotMenu(setupButton.getBounds().getBottomLeft());};
    addAndMakeVisible(artButton);addChildComponent(advancedButton);advancedButton.setTooltip("Open advanced DSP engine and controls");advancedButton.getProperties().set("plain",true);advancedButton.setComponentID("crypt.engine."+juce::String(index));
    advancedButton.onClick=[this]{
        if(proc.slotType(index)!=type||(!hasAdvancedEngine(type)&&!hasNativePanel(type)))return;
        if(activeCallout!=nullptr){activeCallout->dismiss();activeCallout=nullptr;return;}
        auto* parent=findParentComponentOfClass<juce::AudioProcessorEditor>();if(!parent)return;
        std::unique_ptr<juce::Component> panel;if(hasNativePanel(type))panel=std::make_unique<NativePanel>(proc,index,type);else panel=std::make_unique<AdvancedPanel>(proc,index,type);
        calloutRevision=proc.slotRevision(index);activeCallout=&juce::CallOutBox::launchAsynchronously(std::move(panel),parent->getLocalArea(this,advancedButton.getBounds()),parent);
    };
    artButton.setTooltip("Cycle original Skell metal finishes");
    artButton.onClick=[this]{setArtworkChoice((proc.artworkChoices[static_cast<size_t>(index)].load()+1)%4);};
    powerAtt = std::make_unique<juce::ButtonParameterAttachment>(*proc.apvts.getParameter(SkellierProcessor::onId(i)), powerBtn);
    for (auto* b : {&leftBtn, &rightBtn, &removeBtn, &soloBtn}) addAndMakeVisible(*b);
    leftBtn.onClick = [this] { proc.moveSlot(index, index - 1, false); };
    rightBtn.onClick = [this] { proc.moveSlot(index, index + 1, false); };
    removeBtn.onClick = [this] { proc.removeSlot(index); };
    soloBtn.setClickingTogglesState(true);
    soloBtn.getProperties().set("plain", true);
    soloBtn.onClick = [this] {
        proc.toggleSolo(index);
        if (auto* rack = findParentComponentOfClass<RackUI>()) rack->syncAllSolo();
        else syncSolo();
    };
    for(auto* b:{&leftBtn,&rightBtn,&removeBtn,&soloBtn,&artButton}){b->getProperties().set("plain",true);b->getProperties().set("quiet",true);}
    powerBtn.onBeforeLeftClick = [this] {
        if (proc.slotType(index) != Empty) proc.commitUndoSnapshot(proc.captureRackForUndo());
    };
    auto lastSoloRightMs = std::make_shared<double>(0.0);
    powerBtn.onRightClick = [this, lastSoloRightMs](bool shiftHeld) {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const bool doubleRight = (*lastSoloRightMs > 0.0 && (now - *lastSoloRightMs) <= 350.0);
        *lastSoloRightMs = doubleRight ? 0.0 : now;
        if (shiftHeld || doubleRight) proc.clearSolo();
        else proc.toggleSolo(index);
        if (auto* rack = findParentComponentOfClass<RackUI>()) rack->syncAllSolo();
        else if (auto* strip = findParentComponentOfClass<RackStrip>())
            for (auto& s : strip->slots) if (s) s->syncSolo();
        else
            syncSolo();
    };
    powerBtn.setTooltip("Left-click: enable or bypass / Right-click: toggle solo / Double-right-click: clear all solos");
    leftBtn.setTooltip("Move module left"); rightBtn.setTooltip("Move module right");
    removeBtn.getProperties().set("moduleClose",true);removeBtn.setTooltip("Remove module (Undo restores it)"); soloBtn.setTooltip("Solo this slot");
    rebuild();
}

void SlotComponent::rebuild() {
    syncTransientState();
    const int nextType=proc.slotType(index);if(type!=nextType){clearDragFeedback();emptyLid.reset();}type=nextType;
    setTitle("Crypt "+slotLetter(index)+(type==Empty?juce::String(" / Empty. Enter to add effect"):" / "+juce::String(displayName(type))));
    cells.clear();tuneHover=-1;
    const bool filled = type != Empty;
    artButton.setVisible(false);advancedButton.setVisible(type==GlitchNative&&hasNativePanel(type));if(hasNativePanel(type))advancedButton.setButtonText(type==GlitchNative?"PATTERN":"ENGINE");else if(hasAdvancedEngine(type))advancedButton.setButtonText(proc.apvts.getRawParameterValue(SkellierProcessor::advancedId(index,advMode))->load()>.5f?"ADV":"ENGINE");modulePresetButton.setVisible(filled);setupButton.setVisible(false);
    appliedArtworkChoice = -1; panelCache={};alternateEditCache={};
    powerBtn.setVisible(filled);
    for(auto& b:flangModes)b.setVisible(type==FlangNative);
    for(auto& b:skellayModes)b.setVisible(type==Skellay);
    for(auto* c:{&leftBtn,&rightBtn,&soloBtn})c->setVisible(false);removeBtn.setVisible(filled);
    if (filled) {
        const auto& mi = info(type);
        for (int j = 0; j < uiKnobCount(type)+(type==Tune?2:0); ++j) {
            const bool ext=type==SkellSSL&&j>=kMaxKnobs;
            const int extIndex=ext?j-kMaxKnobs:-1;
            const bool human=type==Tune&&j==5,detune=type==Tune&&j==6;
            Knob k=detune?Knob{"A4",400,480,false,440,Unit::Hz,0,nullptr}:human?Knob{"Humanize",0,1,false,0,Unit::Pct,0,nullptr}:ext?sslControl(extIndex).knob:mi.knobs[j];
            if(type==SkellSSL){if(j==0)k.label="E/G";if(extIndex==SslThreshold)k.label="THRESH";if(extIndex==SslRatio)k.label="RATIO";}
            auto* param=proc.apvts.getParameter(human?SkellierProcessor::humanizeId(index):ext?SkellierProcessor::sslId(index,extIndex):SkellierProcessor::knobId(index,detune?5:j));
            auto cell=std::make_unique<KnobCell>(k.label,*param,[this,k,extIndex,type=type](double n){
                if(type==EchoUnified&&extIndex<0&&juce::String(k.label)=="Time / Sync"){const int mode=echoMode(proc.apvts.getRawParameterValue(proc.knobId(index,5))->load());return mode>=3||(mode==2&&toReal(k,float(n))>120.f)?juce::String(echoTimeText(float(n),mode)):knobText(k,float(n));}
                if(type==Tune&&juce::String(k.label)=="A4")return juce::String(tuneReferenceHz(float(n)),1)+" Hz";
                if(type==FastComp&&juce::String(k.label)=="Attack")return juce::String(int(std::lround(toReal(k,float(n))*1000)))+" us";
                if(type!=SkellSSL)return knobText(k,float(n));
                const float v=extIndex>=0?sslReal(extIndex,float(n)):toReal(k,float(n));
                if(extIndex==SslHP&&v<16.5f)return juce::String("OFF");
                if(extIndex==SslLP&&n<.001)return juce::String("OFF");
                if(k.unit==Unit::Hz){const float hz=extIndex==SslLP?std::max(3000.f,v):v;return hz>=1000?juce::String(hz/1000,1)+"k":juce::String(int(std::lround(hz)));}
                if(k.unit==Unit::Ms)return juce::String(v/1000,2)+"s";
                if(k.unit==Unit::Db)return juce::String(v>0?"+":"")+juce::String(v,1);
                if(k.unit==Unit::Scalar)return juce::String(v,1);
                return knobText(k,float(n));},capColour(mi.cat),pointerColour(mi.cat),double(detune?.5f:human?0.f:ext?sslDefault(extIndex):defaultNorm(type,j)),
                                                   k.steps > 1 ? 1.0 / (double) (k.steps - 1) : 0.0);
            {
                auto dragSnap = std::make_shared<juce::String>();
                auto dragVal = std::make_shared<double>(0.0);
                auto wheelTime = std::make_shared<double>(0.0);
                auto* sl = &cell->slider;
                sl->onDragStart = [this, sl, dragSnap, dragVal] {
                    *dragSnap = proc.captureRackForUndo();
                    *dragVal = sl->getValue();
                };
                sl->onDragEnd = [this, sl, dragSnap, dragVal] {
                    if (dragSnap->isNotEmpty() && std::abs(sl->getValue() - *dragVal) > 1e-6)
                        proc.commitUndoSnapshot(*dragSnap);
                    dragSnap->clear();
                };
                sl->onBeforeDiscreteEdit = [this, wheelTime](bool coalesce) {
                    const double now = juce::Time::getMillisecondCounterHiRes();
                    if (coalesce && *wheelTime > 0.0 && (now - *wheelTime) < 450.0) {
                        *wheelTime = now;
                        return;
                    }
                    *wheelTime = coalesce ? now : 0.0;
                    proc.commitUndoSnapshot(proc.captureRackForUndo());
                };
            }
            if(k.steps==0&&type!=SkellSSL){
                cell->slider.textFromValueFunction=[k](double n){return juce::String(typedControlText(k,float(n)));};
                cell->slider.typedParser=[k](const juce::String& text,float& value){return typedControlValue(k,text.toStdString(),value);};
                cell->slider.setTooltip("Drag to adjust / right-click to enter an exact value");
            }
            if(type==EchoUnified&&j==0){
                const auto mode=[this]{return echoMode(proc.apvts.getRawParameterValue(proc.knobId(index,5))->load());};
                cell->slider.textFromValueFunction=[mode](double n){return juce::String(echoTimeText(float(n),mode()));};
                cell->slider.typedParser=[mode](const juce::String& text,float& n){return echoTimeValue(text.toStdString(),mode(),n);};
                cell->slider.setTooltip("Drag to adjust / right-click to enter milliseconds or a synced note division");
            }
            if(k.steps==2&&type!=Tune){
                cell->slider.setScrollWheelEnabled(false);
                cell->slider.getProperties().set("colorSwitch",true);
                cell->slider.getProperties().set("dopeSwitch",type==SkellDope);
                if(type==SkellMixHead)cell->slider.getProperties().set("tapeSelector",true);
                cell->slider.getProperties().set("switchLabels",juce::String(k.names));
                cell->slider.setTooltip("Click the desired labeled position");
                cell->slider.setWantsKeyboardFocus(true);
            }
            if(k.steps>2&&k.names&&type!=Tune&&!(type==FastComp&&j==1)&&!(type==FlangNative&&j==0)){cell->slider.getProperties().set("modeChoices",juce::String(k.names));cell->slider.setScrollWheelEnabled(false);}
            if(detune){
                cell->slider.getProperties().set("tuneDetune",true);
                cell->slider.setSliderStyle(juce::Slider::LinearHorizontal);
                cell->slider.setScrollWheelEnabled(true);
                cell->slider.textFromValueFunction=[](double n){return juce::String(tuneReferenceHz(float(n)),1);};
                cell->slider.typedParser=[](const juce::String& text,float& norm){
                    auto s=text.trim().toLowerCase();
                    if(s.endsWith("hz"))s=s.dropLastCharacters(2).trim();
                    if(s.isEmpty()||!s.containsOnly("0123456789.")||s.indexOfChar('.')!=s.lastIndexOfChar('.'))return false;
                    const double hz=s.getDoubleValue();
                    if(!std::isfinite(hz)||hz<400.0||hz>480.0)return false;
                    norm=float((hz-400.0)/80.0);
                    return true;
                };
                cell->slider.onInlineEdit=[c=cell.get()]{c->openInlineEditor();};
                cell->slider.setTooltip("A4 reference (400–480 Hz). Double-click or right-click number to type, drag number/scroll to adjust, double-click bar to reset 440 Hz.");
            }
            if(type==FastComp&&j==1){cell->slider.setScrollWheelEnabled(false);cell->slider.getProperties().set("fetRatio",true);cell->slider.setTooltip("Select ratio: 4, 8, 12, 20 or ALL");}
            if(type==FastComp&&j==5){cell->slider.getProperties().set("fetRevision",true);auto previous=cell->slider.onValueChange;cell->slider.onValueChange=[this,previous]{if(previous)previous();syncArtwork();};}
            if(type==SkellDope&&j>0){cell->slider.getProperties().set("consoleCell",true);cell->slider.getProperties().set("dopeRow",true);}
            if(type==SkellDemon&&j==2)cell->slider.setTooltip("Link ON: Formant automatically tracks Pitch (+ Formant offset). OFF: Pitch and Formant move independently.");
            if(type==EchoUnified&&j==5){
                auto previous=cell->slider.onValueChange;
                cell->slider.onValueChange=[this,previous]{if(previous)previous();if(!cells.empty())cells[0]->refreshReadout();};
            }
            if(type==SkellMixHead&&(j==0||j==1||j==3)){
                auto previous=cell->slider.onValueChange;
                cell->slider.onValueChange=[this,previous]{if(previous)previous();repaint(mixHeadBadgeBounds(getWidth()));};
            }
            if(type==Eq||type==SkellRubyQ||signatureEffect(type)||identityMeter(type)||identityArt(type)){auto previous=cell->slider.onValueChange;cell->slider.onValueChange=[this,previous,j]{if(previous)previous();if(type==BusComp)busTarget=std::clamp(j,0,4);auto l=originalLayout(type,getWidth(),editing);repaint(l.meter.getUnion(l.detail).expanded(2));};}
            if(type==SkellNoise&&j==1)cell->slider.setTooltip("Adaptive noise threshold: maximum tracked noise level in dB. Raise for louder background noise; lower to protect quiet vocal detail. Amount sets suppression strength.");
            if(type==SkellNoise&&j==2)cell->slider.setTooltip("Recovery time of the attenuation as signal level changes.");
            if((type==SkellNoise&&j==0)||(type==NoiseGateUnified&&j==1)){cell->slider.getProperties().set("hushFader",true);cell->slider.setSliderStyle(juce::Slider::LinearVertical);}
            if(type==NoiseGateUnified&&j==5){cell->slider.setScrollWheelEnabled(false);cell->slider.getProperties().set("colorSwitch",true);cell->slider.getProperties().set("switchLabels",juce::String(k.names));cell->slider.setTooltip("Click Manual or Auto to select that gate mode");}
            if(type==SkellSSL){
                cell->slider.getProperties().set("consoleCell",true);
                if(k.steps==2)cell->slider.getProperties().set("sslSwitch",true);
                if(extIndex==SslHMQ||extIndex==SslLMQ)cell->slider.getProperties().set("sslAux",true);
                if(!ext&&j>=1&&j<=4)cell->slider.getProperties().set("sslGain",true);
                // Restore shared rotating Skelliere skull cap; keep compact console geometry.
                static const unsigned caps[]={0xffa5a79e,0xffac7544,0xff397eac,0xff42865a,0xffbc383a,0xffbb393b};
                unsigned cap=ext?0xffa5a6a0:caps[j];
                if(extIndex==SslInput)cap=0xffb6443c;
                if(extIndex==SslOutput){cap=0xffa9aaa5;cell->slider.getProperties().set("sslOutput",true);}
                if(extIndex==SslHP)cap=0xff51865d;
                if(extIndex==SslLP)cap=0xffa16b3e;
                if(extIndex==SslHFFreq||extIndex==SslHMFreq||extIndex==SslHMQ||extIndex==SslLMFreq||extIndex==SslLMQ||extIndex==SslLFFreq)cap=0xffa9aaa5;
                if(extIndex==SslExpThreshold)cap=0xff41865b;
                if(extIndex==SslThreshold)cap=0xffb63a33;
                cell->slider.getProperties().set("houseTint",juce::String::toHexString(int(cap)));
                if(extIndex==SslThreshold||extIndex==SslRatio)cell->slider.setTooltip("Base setting. COMP macro also lowers threshold and raises ratio (preserves legacy automation).");
                if(extIndex==SslHFBell||extIndex==SslLFBell)cell->slider.setTooltip("Shelf/bell shape in E circuit; G uses its native shelf law.");
                if(extIndex==SslHP||extIndex==SslLP)cell->slider.setTooltip("Filter frequency; turn fully down for OFF.");
            }
            if(k.unit==Unit::Db&&k.lo<0.f&&k.hi>0.f&&std::abs(k.lo+k.hi)<.001f)cell->setBipolarLegend(k.lo,k.hi);
            addAndMakeVisible(*cell);
            if(type==Tune){cell->setVisible(j==0||j==5||j==6);if(j==0)cell->slider.setTooltip("Clockwise = faster pitch correction. 100 ms at minimum, 0 ms at maximum.");if(j==5)cell->slider.setTooltip("Preserve fast pitch expression and soften correction near the target note");}
            if((type==FlangNative||type==Skellay)&&j==0)cell->setVisible(false);
            cells.push_back(std::move(cell));
        }
    }
    needle = 0.0f; shownNeedle = -1.0f; lastMeterTime=0;outputDb=-60.f;artworkMotion={};busRunner=0.f;busTarget=0;
    syncArtwork();
    syncSolo();
    resized();
    repaint();
}

void SlotComponent::setArtworkChoice(int choice) {
    proc.artworkChoices[static_cast<size_t>(index)].store(juce::jlimit(0, 3, choice));
    syncArtwork();
}

void SlotComponent::syncArtwork() {
    const int choice=juce::jlimit(0,3,proc.artworkChoices[static_cast<size_t>(index)].load());
    // The signature Dope panel follows the actual 361/180 switch; explicit
    // user finish selections remain independent and are never rewritten.
    const bool darkDope=type==SkellDope&&choice==1&&proc.apvts.getRawParameterValue(SkellierProcessor::knobId(index,0))->load()>=.5f;
    const bool darkFet=type==FastComp&&proc.apvts.getRawParameterValue(SkellierProcessor::knobId(index,5))->load()>=.5f;
    const int key=choice*4+(darkDope?1:0)+(darkFet?2:0);
    if(key==appliedArtworkChoice)return;
    appliedArtworkChoice=key;nativeChoice=type==FastComp?(darkFet?3:1):(darkDope?3:choice);panelCache={};alternateEditCache={};
    const auto spec=originalSpec(type,nativeChoice);
    static const char* names[]={"GRAPHITE","SIGNATURE","SILVER","MIDNIGHT"};
    artButton.setButtonText("FINISH");artButton.setTooltip(juce::String("Metal finish: ")+names[choice]+" (appearance only; click to cycle)");
    for(auto& c:cells){
        c->setNativeFace(true,originalLayout(type,preferredWidth(),editing).sideReadouts);c->setLightFace(spec.light);
        c->slider.getProperties().set("cap",(int)spec.cap.getARGB());
        c->slider.getProperties().set("ptr",(int)Colour(0xff191510).getARGB());
        c->slider.getProperties().set("silverCap",choice==2);
        c->slider.getProperties().remove("fetDarkCap");
        if(type==SkellDope)c->slider.getProperties().remove("houseTint");
        // Restore the shared rotating skull cap for all standard effects.
        // SSL retains its established console-specific cap colours.
        if(type!=SkellSSL)c->slider.getProperties().remove("houseTint");
        if(type==StereoUnified)c->slider.getProperties().set("houseTint",juce::String("ff6685a5"));
        c->slider.repaint();
    }
    resized();repaint();
}

bool SlotComponent::artworkLayoutIsValid() const {
    if(type==Empty)return cells.empty();
    if(cells.size()!=static_cast<size_t>(uiKnobCount(type)+(type==Tune?2:0)))return false;
    const auto body=getLocalBounds().withTrimmedTop(100).withTrimmedBottom(editing?46:23);
    if(!powerBtn.isVisible()||leftBtn.isVisible()||rightBtn.isVisible()||soloBtn.isVisible()||!removeBtn.isVisible()||artButton.isVisible())return false;
    const auto header=getLocalBounds().withHeight(kHeaderHeight).reduced(4,0);
    if(!modulePresetButton.isVisible()||setupButton.isVisible()||(advancedButton.isVisible()&&type!=GlitchNative))return false;
    if(modulePresetButton.isVisible()&&(!header.contains(modulePresetButton.getBounds())||modulePresetButton.getBounds().intersects(powerBtn.getBounds())||modulePresetButton.getBounds().intersects(removeBtn.getBounds())||(advancedButton.isVisible()&&modulePresetButton.getBounds().intersects(advancedButton.getBounds()))))return false;
    if(!header.contains(powerBtn.getBounds())||!header.contains(removeBtn.getBounds())||powerBtn.getBounds().intersects(removeBtn.getBounds()))return false;
    if(advancedButton.isVisible()&&(!header.contains(advancedButton.getBounds())||advancedButton.getBounds().intersects(powerBtn.getBounds())||advancedButton.getBounds().intersects(removeBtn.getBounds())))return false;
    for(size_t i=0;i<cells.size();++i){
        const auto& c=*cells[i];
        if((type==Tune&&i>=1&&i<=4)||((type==FlangNative||type==Skellay)&&i==0)){if(c.isVisible())return false;continue;}
        // The central fifth compressor control may extend below the general
        // body, but not into the side fasteners or real power-button bounds.
        const bool makeupBay=!body.contains(c.getBounds())&&!editing&&i==4&&cells.size()==5&&info(type).hasVU&&!vuRect.isEmpty();
        const auto safe=makeupBay?getLocalBounds().reduced(24,0).withTrimmedTop(100).withTrimmedBottom(10):body;
        if(!safe.contains(c.getBounds())||!c.controlGeometryValid()||c.getBounds().intersects(vuRect)||c.getBounds().intersects(footRect)||(type!=Tune&&c.getBounds().intersects(originalLayout(type,getWidth(),editing).detail)))return false;
        if(type==Tune){const auto d=originalLayout(type,getWidth(),editing).detail.toFloat();for(const auto b:{tuneOrbBounds(d),tuneRootBounds(d),tuneScaleBounds(d),tunePianoBounds(d)})if(c.getBounds().intersects(b.toNearestInt()))return false;}
        for(size_t j=0;j<i;++j)if(cells[j]->isVisible()&&c.getBounds().intersects(cells[j]->getBounds()))return false;
    }
    if(type==SkellDope){if(cells[0]->getBounds().getCentreX()!=cells[1]->getBounds().getCentreX()||cells[0]->getBounds().getBottom()>cells[1]->getBounds().getY())return false;for(int j=2;j<=4;++j){if(cells[j]->getBounds().getCentreX()!=cells[1]->getBounds().getCentreX()||cells[j]->getBounds().getCentreY()-cells[j-1]->getBounds().getCentreY()!=cells[2]->getBounds().getCentreY()-cells[1]->getBounds().getCentreY())return false;}}
    return true;
}

bool SlotComponent::exerciseSpriteBindings() {
    if(cells.empty())return true;
    bool ok=true;
    for(size_t i=0;i<cells.size();++i){
        auto* p=proc.apvts.getParameter(type==Tune&&i==5?SkellierProcessor::humanizeId(index):type==SkellSSL&&i>=kMaxKnobs?SkellierProcessor::sslId(index,int(i)-kMaxKnobs):SkellierProcessor::knobId(index,type==Tune&&i==6?5:int(i)));
        const float old=p->getValue();
        p->setValueNotifyingHost(0);ok=ok&&std::abs(cells[i]->slider.getValue())<1e-5;
        cells[i]->slider.setValue(1,juce::sendNotificationSync);ok=ok&&std::abs(p->getValue()-1)<1e-5;
        auto& slider=cells[i]->slider;
        if(slider.typedParser){
            const float testValue=.5f;
            // The parser and actual attached slider must agree on real units.
            float parsed=0.f;
            ok=slider.typedParser(slider.getTextFromValue(testValue),parsed)&&ok;
            if(ok){slider.setValue(parsed,juce::sendNotificationSync);ok=std::abs(p->getValue()-parsed)<1e-5f&&std::abs(parsed-testValue)<1e-5f&&ok;}
            const auto before=p->getValue();
            ok=!slider.typedParser("invalid value",parsed)&&p->getValue()==before&&ok;
        }
        if(slider.isSwitch()){
            const bool horizontal=bool(slider.getProperties().getWithDefault("tapeSelector",false))||bool(slider.getProperties().getWithDefault("sslSwitch",false));
            for(int value:{0,0,1,1,0}){
                const float pos=value?.75f:.25f;
                slider.selectSwitchAt({slider.getWidth()*(horizontal?pos:.5f),slider.getHeight()*(horizontal?.5f:pos)});
                ok=ok&&std::abs(slider.getValue()-value)<1e-5&&std::abs(p->getValue()-value)<1e-5;
            }
        }
        p->setValueNotifyingHost(old);
    }
    if(type==Tune){
        const auto detail=originalLayout(type,getWidth(),editing).detail.toFloat(),keys=tunePianoBounds(detail),modes=tuneScaleBounds(detail);
        auto* key=proc.apvts.getParameter(SkellierProcessor::knobId(index,3));auto* scale=proc.apvts.getParameter(SkellierProcessor::knobId(index,4));const float oldKey=key->getValue(),oldScale=scale->getValue();
        const int white[]={0,2,4,5,7,9,11},black[]={1,3,6,8,10},after[]={0,1,3,4,5};const float kw=keys.getWidth()/7.f;
        for(int j=0;j<7;++j){const juce::Point<float> point(keys.getX()+(j+.5f)*kw,keys.getBottom()-3);const float before=key->getValue();ok=selectTuneKey(point,false)&&ok&&key->getValue()==before;ok=selectTuneKey(point,true)&&ok&&std::abs(key->getValue()-white[j]/11.f)<1e-5f;}
        for(int j=0;j<5;++j){const juce::Point<float> point(keys.getX()+(after[j]+1)*kw,keys.getY()+3);ok=selectTuneKey(point,true)&&ok&&std::abs(key->getValue()-black[j]/11.f)<1e-5f;}
        const auto roots=tuneRootBounds(detail);ok=ok&&tuneKeyAt(detail,roots.getCentre())<0&&tuneKeyAt(detail,modes.getCentre())<0;
        for(int j=0;j<12;++j){cells[3]->slider.setValue(j/11.0,juce::sendNotificationSync);ok=ok&&std::abs(key->getValue()-j/11.f)<1e-5f&&!tuneNoteName(j,false).isEmpty()&&!tuneNoteName(j,true).isEmpty();}
        for(int j=0;j<3;++j){cells[4]->slider.setValue(j*.5,juce::sendNotificationSync);ok=ok&&std::abs(scale->getValue()-j*.5f)<1e-5f;}
        key->setValueNotifyingHost(oldKey);scale->setValueNotifyingHost(oldScale);tuneHover=-1;
    }
    auto* on=proc.apvts.getParameter(SkellierProcessor::onId(index));const float old=on->getValue();
    on->setValueNotifyingHost(0);ok=ok&&!powerBtn.getToggleState();
    powerBtn.setToggleState(true,juce::sendNotificationSync);ok=ok&&on->getValue()>.5f;on->setValueNotifyingHost(old);
    return ok;
}

void SlotComponent::syncSolo() {
    const bool s = proc.isSlotSoloed(index);
    const bool dim = proc.anySolo() && !s;
    soloBtn.setToggleState(s, juce::dontSendNotification);
    const bool changed = (powerBtn.soloed != s) || (powerBtn.dimmedBySolo != dim) || (dimmedBySolo != dim);
    powerBtn.soloed = s;
    powerBtn.dimmedBySolo = dim;
    dimmedBySolo = dim;
    if (changed) { powerBtn.repaint(); repaint(); }
}
void SlotComponent::syncPowerVisual() {
    const bool on=proc.slotOn(index);
    if(on!=shownPower){shownPower=on;repaint();}
    const auto* bus=proc.getBus(true,1);const int keyState=supportsExternalKey(type)&&proc.externalKey(index)?(bus&&bus->isEnabled()?1:2):0;
    if(keyState!=shownKeyState){shownKeyState=keyState;repaint(12,80,getWidth()-24,16);}
    if(hasNativePanel(type)){const auto v=proc.nativeDisplayValues(index);const int model=proc.nativeDelayModel(index);const bool blocked=proc.nativeDelayBlocked(index);
        if(v!=shownNative||model!=shownNativeModel||blocked!=shownNativeBlocked){shownNative=v;shownNativeModel=model;shownNativeBlocked=blocked;repaint(originalLayout(type,getWidth(),editing).detail.expanded(2));}}
    if(hasAdvancedEngine(type)){const bool adv=proc.apvts.getRawParameterValue(SkellierProcessor::advancedId(index,advMode))->load()>.5f;const juce::String label=adv?"ADV":"ENGINE";if(advancedButton.getButtonText()!=label)advancedButton.setButtonText(label);}
}

void SlotComponent::setOutputPeak(float peak) {
    if((!hasOutputPeak(type)&&type!=LevelUnified)||vuRect.isEmpty())return;
    const float target=peak>1e-5f&&std::isfinite(peak)?juce::jmax(-60.f,20.f*std::log10(peak)):-60.f;
    const float next=juce::jmax(target,outputDb-1.5f);
    if(std::abs(next-outputDb)>.05f){outputDb=next;repaint(vuRect.expanded(2));}
}
void SlotComponent::pollIdentitySignal(bool visible,bool enabled,double now){
    if(type!=StereoUnified&&type!=DeEsserUnified)return;
    if(!visible||!enabled){if(identityDisplay.frame.type!=0){identityDisplay.clear();lastIdentityFrame=0.;repaint(vuRect);}return;}
    IdentitySignalFrame frame;if(proc.readIdentitySignal(index,type,lastIdentitySequence,frame)){identityDisplay.accept(frame,type==DeEsserUnified);lastIdentitySequence=frame.sequence;lastIdentityFrame=now;repaint(vuRect);}
    else if(identityDisplay.frame.type!=0&&now-lastIdentityFrame>600.){identityDisplay.clear();lastIdentityFrame=0.;repaint(vuRect);}
}
void SlotComponent::setMeter(float gr) {
    if (type == Empty || !info(type).hasVU) return;
    const auto now=juce::Time::getMillisecondCounterHiRes();
    const float elapsed=lastMeterTime>0?static_cast<float>((now-lastMeterTime)*.001):1.0f/30.0f;
    lastMeterTime=now;
    needle=(type==StereoUnified||type==VoxRider||type==LevelUnified)?gr+(needle-gr)*float(std::exp(-elapsed*15.f)):smoothReduction(needle,gr,elapsed);
    if(type==Multiband&&hasAdvancedEngine(type)&&proc.apvts.getRawParameterValue(SkellierProcessor::advancedId(index,advMode))->load()>.5f){
        if(std::fabs(gr-shownNeedle)>.04f)repaint(vuRect.expanded(2));
    }
    if (std::fabs(needle - shownNeedle) > (type==StereoUnified?.01f:.04f)) {
        shownNeedle = needle;
        repaint(vuRect.expanded(2));
    }
}

void SlotComponent::setEditMode(bool enabled) {
    // Edit affects the rack toolbar, never the module geometry or raster.
    juce::ignoreUnused(enabled);
}
void SlotComponent::resized() {
    sectionRects.clear();vuRect={};panelBounds={};
    const int w=getWidth(),h=getHeight();footRect=editing?Rectangle<int>(10,h-43,w-20,32):Rectangle<int>();
    if(type==Empty)return;
    // Single-row utility strip. Identity is engraved once on the faceplate.
    powerBtn.setBounds(6,4,16,16);removeBtn.setBounds(w-22,4,16,16);
    const int actionX=24,actionW=w-48;
    const bool both=advancedButton.isVisible()&&modulePresetButton.isVisible();
    modulePresetButton.setBounds(actionX,5,both?actionW*2/3-2:actionW,13);
    advancedButton.setBounds(both?actionX+actionW*2/3:actionX,5,both?actionW-actionW*2/3:actionW,13);
    advancedButton.getProperties().set("moduleHeader",true);modulePresetButton.getProperties().set("moduleHeader",true);modulePresetButton.getProperties().set("modulePreset",true);
    soloBtn.setBounds(25,h-38,27,23);leftBtn.setBounds(59,h-38,21,23);rightBtn.setBounds(84,h-38,21,23);
    artButton.setBounds(w-90,h-38,65,23);
    const auto layout=originalLayout(type,w,editing);vuRect=layout.meter;
    for(size_t i=0;i<cells.size();++i)cells[i]->setBounds(layout.cells[i]);
    if(type==FlangNative)for(int i=0;i<4;++i)flangModes[size_t(i)].setBounds(flangModeCell(layout.detail.toFloat(),i).toNearestInt());
    if(type==Skellay)for(int i=0;i<2;++i)skellayModes[size_t(i)].setBounds(skellayModeCell(layout.detail.toFloat(),i).toNearestInt());
}

void SlotComponent::selectPanelCache(int width,int height){
    if(panelCache.isValid()&&panelCache.getWidth()==width&&panelCache.getHeight()==height)return;
    if(alternateEditCache.isValid()&&alternateEditCache.getWidth()==width&&alternateEditCache.getHeight()==height){std::swap(panelCache,alternateEditCache);return;}
    if(panelCache.isValid())alternateEditCache=std::move(panelCache);
    panelCache={};
}
// The Crypt is the permanent mounting chamber; an effect is only its insert.
// Draw the same screwless flange in both states, within the existing cached
// raster. It never changes component bounds, hit targets or DSP state.
static Rectangle<float> cryptSeatBounds(Rectangle<float> b,bool flush=false){
    const float inset=flush?1.4f:4.f;
    return b.reduced(.7f).withTrimmedLeft(inset).withTrimmedRight(inset)
                         .withTrimmedTop(2.f).withTrimmedBottom(9.f);
}
static void paintCryptHousing(Graphics& g,Rectangle<float> b,bool flush=false){
    const auto outer=b.reduced(.7f);
    const auto seat=cryptSeatBounds(b,flush);
    juce::Path flange;flange.setUsingNonZeroWinding(false);
    flange.addRoundedRectangle(outer,5.f);flange.addRoundedRectangle(seat,2.f);
    juce::ColourGradient metal(Colour(0xff6c6253),outer.getX(),outer.getY(),Colour(0xff272520),outer.getRight(),outer.getBottom(),false);
    metal.addColour(.38,Colour(0xff393630));metal.addColour(.83,Colour(0xff4c4438));
    g.setGradientFill(metal);g.fillPath(flange);
    g.setColour(Colour(0xff171512));g.drawRoundedRectangle(outer,5.f,1.f);
    g.setColour(Colour(0xff080807));g.drawRoundedRectangle(seat,2.f,1.5f);
    g.setColour(Colour(0xffa29885).withAlpha(.48f));g.drawRoundedRectangle(outer.reduced(1.3f),4.f,.65f);
    // Lower seat has a dark contact shadow above its narrow bronze lip.
    const auto sill=outer.withY(seat.getBottom()+1.f).withHeight(7.f).reduced(3.4f,0.f);
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff100e0c),sill.getY(),Colour(0xff3c352d),sill.getBottom()));
    g.fillRoundedRectangle(sill,1.4f);
    g.setColour(Colour(0xffa38e70).withAlpha(.44f));g.drawHorizontalLine(int(sill.getBottom()-1.f),sill.getX()+2.f,sill.getRight()-2.f);
}
void SlotComponent::paintEmpty(Graphics& g, Rectangle<float> b) {
    selectPanelCache(getWidth(),getHeight());
    // Cache the idle metal: the lid can move without regenerating texture.
    if(!panelCache.isValid()||panelCache.getWidth()!=getWidth()||panelCache.getHeight()!=getHeight()){
        panelCache=juce::Image(juce::Image::ARGB,getWidth(),getHeight(),true,juce::SoftwareImageType());
        Graphics pg(panelCache);
        paintHardwarePlate(pg,b,Colour(0xff494139),true,9.f,4.6f);
        auto recess=b.reduced(13.f,18.f);
        paintRecessedWindow(pg,recess,5.f);
        const auto liner=recess.reduced(3.5f);
        {juce::Graphics::ScopedSaveState saved(pg);juce::Path clip;clip.addRoundedRectangle(liner.getX(),liner.getY(),liner.getWidth(),liner.getHeight(),3.f);pg.reduceClipRegion(clip);
            juce::ColourGradient anodised(Colour(0xff3a3631),liner.getX(),liner.getY(),Colour(0xff151311),liner.getRight(),liner.getBottom(),false);anodised.addColour(.53,Colour(0xff292623));pg.setGradientFill(anodised);pg.fillRect(liner);
            paintBrushed(pg,liner,.32f);paintPeened(pg,liner,.23f);
            pg.setGradientFill(juce::ColourGradient(Colour(0xffc1aa86).withAlpha(.10f),liner.getCentreX(),liner.getY()+80.f,juce::Colours::transparentWhite,liner.getRight(),liner.getCentreY(),true));pg.fillRect(liner);
            pg.setGradientFill(juce::ColourGradient::vertical(Colour(0xff070605).withAlpha(.63f),liner.getY(),juce::Colours::transparentBlack,liner.getY()+12.f));pg.fillRect(liner.withHeight(12.f));
        }
        pg.setColour(Colour(0xffa09077).withAlpha(.26f));pg.drawRoundedRectangle(liner.reduced(.5f),3.f,.65f);
        paintCryptHousing(pg,b);
        // Engraving is drawn outside the 1x texture cache below, so it
        // remains sharp at the existing 125/150% host scaling options.
    }
    g.setOpacity(1.f);g.setImageResamplingQuality(Graphics::mediumResamplingQuality);g.drawImageAt(panelCache,0,0);
    const auto engraving=b.withY(30.f).withHeight(16.f);
    g.setFont(font(10.5f,true).withExtraKerningFactor(.12f));g.setColour(Colour(0xff0b0907));g.drawText("CRYPT  "+slotLetter(index),engraving.translated(0,1),juce::Justification::centred);
    g.setColour(Colour(0xffb6a994));g.drawText("CRYPT  "+slotLetter(index),engraving,juce::Justification::centred);
    auto inner=b.reduced(13.f,18.f);
    const float cx=b.getCentreX(),cy=b.getCentreY();
    const bool hot=dragOver||isMouseOver(true)||hasKeyboardFocus(false);
    if(dragOver&&draggedModule>0){
        const auto accent=effectDropColour(draggedModule);
        g.setColour(accent.withAlpha(.09f));g.fillRoundedRectangle(inner,5.f);
        g.setColour(accent.withAlpha(.85f));g.drawRoundedRectangle(inner.reduced(2),5.f,1.5f);
        // The drop state replaces the idle add affordance, rather than
        // painting both on top of each other.
        auto preview=Rectangle<float>(cx-48,cy-77,96,80);if(signatureEffect(draggedModule))paintSignatureMini(g,preview,draggedModule);else if(identityMeter(draggedModule)||identityArt(draggedModule))paintIdentityMini(g,preview,draggedModule);else paintOriginalMini(g,preview,draggedModule);
        g.setColour(accent.brighter(.1f));g.setFont(font(15.f,true));g.drawFittedText(displayName(draggedModule),Rectangle<float>(12,cy+15,b.getWidth()-24,24).toNearestInt(),juce::Justification::centred,1);
        const auto badge=Rectangle<float>(cx-std::min(85.f,b.getWidth()*.4f),cy+48,std::min(170.f,b.getWidth()*.8f),26.f);
        g.setColour(accent.interpolatedWith(juce::Colours::black,.76f));g.fillRoundedRectangle(badge,4.f);g.setColour(accent.withAlpha(.8f));g.drawRoundedRectangle(badge,4.f,.8f);
        g.setFont(font(11.f,true));g.setColour(accent.interpolatedWith(juce::Colours::white,.27f));g.drawFittedText(juce::String(dropAction==DropAction::move?"MOVE TO ":dropAction==DropAction::copy?"COPY TO ":"RELEASE TO ADD  /  ")+"CRYPT "+slotLetter(index),badge.reduced(5,2).toNearestInt(),juce::Justification::centred,1);
        return;
    }
    // A compact sculpted hardware insert, with the existing Skell figure
    // seated in a dark fitted recess. No decorative animation at rest.
    const float amount=emptyLid.amount();
    const float w=std::min(106.f,b.getWidth()*.49f),h=w*1.65f;
    const auto r=Rectangle<float>(cx-w*.5f,cy-h*.57f,w,h);
    // Shared cached body/engraving; the moving lid is cached separately.
    // Both are rendered by the actual editor at 2x and transformed on demand.
    static const auto body=[] {
        juce::Image image(juce::Image::ARGB,260,398,true,juce::SoftwareImageType());Graphics cg(image);cg.addTransform(juce::AffineTransform::scale(2.f));
        const auto bounds=Rectangle<float>(12.f,12.f,106.f,175.f);paintCoffinBody(cg,bounds);
        juce::Graphics::ScopedSaveState saved(cg);cg.reduceClipRegion(coffinPath(bounds.reduced(9.f,11.f)));
        const auto figure=bounds.reduced(19.f,17.f);
        paintCoffinRelief(cg,figure);
        cg.setGradientFill(juce::ColourGradient::vertical(Colour(0xff0d0907).withAlpha(.35f),bounds.getY()+5.f,juce::Colours::transparentBlack,bounds.getY()+35.f));cg.fillRect(bounds);return image;
    }();
    const auto padded=r.expanded(12.f*w/106.f,12.f*h/175.f);g.setOpacity(1.f);g.drawImage(body,padded);
    paintCoffinMounts(g,r);paintProjectedCoffinLid(g,r,amount);paintCoffinHinges(g,r);
    g.setColour(hot?Colour(0xffead8b8):Colour(0xffc3b398));g.setFont(font(11.f,true).withExtraKerningFactor(.10f));
    g.drawText("ADD EFFECT",Rectangle<float>(10,r.getBottom()+15,b.getWidth()-20,17),juce::Justification::centred);
    g.setColour(Colour(0xffa69a88));g.setFont(font(10.f));g.drawText("Click or drop",Rectangle<float>(10,r.getBottom()+34,b.getWidth()-20,14),juce::Justification::centred);

}



juce::Rectangle<int> SlotComponent::artworkMotionBounds() const {
    if(type==DeEss&&!editing)return {16,434,38,62};
    if(type==SkellDeEsserFX)return {24,32,24,29};
    if(type==Flanger||type==BusComp)return originalLayout(type,getWidth(),editing).meter;
    if(type==Empty||type==Eq||type==SkellRubyQ||type==Trim||type==DualFilter||type==Skellay||importedType(type))return {};
    const auto detail=originalLayout(type,getWidth(),editing).detail;
    return type==Tune?tuneOrbBounds(detail.toFloat()).toNearestInt():detail;
}
bool SlotComponent::advanceEmptyLid(float seconds,bool visible,bool open){
    if(type!=Empty)return false;
    if(!emptyLid.advance(seconds,visible,open&&!dragOver))return false;
    if(visible&&!dragOver){const auto b=getLocalBounds().toFloat();const float w=std::min(106.f,b.getWidth()*.49f),h=w*1.65f;
        repaint(Rectangle<float>(b.getCentreX()-w*.5f,b.getCentreY()-h*.57f,w,h).expanded(15.f,18.f).toNearestInt());}
    return true;
}
void SlotComponent::advanceArtworkMotion(float seconds,bool visible,bool enabled,float signal){
    if(type==Empty){advanceEmptyLid(seconds,visible,isMouseOver(true));return;}
    const auto bounds=artworkMotionBounds();
    if(bounds.isEmpty()||!visible)return;
    if(type==BusComp&&std::isfinite(seconds)&&seconds>0.f){const float delta=float(busTarget)-busRunner;busRunner+=delta*(1.f-std::exp(-std::min(seconds,.1f)*24.f));if(std::abs(delta)>.01f)repaint(bounds.expanded(1));}
    if(!artworkMotion.advance(seconds,visible,enabled,signal))return;
    repaint(bounds.expanded(1));
}
static std::map<std::tuple<int, int, int, int, bool>, juce::Image>& sharedPanelCache() {
    static std::map<std::tuple<int, int, int, int, bool>, juce::Image> cache;
    return cache;
}
void SlotComponent::prewarmPanelWidth(int width) {
    if (type == Empty || width <= 0 || getHeight() <= 0) return;
    juce::Image dummy;
    ensurePanelCached(width, getHeight(), editing, dummy);
}
void SlotComponent::ensurePanelCached(int w,int h,bool editMode,juce::Image& out) const {
    const auto p=originalSpec(type,nativeChoice);const auto& mi=info(type);
    const Colour ink=p.light?Colour(0xff292219):Colour(0xfff0e4cd);
    constexpr int rasterScale=2;
    // Static software-backed faceplate cache shared across slots, library toggles,
    // preset switches, undo/redo, editor reopen, and multiple plugin instances.
    // SoftwareImageType holds zero GPU/Direct2D/COM resources (safe on DLL unload).
    using PanelKey = std::tuple<int, int, int, int, bool>;
    auto& sharedPanels = sharedPanelCache();
    const PanelKey key{type, nativeChoice, w * rasterScale, h * rasterScale, editMode};
    auto it = sharedPanels.find(key);
    if (it != sharedPanels.end() && it->second.isValid()) {
        out = it->second;
    } else {
        if (sharedPanels.size() >= 96) sharedPanels.clear();
        out = juce::Image(juce::Image::ARGB, w * rasterScale, h * rasterScale, true, juce::SoftwareImageType());
        Graphics pg(out);
        pg.addTransform(juce::AffineTransform::scale(float(rasterScale)));
        const juce::Rectangle<float> panelBoundsF(0.f,0.f,float(w),float(h));
        paintOriginalSurface(pg,panelBoundsF,type,nativeChoice);
        if(signatureEffect(type))paintSignatureBackdrop(pg,panelBoundsF,type,p.light);
        // The utility controls are inset into the same original faceplate.
        // Do not paint a separate coloured strip or a seam across its top.
        if(type==SkellSSL){
            pg.setColour(Colour(0xff222625));pg.fillRect(juce::Rectangle<float>(9,38,float(w-18),30));
            pg.setColour(Colour(0xffa8aba4).withAlpha(.32f));pg.drawHorizontalLine(68,9.f,float(w-9));
            paintMonogram(pg,Rectangle<float>(16,40,14,20),Colour(0xffe0ded2));
            pg.setColour(Colour(0xffe0ded2));pg.setFont(font(16.f,true).withExtraKerningFactor(.045f));pg.drawText("SSL STRIP",36,37,w-48,19,juce::Justification::centredLeft);
            pg.setColour(Colour(0xffaab1a9));pg.setFont(font(9.5f,true).withExtraKerningFactor(.14f));pg.drawFittedText("SKELL",Rectangle<int>(36,55,w-48,12),juce::Justification::centredLeft,1);
        }else{
        pg.setColour(ink);pg.setFont(font(11.5f,false).withExtraKerningFactor(.20f));
        pg.drawText("SKELL",18,31,w-36,17,juce::Justification::centred,false);
        pg.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultSerifFontName(),21.f,juce::Font::bold|juce::Font::italic)).withExtraKerningFactor(.045f));
        const auto title=type==Delay?juce::String("TAPE ECHO"):type==Skellay?juce::String("SKELLAY"):juce::String(displayName(type)).fromFirstOccurrenceOf(" ",false,false).toUpperCase();
        pg.setColour(p.light?Colour(0xfff8e5c5).withAlpha(.60f):juce::Colours::black.withAlpha(.65f));
        pg.drawFittedText(title,Rectangle<int>(18,50,w-36,27),juce::Justification::centred,1);
        pg.setColour(ink);pg.drawFittedText(title,Rectangle<int>(18,49,w-36,27),juce::Justification::centred,1);
        pg.setColour(ink.withAlpha(.58f));
        const float titleWidth=float(textWidth(pg.getCurrentFont(),title))+16.f;
        const float left=(w-titleWidth)*.5f,right=(w+titleWidth)*.5f;
        // Fixed-length rules, omitted as a pair when the title needs the space.
        if(left>=29.f){pg.drawHorizontalLine(62,left-18.f,left);pg.drawHorizontalLine(62,right,right+18.f);
            pg.setColour((p.light?juce::Colours::white:juce::Colours::black).withAlpha(.24f));
            pg.drawHorizontalLine(63,left-18.f,left);pg.drawHorizontalLine(63,right,right+18.f);}
        }
        if(type==FastComp){pg.setFont(font(8.f,true).withExtraKerningFactor(.075f));pg.setColour(ink.withAlpha(.78f));pg.drawFittedText("FET LIMITING AMPLIFIER",Rectangle<int>(12,80,w-24,13),juce::Justification::centred,1);}
        const auto layout=originalLayout(type,w,editMode);
        if(type==FastComp){auto collar=layout.meter.toFloat().expanded(8.f,9.f);const auto metal=nativeChoice==3?Colour(0xff222324):Colour(0xff227ca8);pg.setGradientFill(juce::ColourGradient::vertical(metal.brighter(.25f),collar.getY(),metal.darker(.55f),collar.getBottom()));pg.fillRoundedRectangle(collar,4);paintAnalogWear(pg,collar,false,763,.65f);pg.setColour(Colour(0xffb8c0b6).withAlpha(.6f));pg.drawRoundedRectangle(collar,4,.8f);}
        if(nativeChoice==1&&(type==BusComp||(type==Limiter||type==LookaheadLimit)||type==Multiband||type==DynamicEQ||type==Resonance||type==Exciter||type==Doubler||type==Trim||type==DualFilter)){
            // Recessed control bays and mechanical trim, never covering labels/knobs.
            const int top=((type==Limiter||type==LookaheadLimit)?layout.cells[1]:layout.cells[0]).getY()-5, bottom=editMode?h-54:h-23;
            if(bottom>top+15){auto bay=Rectangle<float>(10.f,float(top),float(w-20),float(bottom-top));
                pg.setGradientFill(juce::ColourGradient::vertical(Colour(0xff080b0a).withAlpha(.22f),bay.getY(),Colour(0xff080909).withAlpha(.05f),bay.getBottom()));pg.fillRoundedRectangle(bay,3.f);
                pg.setColour(Colour(0xff080909).withAlpha(.6f));pg.drawRoundedRectangle(bay,3.f,.9f);pg.setColour(ink.withAlpha(.24f));pg.drawRoundedRectangle(bay.reduced(1),2.f,.6f);
                for(int j=1;j<mi.numKnobs;++j){const auto cell=layout.cells[j];bool newRow=true;for(int k=0;k<j;++k)if(std::abs(cell.getY()-layout.cells[k].getY())<3)newRow=false;if(newRow){const float yy=cell.getY()-2;pg.setColour(Colour(0xff0a0a09).withAlpha(.48f));pg.drawHorizontalLine(int(yy),bay.getX()+7,bay.getRight()-7);pg.setColour(ink.withAlpha(.19f));pg.drawHorizontalLine(int(yy+1),bay.getX()+7,bay.getRight()-7);}}
            }
        }
        if(!layout.detail.isEmpty()){const int art=legacyArtworkType(type);if(signatureDetail(type))signatureFrame(pg,layout.detail.toFloat(),type);else if(identityArt(type))paintIdentityArt(pg,layout.detail.toFloat(),type,0,0,0,true);else if(type==SkellDemon)paintDemonDetail(pg,layout.detail.toFloat());else if(isAirPanel(type))paintAirDetail(pg,layout.detail.toFloat(),art);else if(art==Reverb||art==Chorus)paintSpaceDetail(pg,layout.detail.toFloat(),art);else if(type==Eq||type==SkellRubyQ)paintRecessedWindow(pg,layout.detail.toFloat(),3.f);else if(art==Sat||art==SoftClip||art==Tremolo||art==Phaser||art==Stereo||art==Transient)paintWorkshopDetail(pg,layout.detail.toFloat(),art);else paintTapeDetail(pg,layout.detail.toFloat(),art==Delay&&nativeChoice==1);}
        if(type==SkellSSL){
            const int split=w*46/100,left=10,right=split+6,lw=split-15,rw=w-right-10;
            const auto console=Rectangle<float>(11,75,float(w-22),float(tallPanelY(548)-75));
            pg.setGradientFill(juce::ColourGradient::vertical(Colour(0xff292c2d),console.getY(),Colour(0xff15191a),console.getBottom()));pg.fillRect(console);
            paintPeened(pg,console,.62f);
            paintAnalogWear(pg,console,false,4632,.42f);
            pg.setColour(Colour(0xff121715));pg.drawVerticalLine(split,75,tallPanelY(548));
            pg.setColour(Colour(0xff6c7169).withAlpha(.55f));pg.drawVerticalLine(split+1,75,tallPanelY(548));
            auto section=[&](int x,int y,int ww,const char* label){
                y=tallPanelY(y);pg.setColour(Colour(0xff121615));pg.drawHorizontalLine(y,float(x),float(x+ww));
                pg.setColour(Colour(0xffc5c8bb).withAlpha(.63f));
                if(x==right&&y>tallPanelY(82)&&y<tallPanelY(425)){juce::Path trace;trace.startNewSubPath(float(x),float(y+1));trace.lineTo(float(x+ww*.30f),float(y+1));trace.lineTo(float(x+ww*.39f),float(y+4));trace.lineTo(float(x+ww),float(y+4));pg.strokePath(trace,juce::PathStrokeType(.8f));}
                else pg.drawHorizontalLine(y+1,float(x),float(x+ww));
                pg.setColour(Colour(0xfff2f0e5));pg.setFont(font(9.4f,true).withExtraKerningFactor(.025f));
                pg.drawFittedText(label,Rectangle<int>(x+2,y+2,ww-4,15),juce::Justification::centredLeft,1);
            };
            section(left,82,lw,"INPUT");section(left,158,lw,"FILTERS");section(left,232,lw,"COMPRESSOR");section(left,354,lw,"GATE / EXP");section(left,477,lw,"OUTPUT");
            section(right,82,rw,"EQUALIZER / HF");section(right,168,rw,"HMF");section(right,254,rw,"LMF");section(right,340,rw,"LF");
            section(right,425,rw,"CIRCUIT / E-G");section(right,466,rw,"DYNAMICS");
            paintSSLReduction(pg,layout.meter.toFloat(),0,-60,true);
        }
        else if(type==SkellDope){
            // Matching recessed vertical housings flank the control column.
            auto plaque=layout.meter.toFloat().withX(12.f);
            paintHardwarePlate(pg,plaque,Colour(0xff35322d),false,3.f,2.f);
            paintRecessedWindow(pg,plaque.reduced(4.f),2.f);
            auto brand=plaque.withY(plaque.getY()+10.f).withHeight(28.f).reduced(11.f,2.f);
            pg.setColour(Colour(0xffc5c7bc));pg.fillRoundedRectangle(brand,1.5f);paintMonogram(pg,brand.reduced(6.f,2.f),Colour(0xff20231e));
            {juce::Graphics::ScopedSaveState label(pg);pg.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi,plaque.getCentreX(),plaque.getCentreY()));
             auto words=Rectangle<float>(plaque.getCentreX()-plaque.getHeight()*.34f,plaque.getCentreY()-17,plaque.getHeight()*.68f,34.f);
             pg.setColour(Colour(0xffe6dfc9));pg.setFont(font(23.f,true).withExtraKerningFactor(.16f));pg.drawFittedText("A-TYPE",words.toNearestInt(),juce::Justification::centred,1);}
            pg.setColour(Colour(0xffbcb6a7).withAlpha(.27f));pg.drawRoundedRectangle(plaque.reduced(8.f,43.f),2.f,.65f);
            pg.setColour(Colour(0xffbcb6a7));pg.setFont(font(8.f,true));pg.drawFittedText("SPECTRAL",plaque.withY(plaque.getBottom()-40.f).withHeight(16.f).toNearestInt(),juce::Justification::centred,1);pg.drawFittedText("4",plaque.withY(plaque.getBottom()-24.f).withHeight(14.f).toNearestInt(),juce::Justification::centred,1);
            paintDopePeak(pg,layout.meter.toFloat(),-60,true);
        }
        else if((type==SkellNoise||type==NoiseGateUnified)&&!layout.meter.isEmpty())paintHushMeter(pg,layout.meter.toFloat(),0,true,type==NoiseGateUnified?60.f:24.f);
        else if(type==SkellMixHead&&!layout.meter.isEmpty()){
            paintMixHeadBadge(pg,mixHeadBadgeBounds(w).toFloat());
            paintMixHeadPeak(pg,layout.meter.toFloat(),-60.f,true);
            pg.setColour(ink.withAlpha(.62f));pg.setFont(font(8.4f,true).withExtraKerningFactor(.11f));
            pg.drawFittedText("DIGITAL TAPE SATURATION",Rectangle<int>(12,tallPanelY(518),w-24,18),juce::Justification::centred,1);
        }
        else if(signatureMeter(type)&&!layout.meter.isEmpty())signatureFrame(pg,layout.meter.toFloat(),type);
        else if((type==StereoUnified||type==VoxRider||type==LevelUnified)&&!layout.meter.isEmpty())identityFrame(pg,layout.meter.toFloat(),identityInk(type));
        else if(identityMeter(type)&&!layout.meter.isEmpty())paintIdentityMeter(pg,layout.meter.toFloat(),type,0,1000,2,0,false,{},true);
        else if(!layout.meter.isEmpty())paintVU(pg,layout.meter.toFloat(),0.f,hasOutputPeak(type),MeterLayer::plate);
        // Subtle engraved separators on five-control hardware, outside all controls.
        if(type!=SkellDope&&mi.numKnobs==5&&!layout.meter.isEmpty()){
            const float y=float(layout.cells[4].getCentreY());
            pg.setColour(ink.withAlpha(.34f));pg.drawHorizontalLine(int(y),24.f,float(layout.cells[4].getX()-8));
            pg.drawHorizontalLine(int(y),float(layout.cells[4].getRight()+8),float(w-24));
        }
        // Sibilance: a small etched bone figure sits outside the centred lower control.
        if((type==DeEss||type==SkellDeEsserFX)&&!editMode&&mi.numKnobs==3){
            // A tactile etched grille, deliberately static, aligned with the original figure.
            for(int row=0;row<6;++row)for(int col=0;col<4;++col){const float xx=float(w)-45.f+col*5.f,yy=449.f+row*5.f;pg.setColour(juce::Colours::black.withAlpha(.35f));pg.fillEllipse(xx,yy+.65f,2.f,2.f);pg.setColour(ink.withAlpha(.40f));pg.fillEllipse(xx,yy,1.5f,1.5f);}
        }
        // Side-mounted value pills provide the separation; no extra grid lines.
        if(editMode){pg.setColour(ink.withAlpha(.24f));pg.drawHorizontalLine(h-52,20,w-20);
            pg.setColour(ink.withAlpha(.68f));pg.setFont(font(8.5f,true));
            pg.drawText(p.series,14,h-49,w-28,8,juce::Justification::centred,false);}
        paintCryptHousing(pg,panelBoundsF,true);
        sharedPanels[key] = out;
    }
}
void SlotComponent::paintNativeFace(Graphics& g) {
    const auto p=originalSpec(type,nativeChoice);const auto& mi=info(type);
    const int w=getWidth(),h=getHeight();if(w<=0||h<=0)return;
    const Colour ink=p.light?Colour(0xff292219):Colour(0xfff0e4cd);
    ensurePanelCached(w,h,editing,panelCache);
    g.setImageResamplingQuality(fastResize?juce::Graphics::lowResamplingQuality:juce::Graphics::mediumResamplingQuality);
    g.setOpacity(1.f);g.drawImage(panelCache,getLocalBounds().toFloat());
    if(supportsExternalKey(type)&&proc.externalKey(index)){const auto* bus=proc.getBus(true,1);const bool enabled=bus&&bus->isEnabled();auto badge=Rectangle<float>(float(w)/2.f-44.f,80.f,88.f,14.f);g.setColour(Colour(0xff171a18));g.fillRoundedRectangle(badge,2.f);g.setColour(Colour(enabled?0xffb4e0b0:0xffeac387));g.setFont(font(9.f,true));g.drawFittedText(enabled?"EXT KEY":"EXT KEY / NO BUS",badge.toNearestInt(),juce::Justification::centred,1);}
    if(type==SkellMixHead&&cells.size()>=4&&g.clipRegionIntersects(mixHeadBadgeBounds(w))){
        auto value=[&](int j){return toReal(info(type).knobs[j],float(cells[size_t(j)]->slider.getValue()));};
        paintMixHeadReadout(g,mixHeadBadgeBounds(w).toFloat(),value(0),value(1),value(3));
    }
    std::array<float,6> signatureValues{};
    if(signatureEffect(type))for(int j=0;j<std::min(int(cells.size()),6);++j)signatureValues[j]=toReal(info(type).knobs[j],float(cells[size_t(j)]->slider.getValue()));
    const auto detail=originalLayout(type,w,editing).detail;
    if(!detail.isEmpty()&&g.clipRegionIntersects(detail)){
        // Repaint only the optical scene; the heavy chassis/faceplate stays cached.
        juce::Graphics::ScopedSaveState scene(g);g.reduceClipRegion(detail);
        const auto r=detail.toFloat();const auto& m=artworkMotion;const int art=legacyArtworkType(type);
        if(type==Eq||type==SkellRubyQ){
            const auto rate=proc.quadGraphRate();float knobs[kMaxKnobs]{};for(int j=0;j<info(type).numKnobs;++j)knobs[j]=float(cells[size_t(j)]->slider.getValue());
            Biquad filters[5],ruby[3];float hp=0.f;
            if(type==Eq)hp=configureQuadEq(filters,rate,knobs);else configureRubyEq(ruby,rate,knobs);
            auto a=r.reduced(8);auto plot=a.withTrimmedLeft(22).withTrimmedTop(13).withTrimmedBottom(12);
            const double top=std::min(20000.,double(rate)*.45);auto xx=[&](double f){return plot.getX()+plot.getWidth()*float(std::log(f/20.)/std::log(top/20.));};
            auto yy=[&](double db){return plot.getY()+plot.getHeight()*float((12.-std::clamp(db,-24.,12.))/36.);};
            const auto tint=Colour(type==SkellRubyQ?0xffffc4a8:0xffa8e0a6);g.setColour(tint.withAlpha(.8f));g.setFont(font(9.f,true));g.drawText("FREQUENCY RESPONSE",a.withHeight(12),juce::Justification::centred);
            g.setFont(font(8.f));for(int db:{12,0,-12,-24}){g.setColour(tint.withAlpha(db==0?.48f:.18f));g.drawHorizontalLine(int(yy(db)),plot.getX(),plot.getRight());g.setColour(tint.withAlpha(.75f));g.drawText(juce::String(db),Rectangle<float>(a.getX(),yy(db)-4,20,8),juce::Justification::centredRight);}
            for(int f:{100,1000,10000})if(f<top){g.setColour(tint.withAlpha(.23f));g.drawVerticalLine(int(xx(f)),plot.getY(),plot.getBottom());g.setColour(tint.withAlpha(.75f));g.drawText(f==100?"100":f==1000?"1k":"10k",Rectangle<float>(xx(f)-12,plot.getBottom()+1,24,10),juce::Justification::centred);}
            juce::Path curve;for(int j=0;j<=120;++j){const double f=20.*std::pow(top/20.,j/120.);const float x=xx(f),y=yy(type==Eq?quadResponseDb(filters,hp,rate,f):rubyResponseDb(ruby,rate,f));if(j==0)curve.startNewSubPath(x,y);else curve.lineTo(x,y);}g.setColour(tint);g.strokePath(curve,juce::PathStrokeType(1.5f));
        }else if(signatureDetail(type))paintSignatureLive(g,r,type,m.phase,m.level,signatureValues,needle,outputDb,&identityDisplay,busRunner,busTarget);else if(identityArt(type)){std::array<float,6> vals{};for(int j=0;j<std::min(int(cells.size()),6);++j)vals[j]=type==Tune&&j==5?float(cells[j]->slider.getValue()):toReal(info(type).knobs[j],float(cells[j]->slider.getValue()));const bool native=hasNativePanel(type);const auto nv=native?proc.nativeDisplayValues(index):NativeValues{};paintIdentityArt(g,r,type,m.phase,m.level,type==ClipUnified?int(vals[3]):0,false,vals,tuneHover,proc.tuneFlats.load(std::memory_order_relaxed),native?&nv:nullptr,type==DelayNative?proc.nativeDelayModel(index):-1,type==DelayNative&&proc.nativeDelayBlocked(index));}else if(type==SkellDemon)paintDemonDetail(g,r,m.phase,m.level,false);else if(isAirPanel(type))paintAirDetail(g,r,art,m.phase,m.level,false);
        else if(art==Reverb||art==Chorus)paintSpaceDetail(g,r,art,m.phase,m.level,false);
        else if(art==Delay||art==Slap)paintTapeDetail(g,r,art==Delay&&nativeChoice==1,m.left,m.right,m.phase);
        else paintWorkshopDetail(g,r,art,m.phase,m.level,false);
        if(type==Doubler||type==Exciter)paintRackLens(g,r.reduced(7.f));
    }
    if(type==DeEss&&!editing)
        paintEngravedFigure(g,{20.f,438.f,30.f,53.f},ink.withAlpha(.65f),BonePose::stand,artworkMotion.phase);
    if(type==SkellDeEsserFX)
        paintEngravedFigure(g,{27.f,34.f,18.f,24.f},ink.withAlpha(.72f),BonePose::stand,artworkMotion.phase);
    if(type==SkellSSL&&!vuRect.isEmpty()){paintSSLReduction(g,vuRect.toFloat(),needle,outputDb,false);}
    else if(type==SkellDope&&!vuRect.isEmpty()){paintDopePeak(g,vuRect.toFloat(),outputDb,false);}
    else if((type==SkellNoise||type==NoiseGateUnified)&&!vuRect.isEmpty()){paintHushMeter(g,vuRect.toFloat(),needle,false,type==NoiseGateUnified?60.f:24.f);}
    else if(type==SkellMixHead&&!vuRect.isEmpty()){
        paintMixHeadPeak(g,vuRect.toFloat(),outputDb,false);
    }else if(signatureMeter(type)&&!vuRect.isEmpty()){
        paintSignatureLive(g,vuRect.toFloat(),type,artworkMotion.phase,artworkMotion.level,signatureValues,needle,outputDb,&identityDisplay,busRunner,busTarget);
        if(type==Flanger||type==DeEsserUnified)paintRackLens(g,vuRect.toFloat().reduced(7.f));
    }else if(hasOutputPeak(type)&&!vuRect.isEmpty()){
        paintVU(g,vuRect.toFloat(),outputDb,true,MeterLayer::needle);

    }else if((type==StereoUnified||type==VoxRider||type==LevelUnified)&&!vuRect.isEmpty()){
        paintSignedInstrument(g,vuRect.toFloat(),type,needle);
    }else if(identityMeter(type)&&!vuRect.isEmpty()){
        auto v=[&](int j){return j<int(cells.size())?toReal(info(type).knobs[j],float(cells[size_t(j)]->slider.getValue())):0.f;};
        const bool advanced=hasAdvancedEngine(type)&&proc.apvts.getRawParameterValue(SkellierProcessor::advancedId(index,advMode))->load()>.5f;
        std::array<float,8> gr{};if(type==Multiband&&advanced)for(int j=0;j<8;++j)gr[j]=proc.advancedBandReduction(index,j);
        paintIdentityMeter(g,vuRect.toFloat(),type,needle,type==Resonance?v(2):v(0),type==Resonance?v(3):v(1),type==DynamicEQ?v(3):0,advanced,gr,false);
        if(type==Multiband||type==Resonance)paintRackLens(g,vuRect.toFloat().reduced(7.f));
    }else if(mi.hasVU&&!vuRect.isEmpty()){
        paintVU(g,vuRect.toFloat(),needle,false,MeterLayer::needle);

    }
    if(!powerBtn.getToggleState()||dimmedBySolo){
        g.setColour(juce::Colours::black.withAlpha(dimmedBySolo?.38f:.22f));
        g.fillRoundedRectangle(cryptSeatBounds(getLocalBounds().toFloat(),true),2.f);
    }
}

void SlotComponent::paintFaceplate(Graphics& g,Rectangle<float>) {paintNativeFace(g);}

void SlotComponent::paint(Graphics& g) {
    auto b = getLocalBounds().toFloat();
    if (type == Empty) paintEmpty(g, b); else paintFaceplate(g, b);
}
void SlotComponent::paintOverChildren(Graphics& g){
    const auto b=getLocalBounds().toFloat();
    if(selectedCrypt){g.setColour(Colour(0xffc6b483).withAlpha(.72f));g.drawRoundedRectangle(b.reduced(1.2f),3.f,1.2f);}
    if (dragOver) {
        const auto ink=effectDropColour(draggedModule);
        g.setColour(ink);if(dropAction!=DropAction::insertBefore&&dropAction!=DropAction::insertAfter)g.drawRoundedRectangle(b.reduced(2.0f),4.f,1.8f);
        // RackStrip paints a single marker centered on the rail between Crypts.
        if(dropAction==DropAction::replace||dropAction==DropAction::swap){auto badge=b.withSizeKeepingCentre(168.f,30.f).withY(81.f);paintHardwarePlate(g,badge,Colour(0xff45382c),true,4.f,2.f);paintRecessedWindow(g,badge.reduced(3.f),3.f);g.setColour(ink.interpolatedWith(juce::Colours::white,.65f));g.drawRoundedRectangle(badge.reduced(1.f),4.f,.8f);g.setFont(font(12.f,true));g.drawText(juce::String(dropAction==DropAction::replace?"REPLACE CRYPT ":"SWAP WITH CRYPT ")+slotLetter(index),badge,juce::Justification::centred);}
    }
}

SlotComponent::~SlotComponent(){
    if(activeCallout!=nullptr){activeCallout->exitModalState(0);activeCallout->setVisible(false);activeCallout=nullptr;}
    if(keyAnalysis)keyAnalysis->cancelled.store(true,std::memory_order_relaxed);
    keyChooser.reset();keyWorker.reset();
}
void SlotComponent::chooseKeyAnalysisFile(){
    if(type!=Tune||keyChooser||keyAnalysis)return;
    const auto revision=proc.slotRevision(index);
    keyChooser=std::make_unique<juce::FileChooser>("Analyze instrumental WAV",juce::File::getSpecialLocation(juce::File::userMusicDirectory),"*.wav");
    juce::Component::SafePointer<SlotComponent> safe(this);
    keyChooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe,revision](const juce::FileChooser& chooser){
        if(safe==nullptr)return;
        const auto file=chooser.getResult();
        if(safe->actionStillValid(Tune,revision))safe->beginKeyAnalysis(file);
        juce::MessageManager::callAsync([safe]{if(safe!=nullptr)safe->keyChooser.reset();});
    });
}
bool SlotComponent::beginKeyAnalysis(const juce::File& file){
    if(type!=Tune||proc.slotType(index)!=Tune||keyAnalysis||!file.existsAsFile()||!file.hasFileExtension("wav"))return false;
    auto state=std::make_shared<KeyAnalysisState>();state->revision=proc.slotRevision(index);
    state->root=proc.apvts.getParameter(SkellierProcessor::knobId(index,3))->getValue();
    state->scale=proc.apvts.getParameter(SkellierProcessor::knobId(index,4))->getValue();
    if(!keyWorker)keyWorker=std::make_unique<juce::ThreadPool>(1,0,juce::Thread::Priority::low);
    keyAnalysis=state;
    keyWorker->addJob(std::function<void()>([state,file]{
        try{state->result=skl::suggestKeyFromFile(file,state->cancelled);}catch(...){state->result={};}
        state->complete.store(true,std::memory_order_release);
    }));
    if(onNotice)onNotice("Analyzing instrumental key...");return true;
}
void SlotComponent::pollKeyAnalysis(){
    if(!keyAnalysis)return;
    if(!actionStillValid(Tune,keyAnalysis->revision))keyAnalysis->cancelled.store(true,std::memory_order_relaxed);
    if(!keyAnalysis->complete.load(std::memory_order_acquire))return;
    auto state=std::move(keyAnalysis);
    if(state->cancelled.load(std::memory_order_relaxed))return;
    auto unchanged=[this,state]{return actionStillValid(Tune,state->revision)&&proc.apvts.getParameter(SkellierProcessor::knobId(index,3))->getValue()==state->root&&proc.apvts.getParameter(SkellierProcessor::knobId(index,4))->getValue()==state->scale;};
    if(!unchanged()){if(onNotice)onNotice("Key changed during analysis; result discarded");return;}
    const auto result=state->result;
    if(result.status==KeySuggestion::Status::insufficientAudio||result.status==KeySuggestion::Status::insufficientVariety){if(onNotice)onNotice("No reliable musical key found");return;}
    juce::PopupMenu menu;menu.setLookAndFeel(&getLookAndFeel());
    menu.addSectionHeader(result.status==KeySuggestion::Status::suggestion?"Suggested key - choose to apply":"Ambiguous key - check by ear");
    for(int i=0;i<3;++i){const auto c=result.candidates[i];if(c.root>=0)menu.addItem(i+1,tuneNoteName(c.root,proc.tuneFlats.load())+(c.mode?" minor":" major"));}
    menu.addSeparator();menu.addItem(4,"Keep current key");
    juce::Component::SafePointer<SlotComponent> safe(this);
    const auto detail=originalLayout(type,getWidth(),editing).detail.toFloat();
    auto options=juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(tuneRootBounds(detail).toNearestInt())).withMinimumWidth(230).withStandardItemHeight(28);
    if(onNotice)onNotice("Choose a suggested key or keep current key");
    if(auto* parent=findParentComponentOfClass<RackUI>())options=options.withParentComponent(parent);
    menu.showMenuAsync(options,[safe,state,result](int choice){
        if(safe==nullptr||choice<1||choice>3||!safe->actionStillValid(Tune,state->revision))return;
        if(safe->proc.apvts.getParameter(SkellierProcessor::knobId(safe->index,3))->getValue()!=state->root||safe->proc.apvts.getParameter(SkellierProcessor::knobId(safe->index,4))->getValue()!=state->scale)return;
        const auto c=result.candidates[size_t(choice-1)];
        if(safe->proc.applySuggestedKey(safe->index,c.root,c.mode)){safe->repaint();if(safe->onNotice)safe->onNotice("Key applied - Undo restores previous key");}
    });
}
bool SlotComponent::selectTuneKey(juce::Point<float> point,bool commit){
    if(type!=Tune)return false;const auto detail=originalLayout(type,getWidth(),editing).detail.toFloat();
    const int note=tuneKeyAt(detail,point);if(note!=tuneHover){tuneHover=note;repaint(detail.toNearestInt());}
    if(note>=0){if(commit&&cells.size()==7)cells[3]->slider.setValue(note/11.0,juce::sendNotificationSync);return true;}

    return false;
}
bool SlotComponent::showTuneMenu(juce::Point<float> point){
    if(type!=Tune||proc.slotType(index)!=Tune||cells.size()!=7)return false;
    const auto detail=originalLayout(type,getWidth(),editing).detail.toFloat();const auto roots=tuneRootBounds(detail),modes=tuneScaleBounds(detail);const bool root=roots.contains(point);if(!root&&!modes.contains(point))return false;
    juce::PopupMenu menu;menu.setLookAndFeel(&getLookAndFeel());const int current=int(std::lround(cells[root?3:4]->slider.getValue()*(root?11:2)));
    if(root){const bool flats=proc.tuneFlats.load(std::memory_order_relaxed);for(int n=0;n<12;++n)menu.addItem(n+1,tuneNoteName(n,flats),true,n==current);menu.addSeparator();menu.addItem(30,"Use sharps (#)",true,!flats);menu.addItem(31,"Use flats (b)",true,flats);}
    else{const char* labels[]={"Chromatic","Major","Minor"};for(int n=0;n<3;++n)menu.addItem(n+1,labels[n],true,n==current);}
    // Skell Key reception is automatic; the musical controls remain editable.
    juce::Component::SafePointer<SlotComponent> safe(this);const auto target=localAreaToGlobal((root?roots:modes).toNearestInt());
    auto options=juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(target).withMinimumWidth(120);
    if(auto* parent=findParentComponentOfClass<RackUI>())options=options.withParentComponent(parent);
    const auto revision=proc.slotRevision(index);
    menu.showMenuAsync(options,[safe,root,revision](int choice){
        if(safe==nullptr||safe->type!=Tune||!safe->actionStillValid(Tune,revision)||safe->cells.size()!=7||choice==0)return;
        if(root&&(choice==30||choice==31)){safe->proc.tuneFlats.store(choice==31,std::memory_order_relaxed);safe->repaint();return;}
        if(choice>=1&&choice<=(root?12:3)){
            const double next=double(choice-1)/(root?11:2);
            if(std::abs(next-safe->cells[root?3:4]->slider.getValue())>1e-6&&safe->cells[root?3:4]->slider.onBeforeDiscreteEdit)
                safe->cells[root?3:4]->slider.onBeforeDiscreteEdit(false);
            safe->cells[root?3:4]->slider.setValue(next,juce::sendNotificationSync);
            safe->repaint();
        }
    });return true;
}
void SlotComponent::mouseMove(const juce::MouseEvent& e){
    selectTuneKey(e.position,false);
    setMouseCursor(dragging ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}
void SlotComponent::mouseDown(const juce::MouseEvent& e) {
    dragging=false;
    if(!e.mods.isPopupMenu()&&!e.mods.isLeftButtonDown())return;
    if(!e.mods.isPopupMenu()&&(showTuneMenu(e.position)||selectTuneKey(e.position,true)))return;
    if(type!=Empty&&!e.mods.isPopupMenu()){
        // Defer selection/monitoring for the drag header (y in [20, 92]) to mouseUp so dragging
        // the effect title doesn't trigger a redundant monitor switch or repaint.
        if(e.getPosition().y>92&&proc.slotType(index)==type){
            if(onSelected)onSelected(index);
            if(proc.monitoredCrypt()!=index)proc.monitorCrypt(index);
            if(onNotice)onNotice(juce::String(displayName(type))+" / Crypt "+slotLetter(index));
        }
        return;
    }
    showSlotMenu(e.getPosition(),e.mods.isPopupMenu());
}
void SlotComponent::mouseUp(const juce::MouseEvent& e) {
    setMouseCursor(juce::MouseCursor::NormalCursor);
    if(type==Empty||e.mods.isPopupMenu()||dragging||e.getDistanceFromDragStart()>=5)return;
    if(e.getMouseDownY()>=20&&e.getMouseDownY()<=92&&proc.slotType(index)==type){
        if(onSelected)onSelected(index);
        if(proc.monitoredCrypt()!=index)proc.monitorCrypt(index);
        if(onNotice)onNotice(juce::String(displayName(type))+" / Crypt "+slotLetter(index));
    }
}
bool SlotComponent::keyPressed(const juce::KeyPress& key){if(key==juce::KeyPress::returnKey){showSlotMenu();return true;}return false;}
void SlotComponent::showModulePresetMenu(){
    if(proc.slotType(index)!=type)return;
    const int originalType=type;const auto& presets=rackModulePresets(originalType);if(originalType==Empty)return;
    juce::PopupMenu menu;menu.setLookAndFeel(&getLookAndFeel());
    for(int j=0;j<int(presets.size());++j){const auto& preset=presets[size_t(j)];bool matches=int(preset.values.size())==info(originalType).numKnobs;
        for(int k=0;matches&&k<info(originalType).numKnobs;++k)matches=std::abs(proc.apvts.getRawParameterValue(SkellierProcessor::knobId(index,k))->load()-toNorm(info(originalType).knobs[k],preset.values[size_t(k)]))<1e-5f;
        menu.addItem(j+1,preset.name,true,matches);
    }
    const auto saved=userPresetFiles(proc,originalType);
    if(!saved.empty()){
        menu.addSeparator();menu.addSectionHeader("USER PRESETS");
        const auto labels=skellcore::presets::flatPresetLabels(saved);
        for(size_t j=0;j<saved.size();++j)menu.addItem(userPresetFirst+int(j),labels[j]);
    }else if(!proc.presetIndex.hasSnapshot())menu.addSectionHeader("Scanning user presets - reopen menu");
    if(proc.presetIndex.limited())menu.addSectionHeader("Library limit reached");
    menu.addSeparator();menu.addItem(saveNamedPresetId,"Save to User presets...");menu.addItem(1001,"Export effect preset...");menu.addItem(1002,"Import effect preset...");
    auto options=juce::PopupMenu::Options().withTargetComponent(&modulePresetButton).withMinimumWidth(208).withStandardItemHeight(24).withMaximumNumColumns(1);
    if(auto* parent=findParentComponentOfClass<RackUI>())options=options.withParentComponent(parent);
    juce::Component::SafePointer<SlotComponent> safe(this);
    const auto revision=proc.slotRevision(index);
    menu.showMenuAsync(options,[safe,originalType,revision,saved](int choice){
        if(safe==nullptr||choice<=0||safe->type!=originalType||!safe->actionStillValid(originalType,revision))return;
        if(choice==saveNamedPresetId){safe->saveNamedEffectPreset();return;}
        if(choice==1001||choice==1002){safe->chooseEffectPresetFile(choice==1001);return;}
        if(choice>=userPresetFirst){
            const auto j=size_t(choice-userPresetFirst);if(j>=saved.size())return;
            const bool ok=safe->proc.loadEffectPreset(safe->index,originalType,saved[j]);
            safe->repaint();if(safe->onNotice)safe->onNotice(ok?"Effect preset: "+saved[j].getFileNameWithoutExtension():"Invalid effect preset or file error");return;
        }
        if(safe->proc.applyModulePreset(safe->index,originalType,choice-1)){safe->repaint();if(safe->onNotice)safe->onNotice(juce::String(displayName(originalType))+" / "+rackModulePresets(originalType)[size_t(choice-1)].name);}
    });
}
void SlotComponent::saveNamedEffectPreset(){
    if(namedEffectDialog||effectPresetChooser||type==Empty||proc.slotType(index)!=type)return;
    if(pendingEffectWrite||proc.presetWriter.busy()){if(onNotice)onNotice("Preset save in progress");return;}
    auto* parent=findParentComponentOfClass<RackUI>();if(!parent)return;
    const int originalType=type;const auto revision=proc.slotRevision(index);
    namedEffectDialog=std::make_unique<juce::AlertWindow>("Save effect preset","Duplicate names create a new copy.",juce::MessageBoxIconType::NoIcon,parent);
    preparePresetNameDialog(*namedEffectDialog,*parent,displayName(originalType));
    juce::Component::SafePointer<SlotComponent> safe(this);
    namedEffectDialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,originalType,revision](int result){
        if(safe==nullptr||!safe->namedEffectDialog)return;
        if(result==1&&safe->actionStillValid(originalType,revision)){
            safe->pendingEffectWrite=safe->proc.presetWriter.submit(presetFolder(true),safe->namedEffectDialog->getTextEditorContents("name"),".skelleffect",juce::String{},safe->proc.effectPresetSignature(safe->index,originalType));
            if(safe->pendingEffectWrite)safe->pendingEffectType=originalType;
            if(safe->onNotice)safe->onNotice(safe->pendingEffectWrite?"Saving effect preset...":"Could not start preset save");
        }
        juce::MessageManager::callAsync([safe]{if(safe!=nullptr)safe->namedEffectDialog.reset();});
    }),false);
}
void SlotComponent::pollPresetWrite(){
    if(!pendingEffectWrite||!pendingEffectWrite->ready())return;
    const auto file=pendingEffectWrite->file;pendingEffectWrite.reset();
    if(file!=juce::File{}){proc.presetIndex.remember(file,pendingEffectType);proc.refreshPresetIndex();}
    if(onNotice)onNotice(file!=juce::File{}?"Effect preset saved: "+file.getFileNameWithoutExtension():"Could not save effect preset");
}
void SlotComponent::chooseEffectPresetFile(bool save){
    const int originalType=type;const auto revision=proc.slotRevision(index);
    if(effectPresetChooser||namedEffectDialog)return;
    if(save&&proc.presetWriter.busy()){if(onNotice)onNotice("Preset save in progress");return;}
    auto* parent=findParentComponentOfClass<RackUI>();if(!parent)return;
    effectPresetChooser=skellcore::presets::embeddedChooser(*parent,save?"Export effect preset":"Import effect preset",presetStartFile(save,true),"*.skelleffect");
    juce::Component::SafePointer<SlotComponent> safe(this);
    effectPresetChooser->launchAsync(skellcore::presets::chooserFlags(save),[safe,save,originalType,revision](const juce::FileChooser& chooser){
        if(safe==nullptr)return;auto file=chooser.getResult();if(file!=juce::File{}&&safe->actionStillValid(originalType,revision)){
            if(save)file=skellcore::presets::selectedSaveTarget(file,".skelleffect");
            const bool ok=file!=juce::File{}&&(save?safe->proc.saveEffectPreset(safe->index,originalType,file):safe->proc.loadEffectPreset(safe->index,originalType,file));
            if(safe->onNotice)safe->onNotice(ok?(save?"Effect preset saved":"Effect preset loaded"):(file==juce::File{}?"Choose a different file name or confirm the exact extension":"Invalid effect preset or file error"));safe->repaint();
        }
        // Dispose after the chooser's callback returns.
        juce::MessageManager::callAsync([safe]{if(safe!=nullptr)safe->effectPresetChooser.reset();});
    });
    skellcore::presets::styleEmbeddedChooser(*parent,Colour(0xff211e19));
}
void SlotComponent::showSlotMenu(juce::Point<int> anchor,bool context){
    if(proc.slotType(index)!=type)rebuild();
    // Empty slots can add effects without opening the module library.
    // Popups are asynchronous; do not retain an unsafe editor pointer.
    juce::PopupMenu menu;menu.setLookAndFeel(&getLookAndFeel());
    const int copied=proc.copiedEffectType();
    if(type==Empty){
        if(context){menu.addItem(26,"Remove Crypt");menu.addSeparator();}
        if(copied>Empty&&copied<kNumRackTypes&&importedAvailable(copied)){
            menu.addItem(25,"Paste "+juce::String(displayName(copied)));menu.addSeparator();
        }
        const int cats[]={CatDynamics,CatTone,CatSpace,CatUtility};
        const char* labels[]={"Dynamics","Tone / EQ","Modulation / Space","Utility"};
        for(int i=0;i<4;++i){
            juce::PopupMenu group;
            for(int t=1;t<kNumRackTypes;++t)if(catalogVisible(t)&&info(t).cat==cats[i])
                group.addItem(100+t,displayName(t));
            menu.addSubMenu(labels[i],group);
        }
    }else{
        menu.addSectionHeader(displayName(type));
        juce::PopupMenu mixMenu,gainMenu;
        for(int i=0;i<=10;++i)mixMenu.addItem(400+i,juce::String(i*10)+"%",true,std::abs(proc.cryptMix(index)-i*.1f)<.005f);
        for(int i=-24;i<=12;i+=2)gainMenu.addItem(500+i+24,juce::String(i)+" dB",true,std::abs(proc.cryptGain(index)-i)<.05f);
        juce::PopupMenu balance,monitor,settings;
        balance.addSubMenu("Mix  /  "+juce::String(proc.cryptMix(index)*100.f,0)+"%",mixMenu);
        balance.addSubMenu("Gain  /  "+juce::String(proc.cryptGain(index),1)+" dB",gainMenu);
        monitor.addItem(10,"Levels",true,proc.monitoredCrypt()==index&&!proc.monitoringDynamics()&&!proc.monitoringSpectrum());
        monitor.addItem(11,"Dynamics",true,proc.monitoredCrypt()==index&&proc.monitoringDynamics());
        monitor.addItem(15,"Spectrum / Loudness",true,proc.monitoredCrypt()==index&&proc.monitoringSpectrum());
        monitor.addItem(12,"Off",proc.monitoredCrypt()==index);
        menu.addItem(1,proc.slotOn(index)?"Mute / Bypass":"Unmute / Enable");
        menu.addItem(2,proc.isSlotSoloed(index)?"Exit solo":"Solo",true,proc.isSlotSoloed(index));
        if(proc.anySolo())menu.addItem(27,"Clear all solos");
        bool hasRoom=false;for(int i=0;i<kNumSlots;++i)hasRoom|=proc.slotType(i)==Empty;
        if(supportsExternalKey(type)){juce::PopupMenu key;key.addItem(13,"Internal",true,!proc.externalKey(index));key.addItem(14,"External (host sidechain)",true,proc.externalKey(index));settings.addSubMenu("Detector source",key);}
        if(type==VocalComp){juce::PopupMenu character;const char* labels[]={"Balanced","Peak Control","Smooth Leveling"};for(int i=0;i<3;++i)character.addItem(16+i,labels[i],true,proc.compCharacter(index)==i);settings.addSubMenu("Character",character);}
        if(type==Resonance){juce::PopupMenu engine;const bool adv=proc.apvts.getRawParameterValue(SkellierProcessor::advancedId(index,advMode))->load()>.5f;const int current=!adv?0:proc.resonancePrecision(index)?2:1;const char* labels[]={"Classic","Advanced","Precision"};for(int i=0;i<3;++i)engine.addItem(19+i,labels[i],true,current==i);settings.addSubMenu("Resonance engine",engine);}
        if(type==EchoUnified){juce::PopupMenu direction;direction.addItem(23,"Left first",true,!proc.echoRightFirst(index));direction.addItem(24,"Right first",true,proc.echoRightFirst(index));settings.addSubMenu("Ping-pong direction",direction);}
        if(type==Tune)settings.addItem(22,"Suggest key from WAV...",!keyAnalysis&&!keyChooser);
        settings.addItem(3,"Move left",index>0);
        settings.addItem(4,"Move right",index<kNumSlots-1);
        settings.addSeparator();
        settings.addItem(7,"Copy settings");
        settings.addItem(8,"Paste settings",proc.canPasteSlotControls(index,type));
        settings.addItem(9,"Reset controls");
        juce::PopupMenu automation;int automationId=600;
        auto mapParameter=[&](const juce::String& label,const juce::String& id){
            if(auto* parameter=proc.apvts.getParameter(id))automation.addItem(automationId++,label+"  /  "+parameter->getName(120),false);
        };
        for(int k=0;k<info(type).numKnobs;++k)mapParameter(info(type).knobs[k].label,SkellierProcessor::knobId(index,k));
        mapParameter("Power",SkellierProcessor::onId(index));
        mapParameter("Mix",SkellierProcessor::cryptMixId(index));
        mapParameter("Gain",SkellierProcessor::cryptGainId(index));
        settings.addSubMenu("Automation names",automation);
        const auto presets=proc.modulePresetNames(type);if(!presets.isEmpty()){juce::PopupMenu group;for(int j=0;j<presets.size();++j)group.addItem(200+j,presets[j]);settings.addSubMenu("Presets",group);}
        juce::PopupMenu replacements;
        const int categories[]={CatDynamics,CatTone,CatSpace,CatUtility};
        const char* labels[]={"Dynamics","Tone / EQ","Modulation / Space","Utility"};
        for(int c=0;c<4;++c){juce::PopupMenu group;for(int t=1;t<kNumRackTypes;++t)if(catalogVisible(t)&&info(t).cat==categories[c])group.addItem(100+t,displayName(t));replacements.addSubMenu(labels[c],group);}
        menu.addSubMenu("Replace",replacements);
        menu.addItem(5,"Duplicate",hasRoom);
        menu.addSubMenu("Mix & Gain",balance);
        menu.addSubMenu("Monitor",monitor);
        menu.addSubMenu("Settings",settings);
        menu.addSeparator();menu.addItem(6,"Remove");
    }
    juce::Component::SafePointer<SlotComponent> safe(this);
    const int originalType=type;const auto revision=proc.slotRevision(index);
    if(anchor.x<0||anchor.y<0)anchor=getLocalBounds().getCentre();
    const auto screen=localPointToGlobal(anchor);
    auto options=juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea({screen.x,screen.y,1,1}).withMinimumWidth(230).withStandardItemHeight(29);
    if(auto* parent=findParentComponentOfClass<RackUI>())options=options.withParentComponent(parent);
    menu.showMenuAsync(options,[safe,originalType,revision,copied](int choice){
        if(safe==nullptr||choice==0||!safe->actionStillValid(originalType,revision))return;
        auto& p=safe->proc;const int slot=safe->index;
        if(choice>=101&&choice<100+kNumRackTypes){
            if(!catalogVisible(choice-100))return;
            if(originalType==Empty?p.addModule(choice-100,slot):p.replaceModule(choice-100,slot)){if(safe->onSelected)safe->onSelected(slot);if(safe->onNotice)safe->onNotice(juce::String(displayName(choice-100))+" added to crypt "+slotLetter(slot));}
            else if(safe->onNotice)safe->onNotice("Unable to add effect");
        }else if(choice>=400&&choice<=410){
            p.setCryptBalance(slot,originalType,float(choice-400)*.1f,p.cryptGain(slot));
        }else if(choice>=500&&choice<=536){
            p.setCryptBalance(slot,originalType,p.cryptMix(slot),float(choice-524));
        }else if(choice>=10&&choice<=12){
            p.monitorCrypt(choice==12?-1:slot,choice==11);
        }else if(choice>=16&&choice<=18){
            p.setCompCharacter(slot,originalType,choice-16);
        }else if(choice>=19&&choice<=21){
            p.setResonanceEngine(slot,originalType,choice-19);
        }else if((choice==23||choice==24)&&originalType==EchoUnified){
            p.setEchoRightFirst(slot,originalType,choice==24);
        }else if(choice==26&&originalType==Empty){
            if(safe->onRemoveCrypt)safe->onRemoveCrypt(slot);
        }else if(choice==25&&originalType==Empty){
            if(p.pasteCopiedEffect(slot,copied)){if(safe->onSelected)safe->onSelected(slot);if(safe->onNotice)safe->onNotice("Effect copied into Crypt "+slotLetter(slot));}
        }else if(choice==22&&originalType==Tune){
            safe->chooseKeyAnalysisFile();
        }else if(choice==15){
            p.monitorSpectrum(slot);
        }else if(choice==13||choice==14){
            p.setExternalKey(slot,originalType,choice==14);
        }else if(choice==1){
            p.toggleSlotPower(slot,originalType);
        }else if(choice==2){
            p.toggleSolo(slot);
            if(auto* rack=safe->findParentComponentOfClass<RackUI>())rack->syncAllSolo();
            else if(auto* strip=safe->findParentComponentOfClass<RackStrip>())
                for(auto& s:strip->slots)if(s)s->syncSolo();
            else
                safe->syncSolo();
        }else if(choice==27){
            p.clearSolo();
            if(auto* rack=safe->findParentComponentOfClass<RackUI>())rack->syncAllSolo();
            else if(auto* strip=safe->findParentComponentOfClass<RackStrip>())
                for(auto& s:strip->slots)if(s)s->syncSolo();
            else
                safe->syncSolo();
        }
        else if(choice==3||choice==4)p.moveSlot(slot,slot+(choice==3?-1:1),false);
        else if(choice==5){
            int free=-1;for(int i=0;i<kNumSlots;++i)if(p.slotType(i)==Empty){free=i;break;}
            if(free>=0){p.moveSlot(slot,free,true);if(safe->onSelected)safe->onSelected(free);}
            else if(safe->onNotice)safe->onNotice("Rack full — remove an effect to duplicate");
        }else if(choice==6)p.removeSlot(slot);
        else if(choice==7){if(p.copySlotControls(slot,originalType)&&safe->onNotice)safe->onNotice("Effect settings copied");}
        else if(choice==8){if(p.pasteSlotControls(slot,originalType)&&safe->onNotice)safe->onNotice("Effect settings pasted — Undo restores previous controls");}
        else if(choice==9){if(p.resetSlotControls(slot,originalType)&&safe->onNotice)safe->onNotice("Effect reset — Undo restores previous controls");}
        else if(choice>=200)p.applyModulePreset(slot,originalType,choice-200);
    });
}

static juce::Image paintEffectMiniCached(int type) {
    if (type < 0 || type >= skl::kNumRackTypes) return {};
    static std::array<juce::Image, skl::kNumRackTypes> minis;
    auto& mini = minis[static_cast<size_t>(type)];
    if (!mini.isValid()) {
        mini = juce::Image(juce::Image::ARGB, 84, 70, true, juce::SoftwareImageType());
        Graphics mg(mini);
        mg.addTransform(juce::AffineTransform::scale(2.f));
        if (signatureEffect(type)) paintSignatureMini(mg, Rectangle<float>(0, 0, 42, 35), type);
        else if (identityMeter(type) || identityArt(type)) paintIdentityMini(mg, Rectangle<float>(0, 0, 42, 35), type);
        else paintOriginalMini(mg, Rectangle<float>(0, 0, 42, 35), type);
    }
    return mini;
}
static juce::Image paintEffectDragBadge(int type, const char* hint) {
    juce::Image image(juce::Image::ARGB, 224, 66, true, juce::SoftwareImageType());
    Graphics g(image);
    auto r = image.getBounds().toFloat().reduced(3);
    g.setColour(juce::Colours::black.withAlpha(.7f)); g.fillRoundedRectangle(r.translated(1, 2), 6);
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff423b30), r.getY(), Colour(0xff171816), r.getBottom())); g.fillRoundedRectangle(r, 6);
    const auto accent = effectDropColour(type); g.setColour(accent); g.drawRoundedRectangle(r, 6, 1.2f);
    auto icon = r.removeFromLeft(70).reduced(8, 7);
    g.setOpacity(1.f); g.drawImage(paintEffectMiniCached(type), icon);
    auto text = r.reduced(5, 8); g.setColour(pal::ink); g.setFont(font(16.f, true));
    g.drawFittedText(displayName(type), text.removeFromTop(22).toNearestInt(), juce::Justification::centredLeft, 1);
    g.setColour(accent.brighter(.14f)); g.setFont(font(11.f));
    g.drawFittedText(hint, text.toNearestInt(), juce::Justification::centredLeft, 1);
    return image;
}

void SlotComponent::mouseDrag(const juce::MouseEvent& e) {
    if(e.mods.isPopupMenu()||!e.mods.isLeftButtonDown())return;
    if(type==Tune&&tuneKeyAt(originalLayout(type,getWidth(),editing).detail.toFloat(),e.getMouseDownPosition().toFloat())>=0){selectTuneKey(e.position,true);return;}
    // Allow grabbing anywhere across the faceplate header (including SKELL and the effect title).
    if (type == Empty || proc.slotType(index)!=type || dragging || e.mods.isPopupMenu() || !e.mods.isLeftButtonDown() || e.getMouseDownY() < 20 || e.getMouseDownY() > 92 || e.getDistanceFromDragStart() < 5) return;
    if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor(this))if(!c->isDragAndDropActive()){
        const int w = getWidth(), h = getHeight();
        if (w <= 0 || h <= 0) return;
        dragging = true;
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        syncArtwork();
        // Cached 0.65x translucent faceplate ghost: keeps the original look the user liked
        // while avoiding JUCE's slow 2x (490x1324) snapshot + radial mask composite.
        // Scale factor divides by editor zoom z so the ghost matches the exact on-screen
        // slot size and tracks the cursor pixel-for-pixel at every scale (0.60x-1.50x).
        ensurePanelCached(w, h, editing, panelCache);
        using GhostKey = std::tuple<int,int,int,int,bool>;
        static std::map<GhostKey, juce::Image> sharedGhosts;
        const GhostKey key{type, w, h, nativeChoice, editing};
        juce::Image ghost;
        auto it = sharedGhosts.find(key);
        if (it != sharedGhosts.end() && it->second.isValid()) {
            ghost = it->second;
        } else {
            if (sharedGhosts.size() >= 32) sharedGhosts.clear();
            const int gw = std::max(1, juce::roundToInt(w * 0.65f));
            const int gh = std::max(1, juce::roundToInt(h * 0.65f));
            ghost = juce::Image(juce::Image::ARGB, gw, gh, true, juce::SoftwareImageType());
            Graphics gg(ghost);
            gg.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
            gg.setOpacity(0.62f);
            gg.drawImage(panelCache, 0.f, 0.f, float(gw), float(gh), 0.f, 0.f, float(panelCache.getWidth()), float(panelCache.getHeight()));
            gg.setOpacity(0.85f);
            gg.setColour(effectDropColour(type));
            gg.drawRoundedRectangle(juce::Rectangle<float>(0.5f, 0.5f, float(gw) - 1.f, float(gh) - 1.f), 4.f, 1.5f);
            sharedGhosts[key] = ghost;
        }
        const double zoom = std::max(0.25, double(proc.editorScale.load(std::memory_order_relaxed)));
        const auto offset = juce::Point<int>(-e.getMouseDownX(), -e.getMouseDownY());
        c->startDragging(rackDragDescription(), this, juce::ScaledImage(ghost, 0.65 / zoom), false, &offset, &e.source);
    }
}

juce::String SlotComponent::rackDragDescription() const {return "slot:"+juce::String(index)+":"+juce::String(proc.slotRevision(index));}
int SlotComponent::insertionBoundary() const noexcept {
    return !dragOver?-1:dropAction==DropAction::insertBefore?index:dropAction==DropAction::insertAfter?index+1:-1;
}
void SlotComponent::clearDragFeedback(){const bool dirty=dragOver||draggedModule!=0;dragOver=false;draggedModule=0;dragging=false;dropAction=DropAction::none;setMouseCursor(juce::MouseCursor::NormalCursor);if(dirty){repaint();if(auto* parent=getParentComponent())parent->repaint(getBounds().expanded(9,0));}}
void SlotComponent::syncTransientState(){
    pollKeyAnalysis();
    if(type==EchoUnified&&proc.slotType(index)==type&&!cells.empty())cells[0]->refreshReadout();
    const auto revision=proc.slotRevision(index);
    if(observedRevision!=revision){observedRevision=revision;clearDragFeedback();lastIdentitySequence=0;if(identityDisplay.frame.type!=0){identityDisplay.clear();lastIdentityFrame=0.;repaint(vuRect);}if(type==LevelUnified){outputDb=-60.f;repaint(vuRect);}if(emptyLid.amount()>0.f){emptyLid.reset();repaint();}}
    if(activeCallout!=nullptr&&calloutRevision!=revision){activeCallout->dismiss();activeCallout=nullptr;}
}
bool SlotComponent::isInterestedInDragSource(const SourceDetails& d) {return acceptsDrop(d,juce::ModifierKeys::getCurrentModifiers().isAltDown());}
bool SlotComponent::acceptsDrop(const SourceDetails& d,bool copy) const {
    const auto text=d.description.toString();
    if(text.startsWith("mod:")){
        auto* tile=dynamic_cast<ModuleTile*>(d.sourceComponent.get());
        const int t=text.substring(4).getIntValue();
        const auto* lib=tile?tile->findParentComponentOfClass<LibraryPanel>():nullptr;
        return tile&&tile->isVisible()&&lib&&lib->isVisible()&&juce::DragAndDropContainer::findParentDragContainerFor(tile)==juce::DragAndDropContainer::findParentDragContainerFor(const_cast<SlotComponent*>(this))&&tile->type==t&&text=="mod:"+juce::String(t)&&t>Empty&&t<kNumRackTypes&&catalogVisible(t);
    }
    if(text.startsWith("slot:")){const auto* slot=dynamic_cast<SlotComponent*>(d.sourceComponent.get());return slot&& &slot->proc==&proc&&juce::DragAndDropContainer::findParentDragContainerFor(const_cast<SlotComponent*>(slot))==juce::DragAndDropContainer::findParentDragContainerFor(const_cast<SlotComponent*>(this))&&slot->index!=index&&text==slot->rackDragDescription()&&proc.slotType(slot->index)!=Empty&&(!copy||proc.slotType(index)==Empty);}
    return false;
}
SlotComponent::DropAction SlotComponent::libraryDropAction(juce::Point<int> point) const {
    if(proc.slotType(index)==Empty)return DropAction::add;
    const int edge=std::max(12,getWidth()/12);
    const bool before=point.x<edge,after=point.x>=getWidth()-edge;
    if(!before&&!after)return DropAction::replace;
    const int target=index+(after?1:0);
    for(int i=target;i<kNumSlots;++i)if(proc.slotType(i)==Empty)return before?DropAction::insertBefore:DropAction::insertAfter;
    return DropAction::none;
}
void SlotComponent::itemDragEnter(const SourceDetails& d){itemDragMove(d);}
void SlotComponent::itemDragMove(const SourceDetails& d){
    const bool copy=juce::ModifierKeys::getCurrentModifiers().isAltDown();bool next=acceptsDrop(d,copy);const auto text=d.description.toString();
    int module=0;auto action=DropAction::none;
    if(next){if(text.startsWith("mod:")){module=text.substring(4).getIntValue();action=libraryDropAction(d.localPosition);next=action!=DropAction::none;}
        else if(auto* source=dynamic_cast<SlotComponent*>(d.sourceComponent.get())){module=proc.slotType(source->index);const int edge=std::max(12,getWidth()/12);const bool before=d.localPosition.x<edge,after=d.localPosition.x>=getWidth()-edge;
            action=!copy&&(before||after)?(before?DropAction::insertBefore:DropAction::insertAfter):copy?DropAction::copy:proc.slotType(index)==Empty?DropAction::move:DropAction::swap;}}
    if(dragOver!=next||draggedModule!=module||dropAction!=action){dragOver=next;draggedModule=module;dropAction=action;repaint();if(auto* parent=getParentComponent())parent->repaint(getBounds().expanded(9,0));}
}
void SlotComponent::itemDragExit(const SourceDetails&){clearDragFeedback();}
void SlotComponent::itemDropped(const SourceDetails& d) {
    const bool copy=juce::ModifierKeys::getCurrentModifiers().isAltDown(),allowed=acceptsDrop(d,copy);itemDragExit(d);if(!allowed)return;
    const auto text=d.description.toString();
    if(text.startsWith("mod:")){
        const int t=text.substring(4).getIntValue();const auto action=libraryDropAction(d.localPosition);
        if(action==DropAction::none)return;
        const int target=index+(action==DropAction::insertAfter?1:0);
        const bool ok=action==DropAction::replace?proc.replaceModule(t,index):proc.addModule(t,target);
        if(ok){if(onSelected)onSelected(target);if(onNotice)onNotice(juce::String(displayName(t))+(action==DropAction::replace?" replaced crypt ":" added to crypt ")+slotLetter(target));}
    }
    else if(auto* source=dynamic_cast<SlotComponent*>(d.sourceComponent.get())){const int from=source->index;const int edge=std::max(12,getWidth()/12);const bool before=d.localPosition.x<edge,after=d.localPosition.x>=getWidth()-edge;int dest=index;
        if(!copy&&(before||after)){const int boundary=index+(after?1:0);dest=boundary-(from<boundary?1:0);if(!proc.reorderCrypt(from,boundary))return;}else proc.moveSlot(from,index,copy);
        if(onSelected)onSelected(dest);if(onNotice)onNotice(juce::String(copy?"Copied":"Moved")+" crypt "+slotLetter(from)+" to "+slotLetter(dest));}
}

RackStrip::RackStrip(SkellierProcessor& p) {
    setOpaque(true);
    for (int i = 0; i < kNumSlots; ++i) {
        slots[(size_t) i] = std::make_unique<SlotComponent>(p, i);
        addAndMakeVisible(*slots[(size_t) i]);
    }
    resized();
}
void RackStrip::paint(Graphics& g) { g.fillAll(Colour(0xff070605)); }

rackgeo::PackedRack RackStrip::geometry() const {
    std::array<bool,kNumSlots> narrow{},fixed{};
    for(int i=0;i<kNumSlots;++i)if(slots[i]){narrow[i]=slots[i]->currentType()==SkellSSL;fixed[i]=slots[i]->currentType()==SkellDemon;}
    int count=std::max(displayedCount,rackgeo::count(libraryMode));
    for(int i=0;i<kNumSlots;++i)if(slots[i]&&slots[i]->currentType()!=Empty)count=std::max(count,i+1);
    return rackgeo::pack(libraryMode,narrow,fixed,count);
}
void RackStrip::resized() {
    const auto geo=geometry();
    for(int i=0;i<kNumSlots;++i)if(slots[i]){
        slots[i]->setVisible(i<geo.used);
        if(i<geo.used)slots[i]->setBounds(geo.x[i],2,geo.w[i],SlotComponent::kHeight);
    }
    if(getWidth()!=geo.total||getHeight()!=SlotComponent::kHeight+4)
        setSize(geo.total,SlotComponent::kHeight+4);
}

void RackStrip::paintOverChildren(Graphics& g){
    const auto geo=geometry();
    for(int i=0;i<geo.used;++i){
        const auto& slot=slots[size_t(i)];if(!slot)continue;
        const int boundary=slot->insertionBoundary();if(boundary<0||boundary>geo.used)continue;
        const float x=boundary==geo.used?float(geo.x[geo.used-1]+geo.w[geo.used-1])+rackgeo::gap*.5f:float(geo.x[boundary])-rackgeo::gap*.5f;
        const auto ink=effectDropColour(slot->dragPreviewType()).interpolatedWith(juce::Colours::white,.55f);
        const auto marker=Rectangle<float>(x-5.f,8.f,10.f,float(getHeight())-16.f);
        g.setColour(ink.withAlpha(.24f));g.fillRoundedRectangle(marker,3.f);
        g.setColour(ink);g.fillRoundedRectangle(marker.withSizeKeepingCentre(3.f,marker.getHeight()-8.f),1.5f);
    }
}

// The rail gaps are drop targets too; no dead four-pixel seam.
bool RackStrip::isInterestedInDragSource(const SourceDetails& d){
    for(auto& slot:slots)if(slot&&slot->isVisible()&&slot->isInterestedInDragSource(d))return true;
    return false;
}
static int cryptDropIndex(const rackgeo::PackedRack& geo,int x){
    for(int i=0;i<geo.used-1;++i)if(x<geo.x[i]+geo.w[i]+rackgeo::gap/2)return i;
    return geo.used-1;
}
void RackStrip::itemDragMove(const SourceDetails& d){
    const auto geo=geometry();const int i=cryptDropIndex(geo,d.localPosition.x);
    for(int j=0;j<geo.used;++j)if(j!=i)slots[j]->clearDragFeedback();
    auto point=d.localPosition-slots[i]->getPosition();
    point.x=std::clamp(point.x,0,slots[i]->getWidth()-1);
    slots[i]->itemDragMove(SourceDetails(d.description,d.sourceComponent.get(),point));
}
void RackStrip::itemDragExit(const SourceDetails&){for(auto& slot:slots)slot->clearDragFeedback();}
void RackStrip::itemDropped(const SourceDetails& d){
    const auto geo=geometry();const int i=cryptDropIndex(geo,d.localPosition.x);
    auto point=d.localPosition-slots[i]->getPosition();
    point.x=std::clamp(point.x,0,slots[i]->getWidth()-1);
    itemDragExit(d);slots[i]->itemDropped(SourceDetails(d.description,d.sourceComponent.get(),point));
}

// =================================================================== library
ModuleTile::ModuleTile(int t, std::function<void(int)> sel, std::function<void(int)> add)
    : type(t), onSelect(std::move(sel)), onAdd(std::move(add)) {
    setViewportIgnoreDragFlag(true);setMouseCursor(juce::MouseCursor::DraggingHandCursor);setWantsKeyboardFocus(true);
    setTitle(juce::String(displayName(type))+" - drag to add, replace or insert");
}

void ModuleTile::paint(Graphics& g) {
    const auto& mi=info(type);
    auto r=getLocalBounds().toFloat().reduced(.5f);
    const bool active=selected,hover=isMouseOver();
    g.setGradientFill(juce::ColourGradient::vertical(Colour(active?0xff51412c:hover?0xff302b25:0xff201e1a),r.getY(),Colour(active?0xff251c13:0xff1c1a17),r.getBottom()));g.fillRect(r);
    // Continuous recessed list, with a fine separator rather than a thick box around each row.
    g.setColour(Colour(0xff918574).withAlpha(.19f));g.drawHorizontalLine(int(r.getBottom())-1,r.getX()+6,r.getRight()-6);
    if(active||hasKeyboardFocus(false)){g.setColour(pal::amber.withAlpha(active?1.f:.7f));g.fillRoundedRectangle(r.withWidth(2.f).reduced(0,3),1.f);}
    auto sw=r.reduced(6.f,8.f).removeFromLeft(38).withSizeKeepingCentre(38.f,32.f);
    g.setColour(juce::Colours::black.withAlpha(.55f));g.fillRoundedRectangle(sw.expanded(1.2f).translated(0,1),4);
    // Cache icon at fixed logical dimensions (not the whole tile or its hover state).
    g.setOpacity(1.f);g.drawImage(paintEffectMiniCached(type),sw);
    auto text=r.reduced(6.f,7.f).withTrimmedLeft(48);
    g.setColour(pal::ink);g.setFont(font(14.5f,true).withExtraKerningFactor(.012f));
    g.drawFittedText(juce::String(displayName(type)),text.removeFromTop(21).toNearestInt(),juce::Justification::centredLeft,1);
    g.setColour(Colour(0xfff0e4d2));g.setFont(font(11.5f));
    g.drawFittedText(mi.sub,text.toNearestInt(),juce::Justification::centredLeft,1);
}

juce::Image ModuleTile::dragPreview(){
    return paintEffectDragBadge(type, "Drop center / edge to replace / insert");
}
void ModuleTile::mouseDrag(const juce::MouseEvent& e) {
    if(e.mods.isPopupMenu()||!e.mods.isLeftButtonDown()||e.getDistanceFromDragStart()<5)return;
    if(auto* c=juce::DragAndDropContainer::findParentDragContainerFor(this))if(!c->isDragAndDropActive()){
        auto preview=dragPreview();const auto offset=juce::Point<int>(-20,-preview.getHeight()/2);
        c->startDragging("mod:"+juce::String(type),this,juce::ScaledImage(preview),false,&offset,&e.source);
    }
}

LibraryPanel::LibraryPanel(SkellierProcessor& p) : proc(p) {
    static const char* names[5] = {"ALL", "DYN", "EQ", "FX", "UTIL"};
    for (int i = 0; i < 5; ++i) {
        cats[i].setButtonText(names[i]);
        cats[i].setComponentID("library.category."+juce::String(i));
        cats[i].setTooltip(i==0?"Show all categories":"Click to filter; Ctrl or Cmd-click to combine categories");
        cats[i].getProperties().set("plain", true);
        cats[i].onClick = [this, i] { selectCategory(i,juce::ModifierKeys::getCurrentModifiers().isCommandDown()||juce::ModifierKeys::getCurrentModifiers().isCtrlDown()); };
        addAndMakeVisible(cats[i]);
    }
    cats[0].setToggleState(true, juce::dontSendNotification);
    search.setTextToShowWhenEmpty("Search modules...", pal::inkDim);
    search.setFont(font(13.f));search.setIndents(29,6);search.getProperties().set("skellSearch",true);
    search.onTextChange = [this] { refresh(true); };
    addAndMakeVisible(search);
    tileViewport.setViewedComponent(&tileContent, false);
    tileViewport.setScrollBarsShown(true, false);
    tileViewport.setScrollBarThickness(6);
    addAndMakeVisible(tileViewport);
    std::vector<int> order{NoiseGateUnified,LevelUnified,DynamicEQ,Multiband,Resonance,ProgramOpto,DeEsserUnified,AirUnified,Doubler,Exciter};
    for(int t=Eq;t<kNumRackTypes;++t)if(std::find(order.begin(),order.end(),t)==order.end())order.push_back(t);
    for(int t:order) {
        if(!catalogVisible(t))continue;
        auto* tile = new ModuleTile(t,[this](int type){select(type);},[this](int type){
            int target=-1;for(int s=0;s<kNumSlots;++s)if(proc.slotType(s)==Empty){target=s;break;}
            if(target<0||!proc.addModule(type,target)){if(onNotice)onNotice("Rack full / remove an effect to make space");return;}
            if(onAdded)onAdded(target);if(onNotice)onNotice(juce::String(displayName(type))+" added to crypt "+slotLetter(target));
        });
        tiles.add(tile);
        tileContent.addAndMakeVisible(tile);
    }
    infoLabel.setFont(font(11.f));
    infoLabel.setColour(juce::Label::textColourId, pal::inkDim);
    infoLabel.setJustificationType(juce::Justification::topLeft);
    infoLabel.setMinimumHorizontalScale(1.0f);
    infoLabel.setText(juce::String(skl::activeCatalogCount())+" Skell effects. Drag to add, replace or insert between crypts.",juce::dontSendNotification);
    addAndMakeVisible(infoLabel);
    emptyResults.setComponentID("library.emptyResults");emptyResults.setText("NO MATCHING EFFECTS\nTry another search or category",juce::dontSendNotification);
    emptyResults.setFont(font(12.f));emptyResults.setColour(juce::Label::textColourId,Colour(0xffbfb3a0));emptyResults.setJustificationType(juce::Justification::centred);
    emptyResults.setInterceptsMouseClicks(false,false);tileContent.addChildComponent(emptyResults);
    refresh();
}

void LibraryPanel::select(int type) {
    selectedType = type;
    for (auto* t : tiles) { const bool selected=t->type==type;if(t->selected!=selected){t->selected=selected;t->repaint();} }
    const auto& mi = info(type);
    const juce::String hint = (type == Eq || type == Air)
        ? "\n\nChoose a rack-wide metal finish in Edit > Theme. All knobs remain active."
        : "\n\nDouble-click or drag into a slot.";
    infoLabel.setTooltip(juce::String(mi.desc)+hint);
    infoLabel.setText(juce::String(displayName(type))+"\n"+mi.sub+"\nDrag to add, replace or insert.",juce::dontSendNotification);
}

void LibraryPanel::selectCategory(int button,bool extend){
    if(button<0||button>4)return;
    const unsigned bit=button==0?0u:1u<<unsigned(button-1);
    categoryMask=button==0?0u:extend?(categoryMask^bit):bit;
    for(int i=0;i<5;++i)cats[i].setToggleState(i==0?categoryMask==0:(categoryMask&(1u<<unsigned(i-1)))!=0,juce::dontSendNotification);
    refresh(true);
}
void LibraryPanel::refresh(bool restart) {
    const auto q = search.getText().trim().toLowerCase();
    juce::StringArray terms;terms.addTokens(q," \t,", "\"");terms.removeEmptyStrings();
    int n = 0;bool selectionVisible=false;
    const int w=juce::jmax(80,tileViewport.getWidth()-6);
    for (auto* t : tiles) {
        const auto& mi = info(t->type);
        const auto haystack=(juce::String(displayName(t->type))+" "+mi.sub).toLowerCase();
        bool matches=terms.isEmpty();for(const auto& term:terms)if(term.isNotEmpty())matches|=haystack.contains(term.unquoted());
        const bool show=(categoryMask==0||(mi.cat>CatNone&&(categoryMask&(1u<<unsigned(int(mi.cat)-1)))!=0))&&matches;
        t->setVisible(show);
        if(show){t->setBounds(0,n*rowHeight,w,rowHeight-1);++n;selectionVisible|=t->type==selectedType;}
    }
    if(!selectionVisible){selectedType=0;for(auto* t:tiles)if(t->selected){t->selected=false;t->repaint();}}
    tileContent.setSize(w,std::max(n*rowHeight,tileViewport.getHeight()));
    emptyResults.setBounds(5,8,w-10,82);emptyResults.setVisible(n==0);
    if(restart)tileViewport.setViewPosition(0,0);
    if(selectedType==0){infoLabel.setTooltip({});const auto count=juce::String(n)+" / "+juce::String(skl::activeCatalogCount())+" effects";infoLabel.setText(count+(n==0?"\nClear search or change category.":"\nDrag or double-click to add."),juce::dontSendNotification);}
}

void LibraryPanel::resized() {
    hardwareCache={};
    const int w=getWidth();search.setBounds(23,53,w-46,34);
    const int bw=(w-46-12)/5;
    for(int k=0;k<5;++k)cats[k].setBounds(23+k*(bw+3),100,bw,29);
    const int listHeight=juce::jmax(rowHeight,((getHeight()-listTop-52)/rowHeight)*rowHeight);
    tileViewport.setBounds(18,listTop,w-36,listHeight);
    infoLabel.setBounds(22,listTop+listHeight+8,w-44,juce::jmax(0,getHeight()-listTop-listHeight-22));
    refresh();
}

void LibraryPanel::paint(Graphics& g) {
    if(getWidth()<=0||getHeight()<=0)return;
    static std::map<std::pair<int,int>,juce::Image> sharedLibraryHw;
    const auto key=std::make_pair(getWidth()*2,getHeight()*2);
    auto it=sharedLibraryHw.find(key);
    if(it!=sharedLibraryHw.end()&&it->second.isValid()){
        hardwareCache=it->second;
    }else{
        if(sharedLibraryHw.size()>=4)sharedLibraryHw.clear();
        hardwareCache=juce::Image(juce::Image::ARGB,key.first,key.second,true,juce::SoftwareImageType());
        Graphics cached(hardwareCache);cached.addTransform(juce::AffineTransform::scale(2.f));paintHardware(cached);
        sharedLibraryHw[key]=hardwareCache;
    }
    g.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality);g.setOpacity(1.f);g.drawImage(hardwareCache,getLocalBounds().toFloat());
}
void LibraryPanel::paintHardware(Graphics& g) {
    auto r=getLocalBounds().toFloat().reduced(.5f);
    paintHardwarePlate(g,r,Colour(0xff343029),true,8.f,4.5f);
    g.setColour(pal::ink);g.setFont(font(14.5f,false).withExtraKerningFactor(.13f));
    g.drawText("MODULE LIBRARY",r.withY(15).withHeight(30),juce::Justification::centred,false);
    auto list=r.reduced(16).withY(float(listTop-2)).withHeight(float(tileViewport.getHeight()+4));
    paintRecessedWindow(g,list,8.f);
    for(int k=0;k<4;++k)paintScrew(g,k%2?r.getRight()-12:r.getX()+12,k<2?r.getY()+12:r.getBottom()-12,6.f,k*.5f);
}

PathStrip::PathStrip(SkellierProcessor& p):proc(p){
    for(auto* b:{&previous,&next})addAndMakeVisible(*b);
    previous.setTooltip("Previous rack page");next.setTooltip("Next rack page");
    previous.onClick=[this]{if(onPage)onPage(-1);};
    next.onClick=[this]{if(onPage)onPage(1);};
}
void PathStrip::resized(){
    previous.setBounds(20,31,26,23);next.setBounds(145,31,26,23);
    updateHitRects();
}
void PathStrip::setVisibleRange(int first,int last){
    const auto text=slotLetter(first)+" - "+slotLetter(last);
    if(text!=rangeText){rangeText=text;repaint(18,30,155,25);}
    previous.setEnabled(first>0);next.setEnabled(last<kNumSlots-1);
}
void PathStrip::updateHitRects(){
    hitRects.fill(juce::Rectangle<int>());
    int count=0;for(int i=0;i<kNumSlots;++i)if(proc.slotType(i)!=Empty)++count;
    const auto geo=rackgeo::signalPath(getWidth(),count);
    const int arrow=geo.arrow,cell=geo.cell;int x=geo.x+geo.port+arrow;
    for(int i=0;i<kNumSlots;++i)if(proc.slotType(i)!=Empty){
        hitRects[static_cast<size_t>(i)]={x,getHeight()/2-16,cell,32};x+=cell+arrow;
    }
}
int PathStrip::slotAt(juce::Point<int> point) const{
    for(int i=0;i<kNumSlots;++i)if(hitRects[static_cast<size_t>(i)].contains(point))return i;
    return -1;
}
void PathStrip::mouseDown(const juce::MouseEvent& e){
    updateHitRects();const int slot=slotAt(e.getPosition());
    if(slot>=0&&onNavigate)onNavigate(slot);
}
void PathStrip::paint(Graphics& g) {
    updateHitRects();
    const int h=getHeight();g.setColour(pal::ink);g.setFont(font(15.5f,false).withExtraKerningFactor(.12f));
    g.drawText("SIGNAL PATH",36,5,157,25,juce::Justification::centredLeft,false);
    g.setColour(pal::inkDim);g.setFont(font(12,true));g.drawText(rangeText,48,31,94,23,juce::Justification::centred,false);
    g.setColour(Colour(0xff8b7d66).withAlpha(.65f));g.drawVerticalLine(199,8,h-8);
    const bool bypass=proc.apvts.getRawParameterValue("bypass")->load()>.5f;
    int count=0;for(int s=0;s<kNumSlots;++s)if(proc.slotType(s)!=Empty)++count;
    const auto geo=rackgeo::signalPath(getWidth(),count);
    const int port=geo.port,arrowWidth=geo.arrow,cell=geo.cell;int x=geo.x;
    auto key=[&](const juce::String& text,int width,bool lit,bool model,bool focused=false){
        auto r=Rectangle<float>(float(x),float(h)*.5f-16.f,float(width),32.f);
        g.setColour(juce::Colours::black.withAlpha(.76f));g.fillRoundedRectangle(r.translated(0,2),6);
        paintRaisedKey(g,r,Colour(focused?0xff49392a:lit?0xff292622:0xff211e1b),focused,false);
        if(focused){for(int halo=5;halo>=1;--halo){g.setColour(Colour(0xffeeb66e).withAlpha(.028f*float(6-halo)));g.drawRoundedRectangle(r.expanded(float(halo)),7.f,float(halo));}}
        g.setColour(focused?Colour(0xffffdfaa):lit?Colour(0xff96836a):Colour(0xff575043));g.drawRoundedRectangle(r.reduced(.7f),5,focused?1.55f:.7f);
        if(model&&lit&&!focused&&count<=8){g.setColour(Colour(0xffa58c66));g.fillEllipse(r.getX()+6,r.getCentreY()-1.3f,2.6f,2.6f);}
        g.setColour(lit?pal::ink:pal::inkDim);g.setFont(font(count>6?11.5f:16.5f,false).withExtraKerningFactor(.025f));
        if(model&&count>8){
            g.setFont(font(9.f,false));auto top=r.withHeight(13.f).translated(0,2.f);
            g.drawFittedText(text.upToFirstOccurrenceOf("\n",false,false),top.toNearestInt(),juce::Justification::centred,1);
            g.setFont(font(10.f,true));g.drawFittedText(text.fromFirstOccurrenceOf("\n",false,false),r.withTrimmedTop(14.f).reduced(3.f,1.f).toNearestInt(),juce::Justification::centred,1,.75f);
        }else g.drawFittedText(text,r.reduced(model?9.f:3.f,1.f).toNearestInt(),juce::Justification::centred,1);
        x+=width;
    };
    auto arrow=[&]{g.setColour(pal::inkDim);juce::Path p;const float cy=h*.5f,cx=x+arrowWidth*.5f;
        p.startNewSubPath(cx-2.5f,cy-4);p.lineTo(cx+1.5f,cy);p.lineTo(cx-2.5f,cy+4);g.strokePath(p,juce::PathStrokeType(1.2f));x+=arrowWidth;};
    key("IN",port,true,false);
    for(int s=0;s<kNumSlots;++s){const int t=proc.slotType(s);if(t==Empty)continue;arrow();
        auto label=juce::String(displayName(t));
        if(count>8){
            switch(t){
                case NoiseGateUnified:label="GATE";break;
                case Tune:label="TUNE";break;
                case Eq:label="EQ";break;
                case FastComp:label="76";break;
                case ProgramOpto:label="OPTO";break;
                case DeEsserUnified:label="ESS";break;
                case FlangNative:label="FLANG";break;
                case Skellay:label="SKELLAY";break;
                case EchoUnified:label="ECHO";break;
                case RoomUnified:label="VERB";break;
                case Doubler:label="DBL";break;
                case StereoUnified:label="STEREO";break;
                case LookaheadLimit:case Limiter:label="LIMIT";break;
                default:label=label.fromFirstOccurrenceOf("Skell ",false,false).toUpperCase().substring(0,6);break;
            }
            label=juce::String(s+1)+"\n"+label;
        }
        key(label,cell,!bypass&&proc.slotOn(s)&&proc.soloAllows(s),true,s==focusedSlot);}
    arrow();key("OUT",port,true,false);
}

// =================================================================== RackUI
static juce::String fmtDb(double v) { return juce::String(v > 0.05 ? "+" : "") + juce::String(v, 1) + " dB"; }

RackUI::RackUI(SkellierProcessor& p)
    : proc(p),
      shownTheme(p.rackTheme()),
      inKnob("Input", *p.apvts.getParameter("in"), fmtDb, Colour(0xffc9cbce), Colour(0xff17181a), 0.0, 0.0, true),
      outKnob("Output", *p.apvts.getParameter("out"), fmtDb, Colour(0xffc9cbce), Colour(0xff17181a), 0.0, 0.0, true),
      library(p), strip(p) {
    setSize(kW, kH);
    for (auto* b : {&prevPreset, &nextPreset, &snapA, &snapB, &snapCopy, &undoBtn, &redoBtn, &clearBtn, &bypassBtn}) addAndMakeVisible(*b);
    // Keep factory IDs stable while showing the empty default first.
    presetBox.getProperties().set("rackPresetMenu",true);
    if (!proc.presetIndex.hasSnapshot()) proc.refreshPresetIndex();
    rebuildRackPresetMenu(false);
    presetBox.setTextWhenNothingSelected("Custom Rack");
    presetBox.setSelectedId(proc.matchingFactoryPreset()+1,juce::dontSendNotification);
    presetBox.beforeShow=[this]{rebuildRackPresetMenu();};
    presetBox.onChange = [this] {
        const int id=presetBox.getSelectedId();if(id==saveNamedPresetId){refreshPresetDisplay(true);saveNamedRackPreset();return;}
        if(id==1001||id==1002){refreshPresetDisplay(true);chooseRackPresetFile(id==1001);return;}
        if(id>=userPresetFirst){
            const auto j=size_t(id-userPresetFirst);if(j>=savedRackPresets.size())return;
            const auto file=savedRackPresets[j];
            if(proc.loadRackPreset(file)){activeRackPreset=file;activeRackIdentity=proc.rackPresetIdentity();viewport.setViewPosition(0,0);refreshRackNavigation();say("Rack preset: "+file.getFileNameWithoutExtension());}
            else {say("Invalid rack preset or file error");refreshPresetDisplay();}
            return;
        }
        const int selected=id-1;if(selected<0||selected>=SkellierProcessor::numFactory())return;
        activeRackPreset=juce::File{};activeRackIdentity.reset();proc.applyFactory(selected);viewport.setViewPosition(0,0);refreshRackNavigation();
        say("Rack preset: " + SkellierProcessor::factoryName(selected));
    };
    addAndMakeVisible(presetBox);
    auto stepPreset = [this](int d) {
        refreshPresetDisplay();
        // Preserve display order; include user entries but never open a file dialog
        // when using the previous/next arrows.
        std::vector<int> ids;for(int i=0;i<presetBox.getNumItems();++i){const int id=presetBox.getItemId(i);if(id!=1001&&id!=1002&&id!=saveNamedPresetId)ids.push_back(id);}
        const int n=int(ids.size());if(n==0)return;
        auto it=std::find(ids.begin(),ids.end(),presetBox.getSelectedId());
        const int next=it==ids.end()?(d>0?0:n-1):(int(it-ids.begin())+d+n)%n;
        presetBox.setSelectedId(ids[size_t(next)],juce::sendNotificationSync);
    };
    prevPreset.onClick = [stepPreset] { stepPreset(-1); };
    nextPreset.onClick = [stepPreset] { stepPreset(1); };
    for (auto* b : {&snapA, &snapB}) { b->setClickingTogglesState(true); b->setRadioGroupId(41); b->getProperties().set("plain", true); }
    snapA.setToggleState(true, juce::dontSendNotification);
    snapA.onClick = [this] { proc.switchSnapshot(0); say("Snapshot A"); };
    snapB.onClick = [this] { proc.switchSnapshot(1); say("Snapshot B"); };
    snapCopy.onClick = [this] { proc.copySnapshotToOther(); say(proc.currentSnapshot() == 0 ? "Copied A to B" : "Copied B to A"); };
    undoBtn.setButtonText("UNDO");undoBtn.setTooltip("Undo rack change");
    undoBtn.onClick = [this] { proc.undo(); handleAsyncUpdate(); say("Undo"); };
    redoBtn.onClick = [this] { proc.redo(); handleAsyncUpdate(); say("Redo"); };
    clearBtn.setTooltip("Clear all modules (Undo restores the rack)");
    clearBtn.onClick = [this] { proc.clearRack(); say("Rack cleared. Undo brings it back."); };
    bypassBtn.setClickingTogglesState(true);
    bypassAtt = std::make_unique<juce::ButtonParameterAttachment>(*proc.apvts.getParameter("bypass"), bypassBtn);
    {
        auto hookGlobalKnob = [this](KnobCell& cell) {
            auto snap = std::make_shared<juce::String>();
            auto startVal = std::make_shared<double>(0.0);
            auto wheelTime = std::make_shared<double>(0.0);
            auto* sl = &cell.slider;
            sl->onDragStart = [this, sl, snap, startVal] { *snap = proc.captureRackForUndo(); *startVal = sl->getValue(); };
            sl->onDragEnd = [this, sl, snap, startVal] {
                if (snap->isNotEmpty() && std::abs(sl->getValue() - *startVal) > 1e-6) proc.commitUndoSnapshot(*snap);
                snap->clear();
            };
            sl->onBeforeDiscreteEdit = [this, wheelTime](bool coalesce) {
                const double now = juce::Time::getMillisecondCounterHiRes();
                if (coalesce && *wheelTime > 0.0 && (now - *wheelTime) < 450.0) { *wheelTime = now; return; }
                *wheelTime = coalesce ? now : 0.0;
                proc.commitUndoSnapshot(proc.captureRackForUndo());
            };
        };
        hookGlobalKnob(inKnob);
        hookGlobalKnob(outKnob);
        struct BypassUndo final : juce::MouseListener {
            SkellierProcessor& p;
            juce::Component::SafePointer<juce::Component> target;
            juce::String snap;
            float before = 0.f;
            BypassUndo(SkellierProcessor& procIn, juce::Component& t) : p(procIn), target(&t) { t.addMouseListener(this, false); }
            ~BypassUndo() override { if (target != nullptr) target->removeMouseListener(this); }
            void mouseDown(const juce::MouseEvent& e) override {
                if (!e.mods.isLeftButtonDown()) return;
                snap = p.captureRackForUndo();
                before = p.apvts.getRawParameterValue("bypass")->load(std::memory_order_relaxed);
            }
            void mouseUp(const juce::MouseEvent&) override {
                if (snap.isEmpty()) return;
                const float after = p.apvts.getRawParameterValue("bypass")->load(std::memory_order_relaxed);
                if (std::abs(after - before) > 1e-4f) p.commitUndoSnapshot(snap);
                snap.clear();
            }
        };
        bypassUndoListener = std::make_unique<BypassUndo>(proc, bypassBtn);
    }
    scaleBtn.setComponentID("rack.size");scaleBtn.setTooltip("Choose editor size");
    scaleBtn.onClick=[this]{
        juce::PopupMenu menu;menu.setLookAndFeel(&getLookAndFeel());
        const int percentages[]={63,70,80,90,100,125,150};
        for(int percent:percentages)menu.addItem(percent,juce::String(percent)+"%",true,std::abs(currentScale-percent*.01f)<.001f);
        juce::Component::SafePointer<RackUI> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&scaleBtn).withParentComponent(this),[safe](int result){
            if(safe!=nullptr&&result>0&&safe->onScale)safe->onScale(result*.01f);
        });
    };
    addChildComponent(soloClearBtn);
    soloClearBtn.setComponentID("rack.solo.clear");
    soloClearBtn.setTooltip("One or more effects are soloed. Click to clear all solos.");
    soloClearBtn.setColour(juce::TextButton::buttonColourId, Colour(0xff4a3717));
    soloClearBtn.setColour(juce::TextButton::textColourOffId, Colour(0xfff0c25a));
    soloClearBtn.onClick = [this] { proc.clearSolo(); syncAllSolo(); say("Cleared all solos"); };
    addAndMakeVisible(scaleBtn);addAndMakeVisible(outputOptions);
    addAndMakeVisible(updateBtn);
    updateBtn.setComponentID("rack.update");
    const juce::URL rackUpdates("https://skellyr.uno/skelliere/updates");
    updateBtn.setTooltip("Open Skelliere Rack updates on " + rackUpdates.getDomain());
    updateBtn.onClick = [this, rackUpdates] {
        if (!skellcore::openReleasePage(rackUpdates))
            say("Could not open the release page");
    };
    addChildComponent(themeBtn);themeBtn.setComponentID("rack.theme");themeBtn.setTooltip("Choose a finish for the entire rack");
    themeBtn.onClick=[this]{
        juce::PopupMenu menu;menu.setLookAndFeel(&getLookAndFeel());
        const char* names[]={"Graphite","Signature","Silver","Midnight"};
        for(int i=0;i<4;++i)menu.addItem(i+1,names[i],true,proc.rackTheme()==i);
        juce::Component::SafePointer<RackUI> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&themeBtn).withParentComponent(this),[safe](int result){
            if(safe==nullptr||result<1||result>4)return;
            safe->proc.setRackTheme(result-1);safe->refreshLiveState();safe->say("Rack theme updated / Undo restores finish");
        });
    };
    lcd.setText("SKELL AUDIO    /    THE NOBLE ART OF SOUND");
    addAndMakeVisible(lcd); addAndMakeVisible(meters); addAndMakeVisible(inKnob); addAndMakeVisible(outKnob);
    meters.setTooltip("Input/output peak meter. Red indicates a peak at or above 0 dBFS.");
    outputOptions.setComponentID("rack.output.options");outputOptions.setTooltip("Input calibration and output headroom");
    outputOptions.onClick=[this]{
        juce::PopupMenu menu;menu.setLookAndFeel(&getLookAndFeel());
        menu.addSectionHeader("RECORDING LEVELS");
        menu.addItem(2,"Auto level calibration",true,proc.apvts.getRawParameterValue("recording_calibration")->load()>.5f);
        menu.addItem(1,"Sample peak guard (-1 dBFS)",true,proc.apvts.getRawParameterValue("output_guard")->load()>.5f);
        const auto learned=proc.inputLearnResult();
        menu.addSeparator();
        menu.addItem(3,learned.tenths==skl::RecordingLevelLearn::inactive?"Learn vocal input":"Restart input measurement");
        if(learned.tenths!=skl::RecordingLevelLearn::inactive){
            if(learned.tenths>=0)menu.addItem(4,"Set Input to +"+juce::String(learned.tenths*.1f,1)+" dB (stop first)");
            else menu.addItem(4,learned.tenths==skl::RecordingLevelLearn::invalid?"Invalid / too long - restart":"Measuring - play entire vocal",false,false);
            menu.addItem(5,"Cancel measurement");
        }
        juce::Component::SafePointer<RackUI> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&outputOptions).withParentComponent(this).withMinimumWidth(285),[safe,learned](int choice){
            if(safe==nullptr)return;
            if(choice==3){safe->proc.beginInputLearn();safe->say("Play isolated vocal, stop, reopen Levels");return;}
            if(choice==5){safe->proc.cancelInputLearn();safe->say("Input measurement cancelled");return;}
            if(choice==4){
                if(safe->proc.applyInputLearn(learned))safe->say("Fixed Input +"+juce::String(learned.tenths*.1f,1)+" dB / Auto OFF");
                else safe->say("Measurement changed - reopen Levels");
                return;
            }
            if(choice!=1&&choice!=2)return;
            safe->proc.commitUndoSnapshot(safe->proc.captureRackForUndo());
            auto* parameter=safe->proc.apvts.getParameter(choice==2?"recording_calibration":"output_guard");
            parameter->beginChangeGesture();parameter->setValueNotifyingHost(parameter->getValue()>.5f?0.f:1.f);parameter->endChangeGesture();
            if(choice==2)safe->say(parameter->getValue()>.5f?"Auto level calibration ON":"Auto level calibration OFF");
            else safe->say(parameter->getValue()>.5f?"Output peak guard ON (-1 dBFS)":"Output peak guard OFF");
        });
    };
    stripsLabel.setText("DREAM STRIPS", juce::dontSendNotification);
    stripsLabel.setFont(font(12.0f, true));
    stripsLabel.setColour(juce::Label::textColourId, pal::inkDim);
    addChildComponent(stripDrawer);
    addAndMakeVisible(stripsToggle);addAndMakeVisible(editToggle);
    editToggle.setClickingTogglesState(true);editToggle.getProperties().set("plain",true);
    editToggle.setTooltip("Show snapshots, finishes, sizing, levels and updates");
    editToggle.onClick=[this]{setEditMode(editToggle.getToggleState());};
    stripsToggle.setComponentID("rack.strips.toggle");stripsToggle.setClickingTogglesState(true);stripsToggle.getProperties().set("plain",true);
    stripsToggle.onClick=[this]{stripDrawer.setVisible(stripsToggle.getToggleState());if(stripDrawer.isVisible()){rebuildStripButtons();stripDrawer.toFront(false);}};
    stripDrawer.addAndMakeVisible(stripsLabel);
    defaultStrip.onClick = [this] { proc.applyFactory(3);presetBox.setSelectedId(4,juce::dontSendNotification);viewport.setViewPosition(0,0);refreshRackNavigation();closeStripDrawer();say("Empty rack. Undo restores previous rack."); };
    stripDrawer.addAndMakeVisible(defaultStrip);
    stripDrawer.addChildComponent(moreStrips);moreStrips.setComponentID("rack.strips.more");moreStrips.setTooltip("Browse all saved Dream Strips");moreStrips.onClick=[this]{showMoreStrips();};
    stripName.setComponentID("rack.strips.name");stripName.setTextToShowWhenEmpty("Name this rack", pal::inkDim);
    stripName.setFont(font(13.0f));
    stripDrawer.addAndMakeVisible(stripName);
    saveStripBtn.setComponentID("rack.strips.save");saveStripBtn.onClick = [this] {
        const auto name=juce::File::createLegalFileName(stripName.getText().trim());
        if(name.isEmpty()){say("Type a valid name for the strip first.");return;}
        if(!proc.listStrips().contains(name,true)){saveNamedStrip(name);return;}
        juce::PopupMenu menu;menu.setLookAndFeel(&getLookAndFeel());menu.addSectionHeader("A STRIP WITH THIS NAME EXISTS");menu.addItem(1,"Replace: "+name);menu.addItem(2,"Keep existing strip");
        juce::Component::SafePointer<RackUI> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withParentComponent(this).withTargetComponent(&saveStripBtn).withMinimumWidth(240),[safe,name](int choice){if(safe!=nullptr&&choice==1)safe->saveNamedStrip(name);});
    };
    stripDrawer.addAndMakeVisible(saveStripBtn);
    // Defer strip folder scan until the user opens the strip drawer.
    setOpaque(true);
    addAndMakeVisible(library);
    library.onAdded=[this](int slot){handleUpdateNowIfNeeded();revealSlot(slot);};
    library.onNotice=[this](const juce::String& notice){say(notice);};
    libraryToggle.setComponentID("rack.library.toggle");
    libraryToggle.setWantsKeyboardFocus(true);
    libraryToggle.setTooltip("Hide the module library to see five full rack slots");
    libraryToggle.onClick=[this]{setLibraryVisible(!libraryVisible);};
    addAndMakeVisible(libraryToggle);
    viewport.setOpaque(true);
    viewport.setViewedComponent(&strip, false);
    viewport.setScrollBarsShown(false,false,false,false);
    viewport.setScrollBarThickness(8);
    addAndMakeVisible(viewport);
    addAndMakeVisible(addCrypt);addCrypt.setComponentID("rack.add.crypt");addCrypt.setTooltip("Expose another empty crypt");
    addCrypt.onClick=[this]{const auto geo=strip.geometry();if(geo.used>=kNumSlots){say("All 21 crypts exposed");return;}const int next=selectedSlot>=0&&selectedSlot<geo.used?selectedSlot+1:geo.used;
        proc.displayedCrypts.store(geo.used,std::memory_order_relaxed);
        if(!proc.insertEmptyCrypt(next)){say("No room to insert Crypt");return;}
        strip.displayedCount=geo.used+1;proc.displayedCrypts.store(strip.displayedCount,std::memory_order_relaxed);handleUpdateNowIfNeeded();selectCrypt(next);say("Crypt "+juce::String(next+1)+" ready");};
    addAndMakeVisible(removeCrypt);removeCrypt.setComponentID("rack.remove.crypt");
    removeCrypt.onClick=[this]{const auto geo=strip.geometry();removeCryptAt(selectedSlot>=0&&selectedSlot<geo.used?selectedSlot:geo.used-1);};
    rackScroll.onRelease=[this]{snapRackScroll();};
    rackScroll.setComponentID("rack.horizontal.scroll");rackScroll.setAutoHide(false);
    rackScroll.setSingleStepSize(24.0);rackScroll.addListener(this);addAndMakeVisible(rackScroll);
    for(auto* b:{&rackPrev,&rackNext}){addAndMakeVisible(*b);b->getProperties().set("quiet",true);}
    rackPrev.setComponentID("rack.page.prev");rackNext.setComponentID("rack.page.next");
    rackPrev.setTooltip("Previous rack page");rackNext.setTooltip("Next rack page");
    rackPrev.onClick=[this]{pageRack(-1);};rackNext.onClick=[this]{pageRack(1);};
    rackPosition.setComponentID("rack.position");rackPosition.setFont(font(12.f,true));rackPosition.setJustificationType(juce::Justification::centred);rackPosition.setColour(juce::Label::textColourId,pal::ink);
    rackPosition.setTooltip("Fully visible crypts / exposed crypts");addAndMakeVisible(rackPosition);
    viewport.onViewChanged=[this]{refreshRackNavigation();};
    for(auto& slot:strip.slots){slot->onSelected=[this](int i){handleUpdateNowIfNeeded();selectCrypt(i);};slot->onRemoveCrypt=[this](int i){removeCryptAt(i);};slot->onNotice=[this](const juce::String& message){say(message);};}
    stripDrawer.toFront(false);
    for (int s = 0; s < kNumSlots; ++s) { proc.apvts.addParameterListener(SkellierProcessor::typeId(s), this); proc.apvts.addParameterListener(SkellierProcessor::extraId(s), this); proc.apvts.addParameterListener(SkellierProcessor::onId(s), this); }
    proc.apvts.addParameterListener("bypass",this);
    setEditMode(false);startTimerHz(30);
    // Defer opposite-width chassis/panel pre-warming briefly so the plugin
    // window paints immediately on open/reopen with zero startup hitch.
    juce::Component::SafePointer<RackUI> safeSelf(this);
    juce::Timer::callAfterDelay(150, [safeSelf]{
        if(safeSelf==nullptr||safeSelf->getWidth()<=0||safeSelf->getHeight()<=0||!safeSelf->isShowing())return;
        const bool otherLib=!safeSelf->libraryVisible;
        safeSelf->ensureChassisCached(otherLib);
        std::array<bool,kNumSlots> narrow{},fixed{};
        const int used=safeSelf->strip.geometry().used;
        for(int i=0;i<kNumSlots;++i){const int t=safeSelf->proc.slotType(i);narrow[size_t(i)]=t==SkellSSL;fixed[size_t(i)]=t==SkellDemon;}
        const auto otherGeo=rackgeo::pack(otherLib,narrow,fixed,used);
        for(int i=0;i<std::min(used,5);++i)
            safeSelf->strip.slots[size_t(i)]->prewarmPanelWidth(otherGeo.w[size_t(i)]);
    });
}

RackUI::~RackUI() {
    stopTimer();bypassUndoListener.reset();proc.monitorCrypt(-1);viewport.onViewChanged={};rackScroll.onRelease={};rackScroll.removeListener(this);proc.apvts.removeParameterListener("bypass",this);
    cancelPendingUpdate();
    for (int s = 0; s < kNumSlots; ++s) { proc.apvts.removeParameterListener(SkellierProcessor::typeId(s), this); proc.apvts.removeParameterListener(SkellierProcessor::extraId(s), this); proc.apvts.removeParameterListener(SkellierProcessor::onId(s), this); }
}

void RackUI::say(const juce::String& t) { lcd.setNotice(t,juce::Time::getMillisecondCounterHiRes()); }

void RackUI::rebuildStripButtons() {
    stripButtons.clear();
    const auto names = proc.listStrips();
    const int visible=juce::jmin(names.size()>6?5:6,names.size());
    moreStrips.setVisible(names.size()>6);moreStrips.setButtonText("MORE ("+juce::String(juce::jmax(0,names.size()-visible))+")");
    for (int i = 0; i < visible; ++i) {
        auto* b = new StripButton();
        const auto name = names[i];
        b->setButtonText(name);
        b->onClick = [this,name]{if(proc.loadStrip(name)){viewport.setViewPosition(0,0);refreshRackNavigation();closeStripDrawer();say("Dream strip: "+name);}else say("Could not load strip: "+name);};
        b->onDelete = [this, name] {
            proc.deleteStrip(name);const bool removed=!proc.listStrips().contains(name);
            juce::Component::SafePointer<RackUI> safe(this);
            juce::MessageManager::callAsync([safe,removed] { if (safe != nullptr) { safe->rebuildStripButtons(); safe->say(removed?"Deleted strip":"Could not delete strip"); } });
        };
        stripButtons.add(b);
        stripDrawer.addAndMakeVisible(b);
    }
    resized();
}

void RackUI::showMoreStrips(){
    const auto names=proc.listStrips();if(names.isEmpty()){rebuildStripButtons();return;}
    juce::PopupMenu menu,remove;menu.setLookAndFeel(&getLookAndFeel());menu.addSectionHeader("DREAM STRIPS / LOAD");
    for(int i=0;i<names.size();++i){menu.addItem(i+1,names[i]);remove.addItem(names.size()+i+1,names[i]);}
    menu.addSeparator();menu.addSubMenu("Delete saved strip",remove);
    juce::Component::SafePointer<RackUI> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&moreStrips).withParentComponent(this).withMinimumWidth(240).withMaximumNumColumns(1),[safe,names](int choice){
        if(safe==nullptr||choice<=0||choice>2*names.size())return;
        const bool remove=choice>names.size();const auto name=names[(choice-1)%names.size()];
        if(remove){safe->proc.deleteStrip(name);safe->say(safe->proc.listStrips().contains(name)?"Could not delete strip":"Deleted strip: "+name);safe->rebuildStripButtons();}
        else if(safe->proc.loadStrip(name)){safe->viewport.setViewPosition(0,0);safe->refreshRackNavigation();safe->closeStripDrawer();safe->say("Dream strip: "+name);}else safe->say("Could not load strip: "+name);
    });
}
void RackUI::closeStripDrawer(){stripsToggle.setToggleState(false,juce::dontSendNotification);stripDrawer.setVisible(false);}
void RackUI::saveNamedStrip(const juce::String& name){if(proc.saveStrip(name)){stripName.clear();rebuildStripButtons();say("Saved dream strip: "+name);}else say("Could not save strip. Check folder permissions.");}
void RackUI::rebuildRackPresetMenu(bool scan){
    // JUCE marks the combo popup active before dispatching mouse-triggered showPopup.
    if(scan)savedRackPresets=userPresetFiles(proc);
    presetBox.clear(juce::dontSendNotification);
    presetBox.addSectionHeading("LEAD VOCALS");
    for(int i=7;i<14;++i)presetBox.addItem(SkellierProcessor::factoryName(i).replace("Record - ","").replace("Wide Adlibs","Wide Melodic"),i+1);
    presetBox.getRootMenu()->addColumnBreak();
    presetBox.addSectionHeading("ADLIB COMPANIONS");
    for(int i=14;i<21;++i)presetBox.addItem(SkellierProcessor::factoryName(i).replace("Adlib - ",""),i+1);
    presetBox.getRootMenu()->addColumnBreak();
    presetBox.addSectionHeading("RACK MEMORY");
    presetBox.addItem(SkellierProcessor::factoryName(3),4);
    presetBox.addSectionHeading("CLASSIC");
    for(int i:{0,1,4,5})presetBox.addItem(SkellierProcessor::factoryName(i),i+1);
    presetBox.addSectionHeading("MIX BUS");
    for(int i:{2,6})presetBox.addItem(SkellierProcessor::factoryName(i),i+1);
    if(!savedRackPresets.empty()){
        presetBox.addSeparator();presetBox.addSectionHeading("USER PRESETS");
        const auto labels=skellcore::presets::flatPresetLabels(savedRackPresets);
        for(size_t j=0;j<savedRackPresets.size();++j)presetBox.addItem(labels[j],userPresetFirst+int(j));
    }else if(!proc.presetIndex.hasSnapshot())presetBox.getRootMenu()->addSectionHeader("Scanning user presets - reopen menu");
    if(proc.presetIndex.limited())presetBox.getRootMenu()->addSectionHeader("Library limit reached");
    presetBox.addSeparator();
    presetBox.addItem("Save to User presets...",saveNamedPresetId);
    presetBox.addItem("Export rack preset...",1001);
    presetBox.addItem("Import rack preset...",1002);
    refreshPresetDisplay(true);
}
void RackUI::saveNamedRackPreset(){
    if(namedRackDialog||rackPresetChooser)return;
    if(pendingRackWrite||proc.presetWriter.busy()){say("Preset save in progress");return;}
    namedRackDialog=std::make_unique<juce::AlertWindow>("Save rack preset","Duplicate names create a new copy.",juce::MessageBoxIconType::NoIcon,this);
    preparePresetNameDialog(*namedRackDialog,*this,presetBox.getText());
    juce::Component::SafePointer<RackUI> safe(this);
    namedRackDialog->enterModalState(true,juce::ModalCallbackFunction::create([safe](int result){
        if(safe==nullptr||!safe->namedRackDialog)return;
        if(result==1){
            safe->pendingRackSnapshot=safe->proc.rackPresetSignature();
            safe->pendingRackWrite=safe->proc.presetWriter.submit(presetFolder(false),safe->namedRackDialog->getTextEditorContents("name"),".skellrack",juce::String{},safe->pendingRackSnapshot);
            if(!safe->pendingRackWrite)safe->pendingRackSnapshot.clear();
            safe->say(safe->pendingRackWrite?"Saving rack preset...":"Could not start preset save");
        }
        juce::MessageManager::callAsync([safe]{if(safe!=nullptr)safe->namedRackDialog.reset();});
    }),false);
}
void RackUI::pollRackPresetWrite(){
    if(!pendingRackWrite||!pendingRackWrite->ready()||presetBox.isPopupActive())return;
    const auto file=pendingRackWrite->file;pendingRackWrite.reset();
    if(file!=juce::File{}){
        // Do not mislabel edits made while the write was in flight. Update the
        // known file list without a synchronous full directory scan.
        if(proc.rackPresetSignature()==pendingRackSnapshot){activeRackPreset=file;activeRackIdentity=proc.rackPresetIdentity();}
        proc.presetIndex.remember(file,Empty);proc.refreshPresetIndex();
        if(std::find(savedRackPresets.begin(),savedRackPresets.end(),file)==savedRackPresets.end())savedRackPresets.push_back(file);
        const auto root=presetFolder(false);
        std::sort(savedRackPresets.begin(),savedRackPresets.end(),[&](const auto& a,const auto& b){return a.getRelativePathFrom(root).compareNatural(b.getRelativePathFrom(root))<0;});
        rebuildRackPresetMenu(false);say("Rack preset saved: "+file.getFileNameWithoutExtension());
    }else say("Could not save rack preset");
    pendingRackSnapshot.clear();
}
void RackUI::chooseRackPresetFile(bool save){
    if(rackPresetChooser||namedRackDialog)return;
    if(save&&proc.presetWriter.busy()){say("Preset save in progress");return;}
    rackPresetChooser=skellcore::presets::embeddedChooser(*this,save?"Export rack preset":"Import rack preset",presetStartFile(save,false),"*.skellrack");
    juce::Component::SafePointer<RackUI> safe(this);
    rackPresetChooser->launchAsync(skellcore::presets::chooserFlags(save),[safe,save](const juce::FileChooser& chooser){
        if(safe==nullptr)return;auto file=chooser.getResult();if(file!=juce::File{}){
            if(save)file=skellcore::presets::selectedSaveTarget(file,".skellrack");
            const bool ok=file!=juce::File{}&&(save?safe->proc.saveRackPreset(file):safe->proc.loadRackPreset(file));
            if(ok){safe->activeRackPreset=file;safe->activeRackIdentity=safe->proc.rackPresetIdentity();if(!save){safe->viewport.setViewPosition(0,0);safe->refreshRackNavigation();}safe->rebuildRackPresetMenu();}
            safe->say(ok?(save?"Rack preset saved: ":"Rack preset loaded: ")+file.getFileNameWithoutExtension():(file==juce::File{}?"Choose a different file name or confirm the exact extension":"Invalid rack preset or file error"));safe->refreshPresetDisplay();
        }
        juce::MessageManager::callAsync([safe]{if(safe!=nullptr)safe->rackPresetChooser.reset();});
    });
    skellcore::presets::styleEmbeddedChooser(*this,Colour(0xff211e19));
}
void RackUI::refreshPresetDisplay(bool force){
    if(!force&&presetBox.isPopupActive())return;
    int id=proc.matchingFactoryPreset()+1;
    if(activeRackIdentity){
        if(proc.rackPresetIdentity()==*activeRackIdentity){
            const auto it=std::find(savedRackPresets.begin(),savedRackPresets.end(),activeRackPreset);
            if(it!=savedRackPresets.end())id=userPresetFirst+int(it-savedRackPresets.begin());
        }else {activeRackPreset=juce::File{};activeRackIdentity.reset();}
    }
    if(presetBox.getSelectedId()!=id){presetBox.setSelectedId(id,juce::dontSendNotification);presetBox.resized();}
}
void RackUI::clearDragFeedback(){for(auto& slot:strip.slots)slot->clearDragFeedback();}
void RackUI::syncAllSolo() {
    for (auto& s : strip.slots) if (s) s->syncSolo();
    if (soloClearBtn.isVisible()) soloClearBtn.setVisible(false);
}
void RackUI::syncScaleButtons(float scale){currentScale=scale;}
void RackUI::setFastResizeMode(bool fast){
    if(fastResize==fast)return;
    fastResize=fast;
    for(auto& slot:strip.slots)slot->setFastResize(fast);
}
void RackUI::handleAsyncUpdate() {
    const int anchor=strip.geometry().first(viewport.getViewPositionX());
    bool changed=false;
    const int desiredCount=std::clamp(proc.displayedCrypts.load(std::memory_order_relaxed),rackgeo::count(libraryVisible),kNumSlots);
    if(strip.displayedCount!=desiredCount){strip.displayedCount=desiredCount;changed=true;}
    for (int s=0;s<kNumSlots;++s) {
        auto& slot=*strip.slots[(size_t)s];slot.syncTransientState();
        if(slot.currentType()!=proc.slotType(s)){slot.rebuild();changed=true;}
        else slot.syncPowerVisual();
    }
    if(changed){strip.resized();viewport.setViewPosition(strip.geometry().anchor(anchor),0);}
    refreshRackNavigation();
    if(changed)refreshPresetDisplay();
}

void RackUI::timerCallback() {
    pollRackPresetWrite();
    if (!isShowing() && !captureIdentitySignal) return;
    const double artworkNow=juce::Time::getMillisecondCounterHiRes();
    const float artworkDt=lastArtworkTick>0.0?float((artworkNow-lastArtworkTick)*.001):0.f;
    lastArtworkTick=artworkNow;lcd.update(artworkNow);
    const int monitored=proc.monitoredCrypt();
    if(monitored>=0){
        if(proc.slotType(monitored)==Empty){proc.monitorCrypt(-1);lcd.clearSpectrum();lastSpectralTime=0.;lcd.setIdleText("SKELL AUDIO    /    THE NOBLE ART OF SOUND");lastProbeSlot=-1;}
        else {
            if(lastProbeSlot!=monitored){lastProbeSequence=0;lastProbeTime=0.;lastSpectralTime=0.;lcd.clearSpectrum();lastProbeSlot=monitored;}
            CryptLevelProbe::Result levels;
            const bool valid=proc.readCryptLevels(levels);
            if(valid&&levels.sequence!=lastProbeSequence){lastProbeSequence=levels.sequence;lastProbeTime=artworkNow;}
            if(proc.monitoringSpectrum()){
                CryptSpectrum::Result result;
                if(proc.readCryptSpectrum(result)){
                    lastSpectralTime=artworkNow;
                    lcd.setSpectrum(result.graph);lcd.setIdleText("C"+slotLetter(monitored)+" | LUFS-M "+juce::String(result.lufs,1)+" | LUFS-I "+juce::String(result.integrated,1));
                }else if(artworkNow-lastSpectralTime>1000.){lcd.clearSpectrum();lcd.setIdleText("CRYPT "+slotLetter(monitored)+" / PLAY AUDIO TO MEASURE");}
            }else if(valid&&artworkNow-lastProbeTime<1000.){
                lcd.clearSpectrum();lastSpectralTime=0.;
                const auto prefix="C"+slotLetter(monitored)+"  |  ";
                if(proc.monitoringDynamics()){
                    const int t=proc.slotType(monitored);
                    const bool hasGR=t==Comp||t==FastComp||t==BusComp||t==ProgramOpto||t==VocalComp||t==Limiter||t==LookaheadLimit||t==NoiseGateUnified||t==DeEsserUnified;
                    auto msg=prefix+"RMS CHANGE "+juce::String(levels.outDb-levels.inDb,1)+" dB  |  CREST "+juce::String(levels.peakDb-levels.outDb,1)+" dB";
                    if(hasGR)msg+="  |  GR "+juce::String(std::abs(proc.gainReduction(monitored)),1)+" dB";
                    lcd.setIdleText(msg);
                }else lcd.setIdleText(prefix+"RMS "+juce::String(levels.inDb,1)+" > "+juce::String(levels.outDb,1)+"  |  PEAK "+juce::String(levels.inputPeakDb,1)+" > "+juce::String(levels.peakDb,1)+"  |  CORR "+juce::String(levels.correlation,2));
            }else {lcd.clearSpectrum();lastSpectralTime=0.;lcd.setIdleText("CRYPT "+slotLetter(monitored)+"  /  PLAY AUDIO TO MEASURE");}
        }
    }else if(lastProbeSlot>=0){lastProbeSlot=-1;lcd.clearSpectrum();lcd.setIdleText("SKELL AUDIO    /    THE NOBLE ART OF SOUND");}
    const int theme=proc.rackTheme();
    if(theme!=shownTheme){shownTheme=theme;chassisCaches={};repaint();}
    const int solo=proc.anySolo()?1:0;
    if(solo!=shownSolo){shownSolo=solo;soloClearBtn.setVisible(false);}
    const bool bypass=proc.apvts.getRawParameterValue("bypass")->load()>.5f;
    auto toDb = [](float g) { return g > 1.0e-5f ? 20.0f * std::log10(g) : -90.0f; };
    inShown = juce::jmax(toDb(proc.takeInputPeak()), inShown - 2.0f);
    outShown = juce::jmax(toDb(proc.takeOutputPeak()), outShown - 2.0f);
    meters.setLevels(inShown, outShown,proc.apvts.getRawParameterValue("output_guard")->load()>.5f&&!bypass);
    for (int s = 0; s < kNumSlots; ++s) {
        strip.slots[(size_t) s]->setMeter(proc.gainReduction(s));
        if(hasOutputPeak(proc.slotType(s))||proc.slotType(s)==LevelUnified){
            const float peak=proc.takeJetPeak(s);
            strip.slots[(size_t)s]->setOutputPeak(!bypass&&proc.slotOn(s)&&proc.soloAllows(s)?peak:0.f);
        }
        strip.slots[(size_t) s]->syncSolo();
        strip.slots[(size_t) s]->syncArtwork();
        auto& slot=*strip.slots[(size_t)s];slot.syncTransientState();slot.pollPresetWrite();
        // Ambient light follows the existing rack input peak, not a fabricated per-effect measurement.
        const float light=juce::jlimit(0.f,1.f,(inShown+48.f)/48.f);
        const bool visible=isShowing()&&slot.isShowing()&&viewport.getViewArea().intersects(slot.getBounds()),active=!bypass&&proc.slotOn(s)&&proc.soloAllows(s);
        slot.pollIdentitySignal(visible||(captureIdentitySignal&&slot.isVisible()&&viewport.getViewArea().intersects(slot.getBounds())),active,artworkNow);slot.advanceArtworkMotion(artworkDt,visible,active,light);
    }
    if(auto* drag=juce::DragAndDropContainer::findParentDragContainerFor(this);drag&&drag->isDragAndDropActive()){
        const auto pos=viewport.getMouseXYRelative();
        if(pos.y>=0&&pos.y<viewport.getHeight()){
            const int dx=rackgeo::edgeScrollDelta(pos.x,viewport.getWidth());
            const int start=viewport.getViewPositionX();
            const int next=std::clamp(start+dx,0,strip.geometry().maxOffset());
            if(next!=start){viewport.setViewPosition(next,0);}
        }
    }
    if (scrollSettleTicks > 0) {
        --scrollSettleTicks;
        return;
    }
    if((presetRefreshTicks++%8)==0)refreshPresetDisplay();
    snapA.setToggleState(proc.currentSnapshot()==0,juce::dontSendNotification);snapB.setToggleState(proc.currentSnapshot()==1,juce::dontSendNotification);
    undoBtn.setEnabled(proc.canUndo());
    redoBtn.setEnabled(proc.canRedo());
    refreshRackNavigation();
}

void RackUI::setEditMode(bool enabled) {
    editing=enabled;editToggle.setToggleState(enabled,juce::dontSendNotification);
    for(auto* b:{&snapA,&snapB,&snapCopy,&stripsToggle,&updateBtn})b->setVisible(enabled);
    clearBtn.setVisible(true);
    scaleBtn.setVisible(enabled);outputOptions.setVisible(enabled);themeBtn.setVisible(enabled);
    if(!enabled)closeStripDrawer();
    resized();
    repaint(0,0,getWidth(),100);
}
void RackUI::revealSlot(int slot){
    if(slot<0||slot>=kNumSlots)return;
    strip.expose(slot);
    viewport.setViewPosition(strip.geometry().reveal(slot,viewport.getViewPositionX()),0);
    refreshRackNavigation();
}
bool RackUI::slotIsFullyVisible(int slot) const{
    return slot>=0&&slot<strip.geometry().used&&viewport.getViewArea().contains(strip.slots[static_cast<size_t>(slot)]->getBounds());
}
void RackUI::selectCrypt(int slot){
    selectedSlot=slot>=0&&slot<kNumSlots?slot:-1;
    for(int i=0;i<kNumSlots;++i)strip.slots[size_t(i)]->setSelectedCrypt(i==selectedSlot);
    if(selectedSlot>=0)revealSlot(selectedSlot);else refreshRackNavigation();
}
void RackUI::removeCryptAt(int slot){
    const auto geo=strip.geometry();if(slot<0||slot>=geo.used)return;
    if(proc.slotType(slot)==Empty&&geo.used<=rackgeo::count(libraryVisible)){
        // A minimum of one page is visible; empty removal can still shift
        // any effects to its right, but the chassis retains its blank bay.
        bool occupied=false;for(int i=slot+1;i<geo.used;++i)occupied|=proc.slotType(i)!=Empty;
        if(!occupied){say("Minimum visible Crypt count reached");return;}
    }
    if(!proc.removeCrypt(slot))return;
    strip.displayedCount=std::max(rackgeo::count(libraryVisible),geo.used-1);
    proc.displayedCrypts.store(strip.displayedCount,std::memory_order_relaxed);
    handleUpdateNowIfNeeded();selectCrypt(std::min(slot,strip.geometry().used-1));say("Crypt removed / Undo restores effects");
}
void RackUI::refreshRackNavigation(){
    const auto geo=strip.geometry();
    const bool canAdd=geo.used<kNumSlots;
    if(addCrypt.isEnabled()!=canAdd)addCrypt.setEnabled(canAdd);
    const bool chosen=selectedSlot>=0&&selectedSlot<geo.used;
    const bool canRemove=chosen?(proc.slotType(selectedSlot)!=Empty||geo.used>rackgeo::count(libraryVisible)||selectedSlot<geo.used-1):geo.used>rackgeo::count(libraryVisible)&&proc.slotType(geo.used-1)==Empty;
    if(removeCrypt.isEnabled()!=canRemove)removeCrypt.setEnabled(canRemove);
    const auto rmTip=chosen?"Remove selected Crypt (Undo restores effects)":"Remove last empty Crypt";
    if(removeCrypt.getTooltip()!=rmTip)removeCrypt.setTooltip(rmTip);
    const auto addTip="Add crypt ("+juce::String(geo.used)+" / "+juce::String(kNumSlots)+")";
    if(addCrypt.getTooltip()!=addTip)addCrypt.setTooltip(addTip);
    const int scroll=viewport.getViewPositionX();
    if(rackScroll.getMaximumRangeLimit()!=double(geo.total))
        rackScroll.setRangeLimits(0.0,double(geo.total),juce::dontSendNotification);
    if(std::fabs(rackScroll.getCurrentRangeStart()-double(scroll))>.5||std::fabs(rackScroll.getCurrentRangeSize()-double(geo.view))>.5)
        rackScroll.setCurrentRange(double(scroll),double(geo.view),juce::dontSendNotification);
    const bool canPrev=scroll>0,canNext=scroll<geo.maxOffset();
    if(rackPrev.isEnabled()!=canPrev)rackPrev.setEnabled(canPrev);
    if(rackNext.isEnabled()!=canNext)rackNext.setEnabled(canNext);
    const auto position=juce::String(geo.first(scroll)+1)+"–"+juce::String(geo.last(scroll)+1)+" / "+juce::String(geo.used);
    if(rackPosition.getText()!=position)rackPosition.setText(position,juce::dontSendNotification);
}
void RackUI::snapRackScroll(){viewport.setViewPosition(strip.geometry().nearestAnchor(juce::roundToInt(rackScroll.getCurrentRangeStart())),0);refreshRackNavigation();}
void RackUI::scrollBarMoved(juce::ScrollBar* bar,double start){
    if(bar==&rackScroll){
        scrollSettleTicks=2;
        viewport.setViewPosition(juce::roundToInt(start),0);
        refreshRackNavigation();
    }
}
void RackUI::pageRack(int direction){
    viewport.setViewPosition(strip.geometry().page(direction,viewport.getViewPositionX(),libraryVisible),0);
    refreshRackNavigation();
}
void RackUI::setLibraryVisible(bool visible) {
    if(libraryVisible==visible)return;
    const int first=strip.geometry().first(viewport.getViewPositionX());
    if(!visible&&library.hasKeyboardFocus(true))libraryToggle.grabKeyboardFocus();
    clearDragFeedback();
    libraryVisible=visible;
    library.setVisible(visible);
    libraryToggle.setButtonText(visible?"HIDE LIBRARY":"SHOW LIBRARY");
    libraryToggle.setTooltip(visible?"Hide the module library to see five full rack slots":
                                     "Show the module library to browse, search and add effects");
    resized();
    viewport.setViewPosition(strip.geometry().anchor(first),0);
    refreshRackNavigation();repaint();
}
bool RackUI::fittedRackIsValid() const {
    const auto area=viewport.getViewArea();const auto geo=strip.geometry();
    if(viewport.getRight()!=rackgeo::end(libraryVisible)||area.getWidth()!=geo.view||strip.getWidth()!=geo.total)return false;
    for(int i=0;i<geo.used;++i){
        const auto b=strip.slots[static_cast<size_t>(i)]->getBounds();
        if(b.getX()!=geo.x[i]||b.getWidth()!=geo.w[i])return false;
    }
    return (1252-(viewport.getRight()-rackgeo::pad))==(libraryVisible?12:14)
        && !viewport.getBounds().intersects(addCrypt.getBounds())
        && getLocalBounds().contains(addCrypt.getBounds()) && getLocalBounds().contains(removeCrypt.getBounds())
        && !viewport.getBounds().intersects(removeCrypt.getBounds()) && !removeCrypt.getBounds().intersects(addCrypt.getBounds())
        && rackPrev.getRight()<rackPosition.getX() && rackPosition.getRight()<rackScroll.getX() && rackScroll.getRight()<rackNext.getX()
        && getLocalBounds().contains(rackNext.getBounds());
}
bool RackUI::libraryLayoutIsValid() const {
    const int left=libraryVisible?visibleRackX:hiddenRackX;
    const int required=rackgeo::viewWidth(libraryVisible);
    return library.isVisible()==libraryVisible && libraryToggle.isVisible()
        && libraryToggle.getButtonText()==(libraryVisible?"HIDE LIBRARY":"SHOW LIBRARY")
        && viewport.getBounds()==Rectangle<int>(left,rackY,required,rackH)
        && library.getBounds()==Rectangle<int>(libraryX,libraryY,libraryW,libraryH)
        && (!libraryVisible||library.getRight()<viewport.getX())
        && viewport.getWidth()==required && fittedRackIsValid()
        && viewport.getHeight()>=SlotComponent::kHeight+4 // external footer scroll; no internal bar
        && !prevPreset.getBounds().intersects(presetBox.getBounds())
        && !presetBox.getBounds().intersects(nextPreset.getBounds())
        && !nextPreset.getBounds().intersects(inKnob.getBounds())
        && !inKnob.getBounds().intersects(meters.getBounds())
        && !meters.getBounds().intersects(outKnob.getBounds())
        && (!editing||(editToggle.getRight()<=scaleBtn.getX()&&scaleBtn.getRight()<=outputOptions.getX()))
        && bypassBtn.getX()-libraryToggle.getRight()>=6
        && bypassBtn.getX()-libraryToggle.getRight()<=12
        && editToggle.getX()-bypassBtn.getRight()>=6
        && editToggle.getX()-bypassBtn.getRight()<=12
        && !libraryToggle.getBounds().intersects(editToggle.getBounds())
        && !libraryToggle.getBounds().intersects(bypassBtn.getBounds());
}

void RackUI::resized() {
    prevPreset.setBounds(446,15,39,36);presetBox.setBounds(487,15,195,36);nextPreset.setBounds(686,15,39,36);
    soloClearBtn.setBounds(364,20,54,23);
    inKnob.setBounds(780,4,115,59);meters.setBounds(898,13,187,39);outKnob.setBounds(1093,4,148,59);
    lcd.setBounds(editing?24:30,67,editing?248:730,28);
    snapA.setBounds(278,66,30,27);snapB.setBounds(311,66,30,27);snapCopy.setBounds(344,66,49,27);
    undoBtn.setBounds(editing?399:770,66,51,27);
    redoBtn.setBounds(editing?456:824,66,51,27);
    clearBtn.setBounds(editing?513:881,66,61,27);
    stripsToggle.setBounds(580,66,69,27);themeBtn.setBounds(655,66,69,27);
    libraryToggle.setBounds(editing?730:950,66,100,27);
    bypassBtn.setBounds(editing?836:1062,66,76,27);
    scaleBtn.setBounds(918,66,62,27);
    outputOptions.setBounds(986,66,76,27);
    updateBtn.setBounds(1068,66,76,27);
    editToggle.setBounds(1150,66,87,27);
    stripDrawer.setBounds(8,105,1244,49);
    stripsLabel.setBounds(10,9,104,30);defaultStrip.setBounds(116,9,82,30);
    for(int k=0;k<stripButtons.size();++k)stripButtons[k]->setBounds(203+k*110,9,105,30);
    moreStrips.setBounds(203+5*110,9,105,30);
    stripName.setBounds(892,9,192,30);saveStripBtn.setBounds(1090,9,132,30);
    library.setBounds(libraryX,libraryY,libraryW,libraryH);
    const int rackLeft=libraryVisible?visibleRackX:hiddenRackX;
    strip.setLibraryMode(libraryVisible);
    viewport.setBounds(rackLeft,rackY,rackgeo::viewWidth(libraryVisible),rackH);
    rackPrev.setBounds(42,789,32,26);rackPosition.setBounds(77,789,110,26);
    rackScroll.setBounds(191,793,907,18);rackNext.setBounds(1102,789,32,26);
    removeCrypt.setBounds(1142,789,32,26);addCrypt.setBounds(1180,789,32,26);
    refreshRackNavigation();
}

void RackUI::ensureChassisCached(bool libVisible) {
    if(getWidth()<=0||getHeight()<=0)return;
    const int rw=getWidth()*3/2,rh=getHeight()*3/2;
    using ChassisKey=std::tuple<bool,int,int,int>;
    static std::map<ChassisKey,juce::Image> sharedChassis;
    const ChassisKey key{libVisible,shownTheme,rw,rh};
    auto it=sharedChassis.find(key);
    if(it!=sharedChassis.end()&&it->second.isValid()){
        chassisCaches[libVisible?1:0]=it->second;
    }else{
        if(sharedChassis.size()>=16)sharedChassis.clear();
        const bool wasLib=libraryVisible;
        libraryVisible=libVisible;
        juce::Image im(juce::Image::RGB,rw,rh,true,juce::SoftwareImageType());
        Graphics cached(im);cached.addTransform(juce::AffineTransform::scale(1.5f));paintChassis(cached);
        libraryVisible=wasLib;
        sharedChassis[key]=im;
        chassisCaches[libVisible?1:0]=im;
    }
}
void RackUI::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) {
    if (e.position.y >= 780.f) {
        rackScroll.mouseWheelMove(e.getEventRelativeTo(&rackScroll), wheel);
        return;
    }
    juce::Component::mouseWheelMove(e, wheel);
}
void RackUI::paint(Graphics& g) {
    if(getWidth()<=0||getHeight()<=0)return;
    // Static software-backed shell shared across library toggles, editor reopen,
    // and multiple instances (zero GPU/COM resources).
    ensureChassisCached(libraryVisible);
    g.setImageResamplingQuality(fastResize?juce::Graphics::lowResamplingQuality:juce::Graphics::mediumResamplingQuality);
    g.setOpacity(1.f);g.drawImage(chassisCaches[libraryVisible?1:0],getLocalBounds().toFloat());
}
void RackUI::paintChassis(Graphics& g) {
    g.fillAll(Colour(0xff11100f));
    const auto metal=Colour(shownTheme==0?0xff262a2b:shownTheme==2?0xff494b4a:shownTheme==3?0xff171e20:0xff28241f);
    paintHardwarePlate(g,getLocalBounds().toFloat().reduced(1.f),metal,true,8.f,4.f);
    const auto header=Rectangle<float>(8,4,1244,95);
    // Keep the exposed chassis dark like the original reference; do not
    // darken the more colorful module panels or attenuate the real LEDs.
    g.setColour(Colour(0xff0c0c0b).withAlpha(.52f));g.fillRoundedRectangle(header,5.f);
    {juce::Graphics::ScopedSaveState save(g);juce::Path clip;clip.addRoundedRectangle(header.getX(),header.getY(),header.getWidth(),header.getHeight(),5.f);g.reduceClipRegion(clip);paintBrushed(g,header,.24f);}
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xffb5a38a).withAlpha(.04f),header.getY(),juce::Colours::transparentBlack,header.getBottom()));g.fillRoundedRectangle(header,5.f);
    // Gentle upper-left reflection across the machined header; not a second border.
    g.setGradientFill(juce::ColourGradient(Colour(0xffd6bf9f).withAlpha(.045f),header.getX()+120.f,header.getY(),juce::Colours::transparentWhite,header.getRight(),header.getBottom(),true));g.fillRoundedRectangle(header,5.f);
    g.setColour(Colour(0xff91816b).withAlpha(.44f));g.drawHorizontalLine(61,20,1240);
    g.setColour(juce::Colours::black.withAlpha(.75f));g.drawHorizontalLine(62,20,1240);g.setColour(Colour(0xff777064).withAlpha(.5f));
    g.drawHorizontalLine(100,12,1248);
    paintMonogram(g,Rectangle<float>(21,12,27,38),pal::ink);
    g.setColour(Colour(0xfff4e5c8));g.setFont(font(24.f,true).withExtraKerningFactor(.065f));
    g.setColour(juce::Colours::black.withAlpha(.75f));g.drawFittedText("SKELLIERE RACK",Rectangle<int>(65,11,349,43),juce::Justification::centredLeft,1);
    g.setColour(Colour(0xfff4e5c8));g.drawFittedText("SKELLIERE RACK",Rectangle<int>(65,10,349,43),juce::Justification::centredLeft,1);
    const int betaX = 65 + textWidth(g.getCurrentFont(), "SKELLIERE RACK") + 14;
    g.setFont(font(14.f, true));
    g.setColour(Colour(0xffd6af70));
    g.drawText("BETA 0.2", betaX, 11, 420 - betaX, 43, juce::Justification::centredLeft);
    g.setColour(Colour(0xffc8b99c).withAlpha(.52f));
    g.drawVerticalLine(54,14,49);g.drawVerticalLine(427,14,49);g.drawVerticalLine(754,14,49);
    const float railLeft=float(rackgeo::chassisLeft(libraryVisible));
    const auto frame=Rectangle<float>(railLeft,103,float(rackgeo::chassisRight)-railLeft,675);
    g.setColour(juce::Colours::black.withAlpha(.9f));g.fillRoundedRectangle(frame.expanded(2.f).translated(0.f,2.f),11);
    paintHardwarePlate(g,frame,Colour(0xff343029),true,8.f,4.5f);
    g.setColour(Colour(0xff070605));g.fillRoundedRectangle(frame.reduced(3.5f),6);
    // The upper and lower rails enclose the permanent mounting chambers.
    auto rail=frame.reduced(5.f).withHeight(6.f);
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff9c8a6c),rail.getY(),Colour(0xff080807),rail.getBottom()));g.fillRoundedRectangle(rail,2.f);
    g.setColour(Colour(0xff0e0c0a));g.drawRoundedRectangle(frame.reduced(4),7,1.7f);
    // The upper rail used to have a bright reflection, while the right side
    // was almost black. Draw matched fixed side rails outside the viewport.
    // Inward-facing dark edges preserve the recessed chamber illusion; the
    // same reflected metal is visible with the library open or hidden.
    for(bool right:{false,true}){
        const float x=float(right?rackgeo::sideRailRight:rackgeo::sideRailLeft(libraryVisible));
        const auto side=Rectangle<float>(x,110.f,float(rackgeo::sideRailWidth),665.f);
        const float outer=right?side.getRight():side.getX(),inner=right?side.getX():side.getRight();
        juce::ColourGradient edge(Colour(0xffa39275),outer,side.getY(),Colour(0xff25211b),inner,side.getY(),false);
        edge.addColour(.32,Colour(0xff786a55));edge.addColour(.72,Colour(0xff41382d));
        g.setGradientFill(edge);g.fillRoundedRectangle(side,1.2f);
    }
    // A continuous, restrained outer rim joins both sides to the upper lip.
    g.setColour(Colour(0xffa39275).withAlpha(.66f));g.drawRoundedRectangle(frame.reduced(1.4f),7.f,.85f);
    // The outer effect bay is a continuous machined border, without corner fasteners.
    const auto foot=Rectangle<float>(8,781,1244,43);
    g.setColour(juce::Colours::black.withAlpha(.72f));g.fillRoundedRectangle(foot.translated(0,2),10);
    paintHardwarePlate(g,foot,Colour(0xff10100e),true,12.f,4.5f);
    g.setColour(Colour(0xff100f0e).withAlpha(.22f));g.fillRoundedRectangle(foot.reduced(5.f),7.f);
    // A continuous chassis rail below the installed inserts, independent
    // of the navigation console. The narrow shadow separates both pieces.
    const auto lowerRail=Rectangle<float>(railLeft+4.f,775.f,1248.f-railLeft-4.f,5.f);
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff151310),lowerRail.getY(),Colour(0xff51483b),lowerRail.getBottom()));g.fillRoundedRectangle(lowerRail,1.5f);
    g.setColour(Colour(0xff90816a).withAlpha(.60f));g.drawHorizontalLine(779,lowerRail.getX()+2.f,lowerRail.getRight()-2.f);
    g.setColour(Colour(0xff080807));g.drawHorizontalLine(780,railLeft+4.f,1248.f);
    paintScrew(g,25,802,5.f,.8f);paintScrew(g,1235,802,5.f,1.4f);
}

// =================================================================== editor window
SkellierEditor::SkellierEditor(SkellierProcessor& p) : juce::AudioProcessorEditor(&p) {
    setOpaque(true);
    setAccessible(false);
    setLookAndFeel(&look);
    ui = std::make_unique<skl::ui::RackUI>(p);
    addAndMakeVisible(*ui);
    addChildComponent(resizeOverlay);
    ui->onScale = [this](float z) { applyScale(z, true); };
    setResizable(true, true);
    setResizeLimits(juce::roundToInt(skl::ui::RackUI::kW * 0.60f), juce::roundToInt(skl::ui::RackUI::kH * 0.60f),
                    juce::roundToInt(skl::ui::RackUI::kW * 1.5f), juce::roundToInt(skl::ui::RackUI::kH * 1.5f));
    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio(double(skl::ui::RackUI::kW) / double(skl::ui::RackUI::kH));
    applyScale(p.editorScale.load(std::memory_order_relaxed), false);
    p.addIdentityViewer();
}

void SkellierEditor::parentHierarchyChanged() {
    // JUCE VST3 wraps the editor in ContentWrapperComponent and attaches the
    // Win32 HWND to that wrapper. Disabling accessibility on the wrapper
    // before addToDesktop prevents JUCE from exposing UIA COM providers that
    // Windows can release after FreeLibrary on host exit.
    // Also select JUCE's Software/GDI renderer (engine 0) so SoftwareImageType
    // caches blit directly without 50-70 MB/frame Direct2D GPU uploads or
    // AMD D3D11 shader-cache hangs.
    setAccessible(false);
    if (auto* top = getTopLevelComponent())
        top->setAccessible(false);
#if JUCE_WINDOWS
    if (auto* peer = getPeer())
        peer->setCurrentRenderingEngine(0);
#endif
}

SkellierEditor::~SkellierEditor() {
    stopTimer();
    resizingOverlay = false;
    resizeOverlay.clear();
    if (scaleDirty) saveUserUiScale(static_cast<SkellierProcessor&>(*getAudioProcessor()).editorScale.load(std::memory_order_relaxed));
    juce::PopupMenu::dismissAllActiveMenus();
    static_cast<SkellierProcessor&>(*getAudioProcessor()).removeIdentityViewer();
    ui.reset();
    setLookAndFeel(nullptr);
}

void SkellierEditor::saveUserUiScale(float z) {
    if (!std::isfinite(z)) return;
    const auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Skell Audio").getChildFile("Skelliere Rack");
    if (dir.createDirectory().wasOk())
        dir.getChildFile("ui-scale.cfg").replaceWithText(juce::String(juce::jlimit(.60f, 1.5f, z), 4));
}

void SkellierEditor::timerCallback() {
    stopTimer();
    resizingOverlay = false;
    if (ui) {
        if (hasPendingResizeScale) {
            hasPendingResizeScale = false;
            const float z = pendingResizeScale;
            applyingScale = true;
            static_cast<SkellierProcessor&>(*getAudioProcessor()).editorScale.store(z, std::memory_order_relaxed);
            ui->syncScaleButtons(z);
            ui->setTransform(juce::AffineTransform::scale(z));
            ui->setBounds(0, 0, skl::ui::RackUI::kW, skl::ui::RackUI::kH);
            applyingScale = false;
        }
        ui->setFastResizeMode(false);
        ui->setVisible(true);
    }
    resizeOverlay.setVisible(false);
    resizeOverlay.clear();
    repaint();
}

void SkellierEditor::resized() {
    if (applyingScale || !ui || getWidth() <= 0 || getHeight() <= 0) return;
    if (resizingOverlay) resizeOverlay.setBounds(getLocalBounds());
    const float z = juce::jlimit(.60f, 1.5f, float(getWidth()) / float(skl::ui::RackUI::kW));
    auto& proc = static_cast<SkellierProcessor&>(*getAudioProcessor());
    if (std::fabs(proc.editorScale.load(std::memory_order_relaxed) - z) < 0.001f && !hasPendingResizeScale) return;
    if (hasPendingResizeScale && std::fabs(pendingResizeScale - z) < 0.001f) return;
    applyingScale = true;
    const bool modalActive = juce::Component::getCurrentlyModalComponent() != nullptr;
    if (!resizingOverlay && !modalActive && ui->isShowing() && ui->getWidth() > 0 && ui->getHeight() > 0) {
        juce::PopupMenu::dismissAllActiveMenus();
        const float snapScale = 0.55f;
        const int sw = std::max(1, juce::roundToInt(ui->getWidth() * snapScale));
        const int sh = std::max(1, juce::roundToInt(ui->getHeight() * snapScale));
        juce::Image snap(juce::Image::RGB, sw, sh, true, juce::SoftwareImageType());
        juce::Graphics sg(snap);
        sg.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
        sg.addTransform(juce::AffineTransform::scale(snapScale));
        ui->paintEntireComponent(sg, false);
        if (snap.isValid()) {
            resizeOverlay.setImage(std::move(snap));
            resizeOverlay.setBounds(getLocalBounds());
            resizeOverlay.setVisible(true);
            resizeOverlay.toFront(false);
            if (resizableCorner != nullptr) resizableCorner->toFront(false);
            ui->setVisible(false);
            resizingOverlay = true;
        }
    } else if (resizingOverlay) {
        resizeOverlay.setBounds(getLocalBounds());
        if (resizableCorner != nullptr) resizableCorner->toFront(false);
    }
    pendingResizeScale = z;
    hasPendingResizeScale = true;
    scaleDirty = true;
    applyingScale = false;
    startTimer(60);
}

void SkellierEditor::dragOperationEnded(const juce::DragAndDropTarget::SourceDetails&){if(ui)ui->clearDragFeedback();}
void SkellierEditor::applyScale(float z, bool persist) {
    if(!std::isfinite(z))return;
    z=juce::jlimit(.60f,1.5f,z);
    stopTimer();
    hasPendingResizeScale = false;
    resizingOverlay = false;
    resizeOverlay.setVisible(false);
    resizeOverlay.clear();
    ui->setVisible(true);
    ui->setFastResizeMode(false);
    applyingScale = true;
    static_cast<SkellierProcessor&>(*getAudioProcessor()).editorScale.store(z,std::memory_order_relaxed);
    ui->clearDragFeedback();ui->syncScaleButtons(z);
    ui->setTransform(juce::AffineTransform::scale(z));
    ui->setBounds(0, 0, skl::ui::RackUI::kW, skl::ui::RackUI::kH);
    setSize(juce::roundToInt((float) skl::ui::RackUI::kW * z), juce::roundToInt((float) skl::ui::RackUI::kH * z));
    if (persist) saveUserUiScale(z);
    applyingScale = false;
}

