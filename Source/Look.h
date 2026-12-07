#pragma once
// Skelliere look: blacked-out analog gear. One chassis, graphite brushed faceplates, knurled knobs,
// printed legends and cream needle meters. All colours live here so the whole plugin can be re-skinned in one place.
#include <JuceHeader.h>
#include "Modules.h"
#include "RackPresets.h"
#include "SkelliereKnobData.h"
#include "AnalogHardwareMath.h"
#include <map>


namespace skl::ui {

using juce::Colour;
using juce::Graphics;

// Small recessed metal actuators for the module utility strip.
inline void paintModuleActuator(Graphics& g, juce::Rectangle<float> b, bool power, bool active, bool hover, bool down, bool focus){
    const float cx=b.getCentreX(),cy=b.getCentreY(),r=std::min(b.getWidth(),b.getHeight())*.43f;
    auto disc=[&](float a,float dy=0.f){return juce::Rectangle<float>(cx-a,cy-a+dy,2*a,2*a);};
    g.setColour(Colour(0xff050505));g.fillEllipse(disc(r*1.13f,.8f));
    juce::ColourGradient rim(Colour(0xffe0d2b9),cx-r*.7f,cy-r*.9f,Colour(0xff2a2723),cx+r*.8f,cy+r,false);
    rim.addColour(.42,Colour(0xff8e8371));rim.addColour(.61,Colour(0xff393633));rim.addColour(.83,Colour(0xffb4a58b));g.setGradientFill(rim);g.fillEllipse(disc(r));
    g.setColour(Colour(0xff131311));g.fillEllipse(disc(r*.80f));
    const float cap=r*.68f,dy=down?.55f:0.f;
    const auto top=active&&power?Colour(0xff364b30):Colour(0xff444441);
    g.setGradientFill(juce::ColourGradient::vertical(top.brighter(hover?.22f:.04f),cy-cap+dy,Colour(0xff121412),cy+cap+dy));g.fillEllipse(disc(cap,dy));
    g.setColour(Colour(0xffd4c8b0).withAlpha(.26f));g.drawEllipse(disc(cap,dy),.55f);
    const auto ink=power?(active?Colour(0xffc5f694):Colour(0xff969990)):(hover?Colour(0xfff4c4ac):Colour(0xffd3c7b0));
    if(power){juce::Path symbol;symbol.addCentredArc(cx,cy+.35f+dy,cap*.55f,cap*.55f,0,.64f,juce::MathConstants<float>::twoPi-.64f,true);
        if(active){g.setColour(ink.withAlpha(.22f));g.strokePath(symbol,juce::PathStrokeType(2.6f));}
        g.setColour(ink);g.strokePath(symbol,juce::PathStrokeType(1.05f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));g.drawLine(cx,cy-cap*.76f+dy,cx,cy+.15f+dy,1.1f);
    }else{const float d=cap*.42f;g.setColour(Colour(0xff060606));g.drawLine(cx-d,cy-d+dy+.55f,cx+d,cy+d+dy+.55f,1.7f);g.drawLine(cx-d,cy+d+dy+.55f,cx+d,cy-d+dy+.55f,1.7f);
        g.setColour(ink);g.drawLine(cx-d,cy-d+dy,cx+d,cy+d+dy,1.05f);g.drawLine(cx-d,cy+d+dy,cx+d,cy-d+dy,1.05f);}
    if(focus){g.setColour(Colour(0xffe4c69b));g.drawEllipse(disc(r*1.10f),.8f);}
}

namespace pal {
inline const Colour chassis   {0xff100f0e};
inline const Colour chassis2  {0xff201e1b};
inline const Colour barTop    {0xff393631};
inline const Colour barBot    {0xff201e1b};
inline const Colour plateTop  {0xff2a2c30};
inline const Colour plateBot  {0xff201e1b};
inline const Colour ink       {0xffeee3cc};
inline const Colour inkDim    {0xffb2aa99};
inline const Colour line      {0xff3a3d42};
inline const Colour amber     {0xffe4c69b};
inline const Colour lcdBg     {0xff060a07};
inline const Colour lcdInk    {0xffb9d7a7};
inline const Colour warn      {0xffef6a5b};
inline const Colour vuFaceTop {0xffffe5b4};
inline const Colour vuFaceBot {0xffc69859};
inline const Colour vuInk     {0xff2b2418};
inline const Colour vuRed     {0xffa02a1d};
}

inline juce::Font font(float h, bool bold = false) {
    return juce::Font(juce::FontOptions(h).withStyle(bold ? "Bold" : "Regular"));
}

inline Colour categoryColour(int cat) {
    switch (cat) {
        case CatDynamics: return Colour(0xff3fb0a6);
        case CatTone:     return Colour(0xffe0a634);
        case CatSpace:    return Colour(0xff8f84dc);
        case CatUtility:  return Colour(0xff9aa0a8);
        default:          return Colour(0xff55585d);
    }
}
// Knob cap colour per family, so a glance down the rack tells you what is what.
inline Colour capColour(int cat) {
    switch (cat) {
        case CatDynamics: return Colour(0xff25272b);   // black caps
        case CatSpace:    return Colour(0xffe6dec6);   // cream caps
        default:          return Colour(0xffc9cbce);   // aluminium caps
    }
}
inline Colour pointerColour(int cat) { return cat == CatDynamics ? Colour(0xfff1eee2) : Colour(0xff201e1b); }

inline juce::String knobText(const Knob& k, float norm) {
    const float v = toReal(k, norm);
    switch (k.unit) {
        case Unit::Db:    return juce::String(v > 0.05f ? "+" : "") + juce::String(v, 1) + " dB";
        case Unit::Hz:
            if (juce::String(k.label) == "HPF" && v <= 22.0f) return "Off";
            return v >= 1000.0f ? juce::String(v / 1000.0f, 1) + " kHz" : juce::String((int) std::lround(v)) + " Hz";
        case Unit::Ms:    return v < 10.0f ? juce::String(v, 1) + " ms" : juce::String((int) std::lround(v)) + " ms";
        case Unit::Pct:   return juce::String((int) std::lround(v * 100.0f)) + "%";
        case Unit::Ratio: return juce::String(v, 1) + ":1";
        case Unit::Scalar:return juce::String(v,2);
        case Unit::Sec:   return juce::String(v, 1) + " s";
        case Unit::LfoHz: return juce::String(v, 2) + " Hz";
        case Unit::Pan:   return std::fabs(v) < 0.02f ? juce::String("Center") : juce::String(v < 0 ? "L " : "R ") + juce::String((int) std::lround(std::fabs(v) * 100.0f));
        case Unit::Steps: { auto names = juce::StringArray::fromTokens(k.names ? k.names : "", ",", ""); return names[(int) v]; }
    }
    return {};
}

// Seamless, anisotropic microstructure without the previous repeating lines.
inline const juce::Image& brushedImage() {
    static const juce::Image img=[]{
        constexpr int n=512;juce::Image im(juce::Image::ARGB,n,n,true);
        juce::Image::BitmapData pixels(im,juce::Image::BitmapData::writeOnly);
        auto noise=[](unsigned x,unsigned y){
            unsigned h=x*0x9e3779b9u+y*0x85ebca6bu+0x12345u;
            h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;
            return float(h&65535u)/65535.f-.5f;
        };
        auto stripe=[&](int x,int y,int span){
            const int count=n/span,k=x/span;float t=float(x%span)/float(span);t=t*t*(3.f-2.f*t);
            return noise(unsigned(k),unsigned(y))*(1.f-t)+noise(unsigned((k+1)%count),unsigned(y))*t;
        };
        for(int y=0;y<n;++y)for(int x=0;x<n;++x){
            const float v=.115f*stripe(x,y,64)+.062f*stripe(x,y,8)+.053f*noise(unsigned(x),unsigned(y));
            pixels.setPixelColour(x,y,(v>0?juce::Colours::white:juce::Colours::black).withAlpha(std::abs(v)));
        }
        return im;
    }();
    return img;
}

// Fine peened metal tooth, separate from horizontal brushed fibres. Cached once,
// composed into the static 2x faceplate raster, never on the audio thread.
inline const juce::Image& peenedMetal() {
    static const juce::Image img=[]{
        constexpr int n=256;juce::Image im(juce::Image::ARGB,n,n,true);
        juce::Image::BitmapData data(im,juce::Image::BitmapData::writeOnly);
        juce::Random rng(32671);
        for(int y=0;y<n;++y)for(int x=0;x<n;++x){
            const float v=(rng.nextFloat()+rng.nextFloat()-1.f);
            data.setPixelColour(x,y,(v>=0?juce::Colours::white:juce::Colours::black).withAlpha(std::abs(v)*.10f));
        }
        return im;
    }();
    return img;
}
inline void paintPeened(Graphics& g,juce::Rectangle<float> r,float opacity){
    g.setTiledImageFill(peenedMetal(),0,0,opacity);g.fillRect(r);
}
inline void paintBrushed(Graphics& g, juce::Rectangle<float> r, float opacity = 1.0f) {
    g.setTiledImageFill(brushedImage(), 0, 0, opacity);
    g.fillRect(r);
}

// Deterministic restrained edge patina and handling marks, cached with plates.
inline void paintAnalogWear(Graphics& g,juce::Rectangle<float> r,bool light,int seed,float amount){
    if(r.getWidth()<24||r.getHeight()<30)return;
    juce::Graphics::ScopedSaveState state(g);g.reduceClipRegion(r.toNearestInt());
    juce::Random rng(seed);const auto dark=Colour(0xff17130e),exposed=Colour(0xffded2bc);
    const int count=juce::jlimit(18,180,int(r.getWidth()*r.getHeight()/1050.f));
    for(int i=0;i<count;++i){
        const float x=r.getX()+rng.nextFloat()*r.getWidth(),y=r.getY()+rng.nextFloat()*r.getHeight();
        const float len=1.5f+rng.nextFloat()*9.f,dy=(rng.nextFloat()-.5f)*1.8f;
        g.setColour(dark.withAlpha(amount*(light?.26f:.28f)*(.3f+rng.nextFloat()*.7f)));g.drawLine(x,y,x+len,y+dy,.45f);
        g.setColour(exposed.withAlpha(amount*(light?.35f:.22f)));g.drawLine(x,y+.55f,x+len,y+dy+.55f,.45f);
    }
    for(int side=0;side<4;++side)for(int i=0;i<15;++i){
        const float t=rng.nextFloat(),len=1.1f+rng.nextFloat()*5.f,off=.35f+rng.nextFloat()*1.9f;
        const float x=side<2?r.getX()+t*(r.getWidth()-len):(side==2?r.getX()+off:r.getRight()-off);
        const float y=side<2?(side==0?r.getY()+off:r.getBottom()-off):r.getY()+t*(r.getHeight()-len);
        const float dx=side<2?len:0.f,dy=side<2?0.f:len;
        g.setColour(dark.withAlpha(amount*.23f));g.drawLine(x,y,x+dx,y+dy,1.f);
        g.setColour(exposed.withAlpha(amount*(light?.45f:.32f)));g.drawLine(x+.45f,y-.4f,x+dx+.45f,y+dy-.4f,.55f);
    }
}

// Common physical enclosure: broad convex edge, directional reflected light,
// recessed contact lip. Rendered into the callers' static image caches.
inline void paintHardwarePlate(Graphics& g,juce::Rectangle<float> r,Colour metal,bool brushed,float radius=9.f,float bevel=4.f){
    if(r.getWidth()<=bevel*2||r.getHeight()<=bevel*2)return;
    g.setColour(Colour(0xff080706));g.fillRoundedRectangle(r,radius);
    auto rim=r.reduced(.75f);
    juce::ColourGradient edge(metal.interpolatedWith(Colour(0xffc3c1b6),.46f),rim.getX(),rim.getY(),
        metal.interpolatedWith(Colour(0xff080706),.80f),rim.getRight(),rim.getBottom(),false);
    edge.addColour(.22,metal.interpolatedWith(Colour(0xffc7bbab),.21f));
    edge.addColour(.58,metal.interpolatedWith(Colour(0xff100e0c),.46f));
    g.setGradientFill(edge);g.fillRoundedRectangle(rim,radius-.5f);
    g.setColour(Colour(0xff0b0907).withAlpha(.22f));g.drawRoundedRectangle(rim.reduced(1.9f),radius-1.5f,.65f);
    const auto face=r.reduced(bevel);
    const float rr=juce::jmax(2.f,radius-bevel*.70f);
    // Softly rounded metal shoulder rather than a flat uniform stroke.
    for(int i=3;i>=0;--i){const float q=i*.65f;g.setColour(juce::Colours::black.withAlpha(.10f+.06f*(3-i)));g.fillRoundedRectangle(face.expanded(q+.5f).translated(0,.65f),rr+q);}
    g.setColour(juce::Colours::black.withAlpha(.42f));g.fillRoundedRectangle(face.expanded(.45f),rr+.45f);
    {
        juce::Graphics::ScopedSaveState save(g);
        juce::Path clip;clip.addRoundedRectangle(face.getX(),face.getY(),face.getWidth(),face.getHeight(),rr);g.reduceClipRegion(clip);
        const bool light=metal.getPerceivedBrightness()>.46f;
        juce::ColourGradient body(metal.interpolatedWith(Colour(0xfff8e9d6),light?.23f:.12f),face.getX(),face.getY(),
            metal.interpolatedWith(Colour(0xff080a0a),light?.21f:.32f),face.getRight(),face.getBottom(),false);
        body.addColour(.44,metal);g.setGradientFill(body);g.fillRect(face);
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(light?.17f:.10f),
            face.getX()+face.getWidth()*.22f,face.getY()+face.getHeight()*.14f,juce::Colours::transparentWhite,
            face.getRight(),face.getCentreY(),true));g.fillRect(face);
        if(brushed)paintBrushed(g,face,light?.72f:.62f);else {paintPeened(g,face,.48f);paintBrushed(g,face,.29f);}
        if(r.getWidth()>90&&r.getHeight()>45){paintAnalogWear(g,face,light,739+int(r.getWidth())*13+int(r.getHeight())*7,.48f);
            g.setGradientFill(juce::ColourGradient(Colour(0xffad8156).withAlpha(light?.085f:.045f),face.getX()+1,face.getBottom()-3,juce::Colours::transparentBlack,face.getX()+20,face.getBottom()-28,false));g.fillRect(face);
        }
        // Large reflected softbox and darker return, clipped to the metal.
        g.setGradientFill(juce::ColourGradient(Colour(0xffffe9c7).withAlpha(light?.075f:.035f),face.getX()+face.getWidth()*.18f,face.getY()+face.getHeight()*.18f,juce::Colours::transparentWhite,face.getRight(),face.getBottom(),true));g.fillRect(face);
        g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(light?.09f:.15f),face.getRight(),face.getBottom(),juce::Colours::transparentBlack,face.getX(),face.getCentreY(),true));g.fillRect(face);
        g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(.18f),face.getRight(),face.getCentreY(),juce::Colours::transparentBlack,face.getRight()-7.f,face.getCentreY(),false));g.fillRect(face);
        g.setGradientFill(juce::ColourGradient::vertical(juce::Colours::transparentBlack,face.getBottom()-8.f,
            juce::Colours::black.withAlpha(.28f),face.getBottom()));g.fillRect(face);
    }
    // Directional reflection and occlusion: no uniform bright hairline.
    juce::Path upper;upper.startNewSubPath(rim.getX()+.9f,rim.getBottom()-radius);
    upper.lineTo(rim.getX()+.9f,rim.getY()+radius);
    upper.quadraticTo(rim.getX()+.9f,rim.getY()+.9f,rim.getX()+radius,rim.getY()+.9f);
    upper.lineTo(rim.getRight()-radius,rim.getY()+.9f);
    // Broad directional shoulder and a narrow specular peak. The same light
    // direction is used by the turned cap and recessed hardware fasteners.
    g.setGradientFill(juce::ColourGradient(Colour(0xffe4e0d3).withAlpha(.48f),rim.getX(),rim.getY(),Colour(0xffbdab91).withAlpha(.08f),rim.getRight(),rim.getBottom(),false));
    g.strokePath(upper,juce::PathStrokeType(2.4f,juce::PathStrokeType::curved),juce::AffineTransform::translation(.65f,.65f));
    g.setColour(Colour(0xfff3e6ce).withAlpha(.58f));g.strokePath(upper,juce::PathStrokeType(.85f,juce::PathStrokeType::curved));
    juce::Path lower;lower.startNewSubPath(rim.getRight()-1.f,rim.getY()+radius);
    lower.lineTo(rim.getRight()-1.f,rim.getBottom()-radius);
    lower.quadraticTo(rim.getRight()-1.f,rim.getBottom()-1.f,rim.getRight()-radius,rim.getBottom()-1.f);
    lower.lineTo(rim.getX()+radius,rim.getBottom()-1.f);
    g.setColour(juce::Colours::black.withAlpha(.68f));g.strokePath(lower,juce::PathStrokeType(2.3f,juce::PathStrokeType::curved));
    // A narrow contact seam adds depth without moving any control or slot.
    g.setColour(Colour(0xff070605).withAlpha(.52f));g.drawRoundedRectangle(face.expanded(.9f),rr+.7f,.85f);
    // The recessed inner edge has a small contact shadow, separated from the outer machining.
    g.setGradientFill(juce::ColourGradient(Colour(0xff0b0907).withAlpha(.46f),face.getX(),face.getY(),Colour(0xffded0b8).withAlpha(.18f),face.getRight(),face.getBottom(),false));g.drawRoundedRectangle(face.reduced(.8f),rr,.9f);
    g.setColour(Colour(0xffffefda).withAlpha(.14f));g.drawRoundedRectangle(face,rr,.65f);
}
inline void paintRecessedWindow(Graphics& g,juce::Rectangle<float> r,float radius=7.f){
    g.setColour(juce::Colours::black.withAlpha(.65f));g.fillRoundedRectangle(r.translated(0,1.8f),radius+1);
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff080706),r.getY(),Colour(0xff25211c),r.getBottom()));
    g.fillRoundedRectangle(r,radius);
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff171310),r.getY(),Colour(0xff8b7960),r.getBottom()));
    g.drawRoundedRectangle(r.reduced(.6f),radius,.9f);
    g.setColour(juce::Colours::black.withAlpha(.72f));g.drawRoundedRectangle(r.reduced(2.f),radius-1.f,.75f);
}

// Recessed instrument glass. The finish is painted over live artwork, not
// simulated signal data; only the lens and bezel receive these highlights.
inline void paintRackLens(Graphics& g,juce::Rectangle<float> lens){
    if(lens.getWidth()<8.f||lens.getHeight()<8.f)return;
    juce::Graphics::ScopedSaveState state(g);
    juce::Path clip;clip.addRoundedRectangle(lens,2.f);g.reduceClipRegion(clip);
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff080b0d).withAlpha(.48f),lens.getY(),juce::Colours::transparentBlack,lens.getY()+6.f));
    g.fillRect(lens.withHeight(6.f));
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xffc6dce4).withAlpha(.09f),lens.getY()+2.f,juce::Colours::transparentWhite,lens.getY()+lens.getHeight()*.43f));
    g.fillRoundedRectangle(lens.reduced(1.f),2.f);
    g.setColour(Colour(0xff050708).withAlpha(.66f));g.drawRoundedRectangle(lens.reduced(.8f),2.f,1.4f);
    g.setColour(Colour(0xffc8d4d2).withAlpha(.16f));g.drawHorizontalLine(int(lens.getBottom())-2,lens.getX()+4,lens.getRight()-4);
}
inline void paintStatusLamp(Graphics& g,juce::Rectangle<float> b,bool active,Colour lit,bool hover=false){
    const float r=std::min(b.getWidth(),b.getHeight())*.34f,cx=b.getCentreX(),cy=b.getCentreY();
    auto disk=[&](float rr){return juce::Rectangle<float>(cx-rr,cy-rr,2*rr,2*rr);};
    g.setColour(Colour(0xff151a18));g.fillEllipse(disk(r*1.24f));
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff29342d),cy-r,Colour(0xff88928b),cy+r));g.fillEllipse(disk(r));
    if(active){g.setGradientFill(juce::ColourGradient(lit.withAlpha(.26f),cx,cy,juce::Colours::transparentBlack,cx+r*1.46f,cy,true));g.fillEllipse(disk(r*1.46f));}
    const auto core=active?lit:Colour(0xff3b463b);
    g.setGradientFill(juce::ColourGradient(core.brighter(active?.29f:.08f),cx-r*.24f,cy-r*.33f,core.darker(active?.65f:1.f),cx+r*.73f,cy+r*.65f,true));g.fillEllipse(disk(r*.73f));
    g.setColour(Colour(0xfff2ffe8).withAlpha(active?.54f:.13f));g.fillEllipse(cx-r*.29f,cy-r*.40f,r*.52f,r*.40f);
    if(hover){g.setColour(Colour(0xffc9d0c9).withAlpha(.6f));g.drawEllipse(disk(r*1.14f),.7f);}
}
inline void paintNeutralIndex(Graphics& g,juce::Slider& s,float cx,float cy,float inner,float outer,float a0,float a1,bool light){
    if(!s.getProperties().contains("neutralPosition"))return;
    const float a=a0+(a1-a0)*float(s.getProperties()["neutralPosition"]),sn=std::sin(a),cs=-std::cos(a);
    const auto col=light?Colour(0xff29251d):Colour(0xfff3dbad);
    g.setColour(col);g.drawLine(cx+sn*inner,cy+cs*inner,cx+sn*outer,cy+cs*outer,1.55f);
}

// Smooth metal pushbutton, separate from textured enclosures.
inline void paintRaisedKey(Graphics& g,juce::Rectangle<float> r,Colour body,bool on,bool pressed){
    const float dy=pressed?.4f:1.8f;
    for(int i=3;i>=0;--i){g.setColour(juce::Colours::black.withAlpha(.16f+.09f*(3-i)));g.fillRoundedRectangle(r.expanded(i*.4f).translated(0,dy+i*.5f),6.f+i*.4f);}
    juce::ColourGradient rim(body.interpolatedWith(Colour(0xffd8c19f),.36f),r.getX(),r.getY(),Colour(0xff0a0907),r.getRight(),r.getBottom(),false);
    g.setGradientFill(rim);g.fillRoundedRectangle(r,5.f);
    const auto face=r.reduced(2.1f);
    g.setColour(juce::Colours::black.withAlpha(.46f));g.drawRoundedRectangle(face.expanded(.65f),4.7f,.75f);
    const auto top=on?body.brighter(.13f):body.brighter(.09f);
    g.setGradientFill(juce::ColourGradient::vertical(pressed?body.darker(.18f):top,face.getY(),pressed?top:body.darker(.28f),face.getBottom()));
    g.fillRoundedRectangle(face,4.f);
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xffffead0).withAlpha(on?.10f:.055f),face.getY(),juce::Colours::transparentWhite,face.getCentreY()));g.fillRoundedRectangle(face.withHeight(face.getHeight()*.48f),3.f);
    g.setColour(Colour(0xffffead0).withAlpha(on?.48f:.28f));g.drawHorizontalLine(int(face.getY())+1,face.getX()+4,face.getRight()-4);
    g.setColour(juce::Colours::black.withAlpha(.58f));g.drawHorizontalLine(int(face.getBottom())-1,face.getX()+4,face.getRight()-4);
}
// Original machined cap, drawn once per metal finish at high resolution. Light comes from the upper left.
// Zones from the centre outwards: shallow centre dish, finely brushed concentric face with a soft
// directional gradient and a gentle two-lobe anisotropic sheen, an engraved groove with a lit lower
// lip, a chamfered bevel that carries the strongest directional highlight, and a dark outer edge.
inline const juce::Image& machinedCap(Colour colour) {
    static std::map<juce::uint32,juce::Image> cache;
    const auto key=colour.getARGB();
    if(auto it=cache.find(key);it!=cache.end())return it->second;
    constexpr int n=256;
    juce::Image image(juce::Image::ARGB,n,n,true);
    juce::Image::BitmapData pixels(image,juce::Image::BitmapData::writeOnly);
    const float lightAngle=-1.94f;   // atan2(-1,-1): up and to the left
    const bool darkCap=colour.getPerceivedBrightness()<.25f;
    auto hash=[](int v){unsigned h=(unsigned)v*2654435761u;h^=h>>15;h*=2246822519u;h^=h>>13;return (h&1023u)/1023.f;};
    auto smooth=[](float a,float b,float x){const float t=juce::jlimit(0.f,1.f,(x-a)/(b-a));return t*t*(3-2*t);};
    for(int y=0;y<n;++y)for(int x=0;x<n;++x){
        const float dx=(x+.5f-n*.5f)/(n*.5f),dy=(y+.5f-n*.5f)/(n*.5f);
        const float r=std::sqrt(dx*dx+dy*dy);
        if(r>=1.f)continue;
        const float a=std::atan2(dy,dx),lit=std::cos(a-lightAngle);
        // Face: concentric lathe grain (value noise on radius, strength varies slowly with angle).
        const float ring=hash(int(r*300.f))*.5f+hash(int(r*95.f)+7)*.5f-.5f;
        const float grain=ring*(.085f+.018f*std::cos(2*a-lightAngle*2));
        // Narrow bright anisotropic reflection with a wide dark opposing lobe.
        // Fade the angular response in at the spindle to avoid a hard pinwheel.
        float shine=metal::cap(r,a,.57f).brightness+grain*.65f;
        shine-=.055f*(1.f-smooth(.0f,.13f,r));                              // shallow centre dish
        // Engraved groove at r~.80 with a lit lower lip, then the chamfer.
        const float groove=smooth(.855f,.872f,r)*(1.f-smooth(.881f,.891f,r));
        shine=shine*(1.f-groove)+.38f*groove;
        const float lip=smooth(.891f,.902f,r)*(1.f-smooth(.911f,.921f,r));
        shine=shine*(1.f-lip)+(.80f-.30f*lit)*lip;
        const float bevel=smooth(.895f,.930f,r)*(1.f-smooth(.968f,.98f,r));
        shine=shine*(1.f-bevel)+(.68f+.43f*lit)*bevel;
        const float edge=smooth(.965f,.975f,r);
        shine=shine*(1.f-edge)+(.16f+.10f*juce::jmax(0.f,lit))*edge;
        const float alpha=juce::jlimit(0.f,1.f,(1-r)*n*.5f);
        // Dark caps have no headroom to darken, so they need highlights from a lower threshold to show their form.
        const float pivot=darkCap?.55f:.62f;
        const auto tint=colour.interpolatedWith(shine>pivot?juce::Colours::white:juce::Colours::black,
            shine>pivot?juce::jlimit(0.f,darkCap?.50f:.60f,(shine-pivot)*(darkCap?.85f:1.55f)):juce::jlimit(0.f,darkCap?.40f:.72f,(pivot-shine)*(darkCap?.50f:1.60f)));
        pixels.setPixelColour(x,y,tint.withAlpha(alpha));
    }
    return cache.emplace(key,image).first->second;
}

// Static knob body: soft ground shadow, contact occlusion, dark knurled sidewall with lit flutes,
// rim highlight and the machined cap. Rendered once per cap colour; drawRotarySlider only adds the
// scale marks and the rotating pointer. The image spans +/-1.3 knob radii so the shadow fits.
// Necromancer ReanimateDial's original cap, directly reused at rack size.
// The original PNG remains unchanged; no substitute skull or well.
inline const juce::Image& necroCap(){
    static const auto image=juce::ImageFileFormat::loadFrom(
        SkelliereKnobData::knob_cap_big_png,SkelliereKnobData::knob_cap_big_pngSize);
    return image;
}
inline bool necromancerArtworkReady(){
    return necroCap().isValid()&&necroCap().getWidth()==256&&necroCap().getHeight()==256;
}
// Signature: stationary machined-metal reflection and rotating original engraving.
inline const juce::Image& litNecroCap(){
    static const auto image=[]{
        const auto& src=necroCap();if(!src.isValid())return juce::Image{};
        juce::Image im(juce::Image::ARGB,src.getWidth(),src.getHeight(),true);
        juce::Image::BitmapData pixels(im,juce::Image::BitmapData::writeOnly);
        const float centre=im.getWidth()*.5f;
        for(int y=0;y<im.getHeight();++y)for(int x=0;x<im.getWidth();++x){
            const float dx=(x+.5f-centre)/centre,dy=(y+.5f-centre)/centre;
            const float rad=std::sqrt(dx*dx+dy*dy),angle=std::atan2(dy,dx);
            const auto outer=src.getPixelAt(x,y);
            if(rad>=1.f)continue;
            const float lum=outer.getFloatRed()*.30f+outer.getFloatGreen()*.59f+outer.getFloatBlue()*.11f;
            // The source perimeter contains partial-alpha ring detail. Render the
            // circular metal rim with continuous coverage to avoid a dotted edge.
            const float source=.57f+(lum-.57f)*metal::smooth(.43f,.59f,rad)*(1.f-metal::smooth(.80f,.93f,rad))*.36f;
            const float v=metal::cap(rad,angle,source).brightness;
            pixels.setPixelColour(x,y,juce::Colour::fromFloatRGBA(metal::sat(v*1.09f),
                metal::sat(v*1.025f),metal::sat(v*.91f),metal::sat((.995f-rad)*centre+.5f)));
        }
        return im;
    }();
    return image;
}
inline const juce::Image& necroEngraving(bool highlight=false){
    static const auto image=[]{
        const auto& src=necroCap();if(!src.isValid())return juce::Image{};
        juce::Image im(juce::Image::ARGB,src.getWidth(),src.getHeight(),true);
        juce::Image::BitmapData pixels(im,juce::Image::BitmapData::writeOnly);
        const float centre=im.getWidth()*.5f;
        for(int y=0;y<im.getHeight();++y)for(int x=0;x<im.getWidth();++x){
            const float dx=(x+.5f-centre)/centre,dy=(y+.5f-centre)/centre;
            const float rad=std::sqrt(dx*dx+dy*dy);
            if(rad>=.46f)continue;
            const float scale=metal::engravingScale(rad);
            const float sx=centre+(x+.5f-centre)*scale-.5f,sy=centre+(y+.5f-centre)*scale-.5f;
            const int ix=juce::jlimit(0,im.getWidth()-2,int(std::floor(sx))),iy=juce::jlimit(0,im.getHeight()-2,int(std::floor(sy)));
            const float fx=sx-ix,fy=sy-iy;
            const float a0=src.getPixelAt(ix,iy).getFloatAlpha()*(1.f-fx)+src.getPixelAt(ix+1,iy).getFloatAlpha()*fx;
            const float a1=src.getPixelAt(ix,iy+1).getFloatAlpha()*(1.f-fx)+src.getPixelAt(ix+1,iy+1).getFloatAlpha()*fx;
            const float mark=metal::engravingWeight(rad,a0*(1.f-fy)+a1*fy);
            pixels.setPixelColour(x,y,Colour(0xff33291f).interpolatedWith(Colour(0xff120f0c),mark).withAlpha(mark*.96f));
        }
        return im;
    }();
    if(highlight){
        static const auto lip=[] {
            auto im=necroEngraving(false).createCopy();
            if(!im.isValid())return im;
            juce::Image::BitmapData pixels(im,juce::Image::BitmapData::readWrite);
            for(int y=0;y<im.getHeight();++y)for(int x=0;x<im.getWidth();++x){
                const float a=pixels.getPixelColour(x,y).getFloatAlpha();
                pixels.setPixelColour(x,y,Colour(0xffffe9c5).withAlpha(a*.70f));
            }
            return im;
        }();
        return lip;
    }
    return image;
}
// Preserve original ReanimateDial rotation and unmodified Silver asset.
inline void paintNecromancerCap(Graphics& g,float cx,float cy,float radius,float p,bool silver,Colour tint=juce::Colours::transparentBlack){
    juce::Graphics::ScopedSaveState save(g);g.setOpacity(1.f);
    const juce::Rectangle<float> dest(cx-radius,cy-radius,2*radius,2*radius);
    if(!necroCap().isValid()){g.drawImage(machinedCap(Colour(0xffb4aea4)),dest);return;}
    if(!silver){
        g.drawImage(litNecroCap(),dest);
        if(tint.getAlpha()>0){
            juce::Graphics::ScopedSaveState tinted(g);juce::Path face;face.addEllipse(dest.reduced(radius*.035f));g.reduceClipRegion(face);
            g.setGradientFill(juce::ColourGradient(tint.withAlpha(.66f),dest.getX(),dest.getY(),tint.darker(.7f).withAlpha(.79f),dest.getRight(),dest.getBottom(),false));g.fillEllipse(dest.reduced(radius*.035f));
        }
    }
    const auto rotation=juce::AffineTransform::rotation(p*juce::MathConstants<float>::pi*1.5f-1.18f,cx,cy);
    if(!silver){
        // Fixed light catches the lower lip of the rotating original mark.
        juce::Graphics::ScopedSaveState lip(g);
        g.addTransform(rotation.translated(.38f,.48f));g.drawImage(necroEngraving(true),dest);
    }
    g.addTransform(rotation);g.drawImage(silver?necroCap():necroEngraving(),dest);
}
// Only the physical thickness and contact shadow of the metal knob itself.
// There is no black dial-well image, surrounding ring or rune field.
// Cache the sidewall and engraved cutout's backing on the UI thread.
inline const juce::Image& capMount(){
    static const juce::Image cached=[]{
        constexpr int n=384;constexpr float c=192.f,rad=132.f;
        juce::Image im(juce::Image::ARGB,n,n,true);Graphics g(im);
        for(int i=14;i>=0;--i){
            const float rr=rad*.96f+float(i)*1.25f;
            g.setColour(juce::Colours::black.withAlpha(i>7?.018f:.055f));
            g.fillEllipse(c-rr+5.f,c-rr+12.f,2*rr,2*rr);
        }
        g.setColour(juce::Colours::black.withAlpha(.65f));g.fillEllipse(c-rad*.98f+3.f,c-rad*.98f+10.f,rad*1.96f,rad*1.96f);
        // Sidewall sits underneath the face; its lower edge alone is visible.
        juce::ColourGradient side(Colour(0xffb6a18a),c-rad,c-rad,
            Colour(0xff100e0c),c+rad,c+rad,false);
        side.addColour(.38,Colour(0xff71624f));side.addColour(.74,Colour(0xff251e17));
        g.setGradientFill(side);
        g.fillEllipse(c-rad*.985f,c-rad*.985f+15.f,rad*1.97f,rad*1.97f);
        g.setColour(juce::Colours::black.withAlpha(.46f));g.drawEllipse(c-rad*.982f,c-rad*.982f+7.f,rad*1.964f,rad*1.964f,1.3f);
        // Fluting on the exposed lower sidewall, not an added outer ring.
        for(int i=0;i<46;++i){const float a=.25f+float(i)*2.64f/45.f;
            const float x=c+std::cos(a)*rad*.968f,y=c+std::sin(a)*rad*.968f;
            g.setColour(Colour(0xffc4ac88).withAlpha(.29f));g.drawLine(x,y+5.f,x,y+15.f,.9f);
        }
        // The PNG skull is an alpha cutout. This backing is strictly inside
        // the original metal cap and makes its engraved mark legible.
        g.setColour(Colour(0xff080706));g.fillEllipse(c-rad*.91f,c-rad*.91f,rad*1.82f,rad*1.82f);
        return im;
    }();
    return cached;
}

inline void paintMonogram(Graphics& g,juce::Rectangle<float> r,Colour ink) {
    const float x=r.getX(),y=r.getY(),w=r.getWidth(),h=r.getHeight();
    juce::Path shield;shield.startNewSubPath(x+w*.5f,y);
    shield.lineTo(x+w*.91f,y+h*.16f);shield.lineTo(x+w*.91f,y+h*.82f);
    shield.lineTo(x+w*.5f,y+h);shield.lineTo(x+w*.09f,y+h*.82f);shield.lineTo(x+w*.09f,y+h*.16f);shield.closeSubPath();
    g.setColour(ink.withAlpha(.09f));g.fillPath(shield);
    g.setColour(ink.withAlpha(.35f));g.strokePath(shield,juce::PathStrokeType(2.4f),juce::AffineTransform::translation(.45f,.65f));
    g.setColour(ink);g.strokePath(shield,juce::PathStrokeType(1.25f));
    juce::Path mark;mark.startNewSubPath(x+w*.68f,y+h*.22f);
    mark.lineTo(x+w*.36f,y+h*.16f);mark.lineTo(x+w*.36f,y+h*.45f);
    mark.lineTo(x+w*.64f,y+h*.58f);mark.lineTo(x+w*.64f,y+h*.83f);
    mark.lineTo(x+w*.31f,y+h*.71f);
    g.strokePath(mark,juce::PathStrokeType(std::max(1.5f,w*.13f),juce::PathStrokeType::mitered));
}

inline void paintScrew(Graphics& g, float cx, float cy, float r, float turn) {
    g.setColour(juce::Colours::black.withAlpha(.60f));
    g.fillEllipse(cx-r-1.1f,cy-r+.65f,2*r+2.2f,2*r+2.2f);
    g.setGradientFill(juce::ColourGradient(Colour(0xff0a0908),cx-r,cy-r,Colour(0xffb7a98f),cx+r,cy+r,false));g.fillEllipse(cx-r-1.2f,cy-r-1.2f,2*r+2.4f,2*r+2.4f);
    juce::ColourGradient head(Colour(0xffe9d7b7),cx-r*.43f,cy-r*.65f,Colour(0xff29241d),cx+r*.82f,cy+r*.85f,true);
    head.addColour(.24,Colour(0xffe9d9bc));head.addColour(.52,Colour(0xffa8977e));head.addColour(.84,Colour(0xff4a4135));
    g.setGradientFill(head);g.fillEllipse(cx-r,cy-r,2*r,2*r);
    g.setColour(Colour(0xff26211a));g.drawEllipse(cx-r,cy-r,2*r,2*r,.6f);
    juce::Path rim;rim.addCentredArc(cx,cy,r-.45f,r-.45f,0.f,-1.45f,.8f,true);
    g.setColour(Colour(0xffffe8c4).withAlpha(.82f));g.strokePath(rim,juce::PathStrokeType(.75f));
    const float arm=r*.58f,half=r*.15f;
    juce::Path cross;cross.startNewSubPath(-half,-arm);cross.lineTo(half,-arm);
    cross.lineTo(half,-half);cross.lineTo(arm,-half);cross.lineTo(arm,half);
    cross.lineTo(half,half);cross.lineTo(half,arm);cross.lineTo(-half,arm);
    cross.lineTo(-half,half);cross.lineTo(-arm,half);cross.lineTo(-arm,-half);
    cross.lineTo(-half,-half);cross.closeSubPath();
    const auto tr=juce::AffineTransform::rotation(turn).translated(cx,cy);
    g.setColour(Colour(0xffffdcb1).withAlpha(.68f));g.fillPath(cross,tr.translated(.35f,.45f));
    g.setColour(Colour(0xff201b15));g.fillPath(cross,tr);
    g.setColour(Colour(0xff080706).withAlpha(.65f));g.strokePath(cross,juce::PathStrokeType(.45f),tr);
    g.setColour(Colour(0xfffff0d8).withAlpha(.31f));g.fillEllipse(cx-r*.52f,cy-r*.60f,r*.44f,r*.25f);
}

// The needle meter used by the compressor, de-esser and limiter. value is gain reduction in dB (0 to 20).
enum class MeterLayer { all, plate, needle };
inline void paintLampGlass(Graphics& g,juce::Rectangle<float> face){
    // Static faceplate only: a continuous rounded-distance field models the lens shadow.
    const int w=juce::jmax(2,juce::roundToInt(face.getWidth()*2.f)),h=juce::jmax(2,juce::roundToInt(face.getHeight()*2.f));
    juce::Image lens(juce::Image::ARGB,w,h,true,juce::SoftwareImageType());
    { juce::Image::BitmapData pixels(lens,juce::Image::BitmapData::writeOnly);
    const float fw=w*.5f,fh=h*.5f,r=juce::jmin(35.f,fw,fh);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        const float px=x+.5f-fw,py=y+.5f-fh,qx=std::abs(px)-(fw-r),qy=std::abs(py)-(fh-r);
        const float d=r-std::sqrt(std::max(0.f,qx)*std::max(0.f,qx)+std::max(0.f,qy)*std::max(0.f,qy))-std::min(0.f,std::max(qx,qy));
        if(d<-.5f)continue;
        const float u=px/fw,v=py/fh;
        const float edge=std::exp(-std::max(0.f,d)/(5.f+4.f*(1.f-v)));
        const float pool=std::exp(-1.4f*u*u-1.7f*(v-.24f)*(v-.24f));
        const float top=std::exp(-std::max(0.f,d)*.12f)*std::max(0.f,-v);
        const float shade=metal::sat(.54f+.46f*pool-.76f*edge-.58f*top);
        // Curved lower return catches the warm lamp above the dark gasket.
        const float returnLight=std::exp(-std::pow((d-5.f)/3.2f,2.f))*metal::smooth(.05f,.85f,v)*.57f;
        const auto paper=Colour(0xff7c431b).interpolatedWith(Colour(0xffffe6b5),shade);
        pixels.setPixelColour(x,y,paper.interpolatedWith(Colour(0xffffdb98),returnLight).withAlpha(metal::sat(d+.5f)));
    }
    } // commit writable bitmap before using it as a source image
    juce::Graphics::ScopedSaveState save(g);
    g.setOpacity(1.f); // image blits must not inherit a preceding shadow colour
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);g.drawImage(lens,face);
}
inline void paintVU(Graphics& g, juce::Rectangle<float> r, float value, bool outputPeak=false, MeterLayer layer=MeterLayer::all) {
    const auto inner=r.reduced(7);
    const auto face=inner.reduced(2.4f);
    if(layer!=MeterLayer::needle){
    g.setColour(juce::Colours::black.withAlpha(.78f));g.fillRoundedRectangle(r.expanded(.7f).translated(1,3.4f),10);
    juce::ColourGradient bezel(Colour(0xff8b7960),r.getX(),r.getY(),Colour(0xff151310),r.getRight(),r.getBottom(),false);
    bezel.addColour(.16,Colour(0xff554c41));bezel.addColour(.40,Colour(0xff29251f));bezel.addColour(.76,Colour(0xff12100d));g.setGradientFill(bezel);
    g.fillRoundedRectangle(r,9);                                              // dark machined housing
    // Wide bevel with a bright lower return, like a cast meter housing.
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff130f0b),r.getY(),Colour(0xff827360),r.getBottom()));g.drawRoundedRectangle(r.reduced(3.1f),7.f,2.4f);
    // A single physical lens surround rather than stacked outlines.
    g.setGradientFill(juce::ColourGradient(Colour(0xffb4a18a),r.getX(),r.getY(),Colour(0xff41372b),r.getRight(),r.getBottom(),false));g.drawRoundedRectangle(r.reduced(.9f),8,1.5f);
    
    g.setColour(Colour(0xff0b0a09));g.fillRoundedRectangle(inner,11);          // recess
    g.setColour(juce::Colours::white.withAlpha(.10f));                       // lit lower lip of the recess
    g.drawHorizontalLine(int(inner.getBottom())-1,inner.getX()+6,inner.getRight()-6);
    for(int i=0;i<4;++i)                                                      // bezel fasteners
        paintScrew(g,i%2?r.getRight()-6.7f:r.getX()+6.7f,i<2?r.getY()+6.7f:r.getBottom()-6.7f,4.3f,.7f*i);
    paintLampGlass(g,face);
    g.setColour(Colour(0xff38200f));g.drawRoundedRectangle(face,17.5f,1.4f);
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff51331c),face.getY(),Colour(0xffffe7b3),face.getBottom()));g.drawRoundedRectangle(face.reduced(1.4f),16.f,1.1f);
    }


    juce::Graphics::ScopedSaveState save(g);
    {   juce::Path clipFace;clipFace.addRoundedRectangle(face.getX(),face.getY(),face.getWidth(),face.getHeight(),17.5f);
        g.reduceClipRegion(clipFace);   }
    // The meter is much wider than it is tall. Fit the arc in both axes,
    // keeping its full scale, labels and hub inside the actual face.
    const float cx=face.getCentreX(),cy=face.getBottom()+1.f;
    const float sc = face.getWidth() / 103.0f;
    const float sy = juce::jmax(0.1f, (face.getHeight() - 19.f) / 57.f);
    const float labelSize=juce::jlimit(10.f,11.8f,8.f*sc);
    auto pt = [&](float rad, float v) {
        const float a = juce::degreesToRadians(-53.0f + v * 5.3f);
        return juce::Point<float>(cx + rad * sc * std::sin(a), cy - rad * sy * std::cos(a));
    };
    const float redStart=outputPeak?20.f*20.f/24.f:12.f;
    if(layer!=MeterLayer::needle){
    auto tick=[&](float v,int label,bool major){
        g.setColour(v>=redStart?pal::vuRed:pal::vuInk);
        g.drawLine(juce::Line<float>(pt(57.f,v),pt(major?49.f:53.f,v)),major?1.4f:.9f);
        if(major){
            g.setFont(font(labelSize+1.f,true));
            g.drawText((label>0&&outputPeak?"+":"")+juce::String(label),
                juce::Rectangle<float>(0,0,24,13).withCentre(pt(41.f,v)),juce::Justification::centred,false);
        }
    };
    if(outputPeak)for(int db=-20;db<=4;++db)tick((db+20.f)*20.f/24.f,db,db%4==0);
    else for(int db=0;db<=20;++db)tick(float(db),db,db%4==0);
    juce::Path arc;
    arc.startNewSubPath(pt(57.f,0.f));
    for(float v=.5f;v<redStart;v+=.5f)arc.lineTo(pt(57.f,v));
    arc.lineTo(pt(57.f,redStart));
    g.setColour(pal::vuInk);g.strokePath(arc,juce::PathStrokeType(1.1f));
    juce::Path red;red.startNewSubPath(pt(57.f,redStart));
    for(float v=redStart+.5f;v<20.f;v+=.5f)red.lineTo(pt(57.f,v));
    red.lineTo(pt(57.f,20.f));
    g.setColour(pal::vuRed); g.strokePath(red, juce::PathStrokeType(1.25f));
    g.setColour(pal::vuInk); g.setFont(font(labelSize, true));
    auto legend=face.reduced(9.f,0.f).removeFromBottom(15.f);
    g.drawText(outputPeak?"PEAK dBFS":"GR dB",legend.withTrimmedRight(44),juce::Justification::centred,false);
    }
    if(layer==MeterLayer::plate)return;
    g.setColour(pal::vuInk);g.setFont(font(10.f,false));
    auto legend=face.reduced(9.f,0.f).removeFromBottom(15.f);
    g.drawText(outputPeak?(value<=-59.f?juce::String("-inf"):juce::String(value,1)+" dBFS"):
        juce::String(value<.05f?0.f:-value,1)+" dB",legend,juce::Justification::centredRight,false);

    const float v=juce::jlimit(0.f,20.f,outputPeak?(value+20.f)*20.f/24.f:value);
    const auto tip=pt(55.0f, v);
    // The spindle is behind the lower meter trim. Keep the printed legend
    // clear by clipping the visible needle at the mechanical aperture.
    const auto pivot=juce::Point<float>(cx,cy);
    const float cut=juce::jlimit(0.f,1.f,(cy-(legend.getY()-2.f))/juce::jmax(.01f,cy-tip.y));
    const auto root=pivot+(tip-pivot)*cut;
    g.setColour(juce::Colours::black.withAlpha(.22f));
    g.drawLine(juce::Line<float>(root+juce::Point<float>(1.2f,1.2f),tip+juce::Point<float>(1.2f,1.2f)),1.3f);
    g.setColour(pal::vuRed);g.drawLine(juce::Line<float>(root,tip),1.65f);
    g.setColour(Colour(0xffe4a071).withAlpha(.65f));
    g.drawLine(juce::Line<float>(root+juce::Point<float>(.35f,0),tip+juce::Point<float>(.35f,0)),.45f);
    // Curved lens reflection: a soft band whose lower edge bows downward, rather than a flat rectangle.
    juce::Path glass;
    glass.startNewSubPath(face.getX(), face.getY());
    glass.lineTo(face.getRight(), face.getY());
    glass.lineTo(face.getRight(),face.getY()+face.getHeight()*.15f);
    glass.quadraticTo(face.getCentreX(),face.getY()+face.getHeight()*.25f,face.getX(),face.getY()+face.getHeight()*.15f);
    glass.closeSubPath();
    g.setGradientFill(juce::ColourGradient::vertical(juce::Colours::white.withAlpha(.16f),face.getY(),juce::Colours::transparentWhite,face.getY()+face.getHeight()*.24f));
    g.fillPath(glass);
    g.setGradientFill(juce::ColourGradient::vertical(juce::Colours::transparentWhite,face.getBottom()-9.f,Colour(0xffffe3ad).withAlpha(.46f),face.getBottom()));g.fillRoundedRectangle(face.withY(face.getBottom()-9.f).withHeight(9.f),3.f);
    g.setColour(Colour(0xffffeac1).withAlpha(.25f));g.drawRoundedRectangle(face.reduced(1.f),16.f,.65f);
}

class SkellierLook final : public juce::LookAndFeel_V4 {
public:
    SkellierLook() {
        setColour(juce::ResizableWindow::backgroundColourId, pal::chassis);
        setColour(juce::TextButton::textColourOffId, pal::ink);
        setColour(juce::TextButton::textColourOnId, pal::amber);
        setColour(juce::Label::textColourId, pal::ink);
        setColour(juce::ComboBox::backgroundColourId, Colour(0xff0d0e10));
        setColour(juce::ComboBox::outlineColourId, Colour(0xff000000));
        setColour(juce::ComboBox::textColourId, pal::ink);
        setColour(juce::ComboBox::arrowColourId, pal::amber);
        setColour(juce::PopupMenu::backgroundColourId, Colour(0xff201e1b));
        setColour(juce::PopupMenu::textColourId, pal::ink);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, pal::amber);
        setColour(juce::PopupMenu::highlightedTextColourId, Colour(0xff1d1704));
        setColour(juce::TextEditor::backgroundColourId, Colour(0xff171512));
        setColour(juce::TextEditor::textColourId, pal::ink);
        setColour(juce::TextEditor::outlineColourId, Colour(0xff000000));
        setColour(juce::TextEditor::focusedOutlineColourId, pal::amber);
        setColour(juce::CaretComponent::caretColourId, pal::amber);
        setColour(juce::TextEditor::highlightColourId, Colour(0xff615039));
        setColour(juce::TextEditor::highlightedTextColourId, pal::ink);
        setColour(juce::DirectoryContentsDisplayComponent::textColourId, pal::ink);
        setColour(juce::DirectoryContentsDisplayComponent::highlightColourId, Colour(0xff4b4031));
        setColour(juce::DirectoryContentsDisplayComponent::highlightedTextColourId, pal::ink);
        setColour(juce::ListBox::backgroundColourId, Colour(0xff1b1916));
        setColour(juce::ScrollBar::thumbColourId, Colour(0xff5b5e64));
        setColour(juce::ScrollBar::backgroundColourId, Colour(0xff0c0d0e));
    }

    void drawFileBrowserRow(Graphics& g,int w,int h,const juce::File&,const juce::String& name,juce::Image* icon,
        const juce::String& size,const juce::String& date,bool directory,bool selected,int,juce::DirectoryContentsDisplayComponent&) override {
        if(selected){g.setColour(Colour(0xff4b4031));g.fillAll();}
        if(icon&&icon->isValid())g.drawImageWithin(*icon,3,2,24,h-4,juce::RectanglePlacement::centred|juce::RectanglePlacement::onlyReduceInSize,false);
        else if(auto* image=directory?getDefaultFolderImage():getDefaultDocumentFileImage())image->drawWithin(g,juce::Rectangle<float>(3.f,2.f,24.f,float(h-4)),juce::RectanglePlacement::centred,1.f);
        const int end=(!directory&&w>450)?int(w*.66f):w-6;
        g.setColour(pal::ink);g.setFont(font(13.f));g.drawFittedText(name,32,0,juce::jmax(1,end-34),h,juce::Justification::centredLeft,1);
        if(!directory&&w>450){const int split=int(w*.79f);g.setColour(Colour(0xffb1a48e));g.setFont(font(10.5f));
            g.drawFittedText(size,end,0,juce::jmax(1,split-end-5),h,juce::Justification::centredRight,1);
            g.drawFittedText(date,split,0,juce::jmax(1,w-split-6),h,juce::Justification::centredRight,1);}
    }
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return font(13.0f, true); }
    juce::Font getComboBoxFont(juce::ComboBox& box) override { return font(box.getProperties().contains("rackPresetMenu")?15.0f:17.0f); }
    void positionComboBoxText(juce::ComboBox& box,juce::Label& label) override {
        const auto labelFont=getComboBoxFont(box);
        // Long user preset names should remain a single readable line, not
        // split into two tiny rows in the main rack header.
        const int height=box.getProperties().contains("rackPresetMenu")?juce::jmin(juce::jmax(1,box.getHeight()-2),juce::roundToInt(labelFont.getHeight())+2):juce::jmax(1,box.getHeight()-2);
        label.setBounds(6,(box.getHeight()-height)/2,juce::jmax(1,box.getWidth()-28),height);
        label.setFont(labelFont);label.setMinimumHorizontalScale(.85f);label.setJustificationType(juce::Justification::centred);
    }
    void drawComboBoxTextWhenNothingSelected(Graphics& g,juce::ComboBox& box,juce::Label& label) override {
        if(!box.getProperties().contains("rackPresetMenu")){juce::LookAndFeel_V4::drawComboBoxTextWhenNothingSelected(g,box,label);return;}
        // JUCE draws the placeholder on the parent ComboBox graphics, not the
        // label graphics. Use parent-relative bounds so Custom Rack sits on
        // the same baseline and horizontal centre as a selected preset.
        g.setColour(box.findColour(juce::ComboBox::textColourId).withMultipliedAlpha(.78f));
        g.setFont(getLabelFont(label));
        g.drawFittedText(box.getTextWhenNothingSelected(),getLabelBorderSize(label).subtractedFrom(label.getBounds()),label.getJustificationType(),1,label.getMinimumHorizontalScale());
    }
    juce::PopupMenu::Options getOptionsForComboBoxPopupMenu(juce::ComboBox& box,juce::Label& label) override {
        auto options=juce::LookAndFeel_V4::getOptionsForComboBoxPopupMenu(box,label);
        // Keep the main menu inside the editor rather than opening a separate desktop peer.
        if(box.getProperties().contains("rackPresetMenu")){
            if(auto* parent=box.getParentComponent()){
                const int width=std::max(240,box.getWidth());
                // Open beneath the header selector, not in the vertical middle of the rack.
                const auto anchor=parent->localAreaToGlobal(juce::Rectangle<int>(box.getBounds().getCentreX()-width/2,box.getBottom()+4,width,1));
                return options.withParentComponent(parent).withTargetScreenArea(anchor).withMinimumWidth(width).withStandardItemHeight(27).withMinimumNumColumns(1).withMaximumNumColumns(1).withItemThatMustBeVisible(0);
            }
        }
        return options;
    }
    static bool rackMenu(const juce::PopupMenu::Options& options){
        const auto* target=options.getTargetComponent();
        return target&&target->getProperties().contains("rackPresetMenu");
    }
    // The three-column engraved frame needs its own gutter, especially at the
    // bottom. Submenus retain JUCE's compact spacing.
    int getPopupMenuBorderSizeWithOptions(const juce::PopupMenu::Options& options) override {
        return rackMenu(options)?10:juce::LookAndFeel_V4::getPopupMenuBorderSizeWithOptions(options);
    }
    juce::Font getPopupMenuFont() override { return font(14.0f); }
    void getIdealPopupMenuItemSize(const juce::String& name,bool separator,int standardHeight,int& w,int& h) override {
        juce::LookAndFeel_V4::getIdealPopupMenuItemSize(name,separator,standardHeight,w,h);
        if(!separator){h=juce::jmax(h,25);w=juce::jmax(w,158);}
    }
    void getIdealPopupMenuItemSizeWithOptions(const juce::String& name,bool separator,int height,int& w,int& h,const juce::PopupMenu::Options& options) override {
        getIdealPopupMenuItemSize(name,separator,height,w,h);
        if(rackMenu(options)&&!separator){h=27;w=216;}
    }
    void drawPopupMenuItemWithOptions(Graphics& g,const juce::Rectangle<int>& area,bool highlighted,const juce::PopupMenu::Item& item,const juce::PopupMenu::Options& options) override {
        if(!rackMenu(options)){juce::LookAndFeel_V4::drawPopupMenuItemWithOptions(g,area,highlighted,item,options);return;}
        auto r=area.toFloat().reduced(8.f,1.f);
        if(item.isSeparator){g.setColour(Colour(0xff867159));g.drawHorizontalLine(area.getCentreY(),r.getX()+8,r.getRight()-8);return;}
        const bool selected=item.isTicked,action=item.itemID>=1000||item.subMenu!=nullptr;
        if(highlighted||selected){g.setGradientFill(juce::ColourGradient::vertical(Colour(highlighted?0xff514637:0xff423b2e),r.getY(),Colour(0xff26231d),r.getBottom()));g.fillRoundedRectangle(r,3.f);g.setColour(Colour(0xffb19a70));g.drawRoundedRectangle(r.reduced(.5f),3.f,.6f);}
        g.setColour(Colour(item.isEnabled?0xffe5dac5:0xff8f8471));g.setFont(font(action?12.5f:13.5f,selected));
        g.drawFittedText(item.text,r.withTrimmedLeft(8).withTrimmedRight(item.subMenu?19.f:5.f).toNearestInt(),juce::Justification::centredLeft,1);
        if(item.subMenu){const float x=r.getRight()-11.f,y=r.getCentreY();juce::Path arrow;arrow.startNewSubPath(x-3,y-4);arrow.lineTo(x+1,y);arrow.lineTo(x-3,y+4);g.strokePath(arrow,juce::PathStrokeType(1.2f));}
        if(item.itemID>=8&&item.itemID<=21){g.setColour(Colour(0xffb4a07c).withAlpha(.20f));g.drawHorizontalLine(int(r.getBottom()),r.getX()+16,r.getRight()-5);}
    }
    void drawPopupMenuBackground(Graphics& g,int w,int h) override {
        g.fillAll(Colour(0xff181715));g.setColour(Colour(0xff93836c));g.drawRect(0,0,w,h,1);g.setColour(Colour(0xff302b24));g.drawRect(2,2,w-4,h-4,1);
    }
    void drawPopupMenuBackgroundWithOptions(Graphics& g,int w,int h,const juce::PopupMenu::Options& options) override {
        if(!rackMenu(options)){drawPopupMenuBackground(g,w,h);return;}
        const auto r=juce::Rectangle<float>(0,0,float(w),float(h));g.fillAll(Colour(0xff151310));
        // Smoked vellum, bronze rolled edges and aged engraved border.
        g.setGradientFill(juce::ColourGradient(Colour(0xff37342e),w*.46f,h*.36f,Colour(0xff1c1a17),w*.98f,h*.95f,true));g.fillRoundedRectangle(r.reduced(4),4);
        // Subtle folded vellum surfaces, not a flat yellow pop-up.
        for(int page=0;page<3;++page){const float x=w*page/3.f,pw=w/3.f;auto paper=juce::Rectangle<float>(x+5,6,pw-10,float(h-12));
            juce::ColourGradient fold(Colour(0xff1b1712).withAlpha(.42f),paper.getX(),0,Colour(0xff140f0b).withAlpha(.46f),paper.getRight(),0,false);
            fold.addColour(.12,Colour(0xffbea57b).withAlpha(.065f));fold.addColour(.50,Colour(0xffc4ad85).withAlpha(.045f));fold.addColour(.87,Colour(0xffb9a17c).withAlpha(.07f));
            g.setGradientFill(fold);g.fillRect(paper);}
        juce::Random grain(0x534b454c);for(int i=0;i<w*h/16;++i){const float x=5+grain.nextFloat()*std::max(1,w-10),y=5+grain.nextFloat()*std::max(1,h-10);g.setColour(Colour(i%2?0xffd2bc91:0xff15120e).withAlpha(grain.nextFloat()*.075f));g.fillRect(x,y,1.5f,.6f);}
        for(int edge:{0,1}){auto lip=juce::Rectangle<float>(6.f,edge?float(h-6):1.f,float(w-12),5.f);juce::ColourGradient metal(Colour(0xffb19a75),0,lip.getY(),Colour(0xff2c251c),0,lip.getBottom(),false);metal.addColour(.45,Colour(0xffd2b98b));g.setGradientFill(metal);g.fillRoundedRectangle(lip,2.5f);}
        for(float x:{w/3.f,2*w/3.f}){g.setColour(Colour(0xff18140f).withAlpha(.65f));g.drawVerticalLine(int(x),7,float(h-7));g.setColour(Colour(0xffc5ad80).withAlpha(.30f));g.drawVerticalLine(int(x)+1,7,float(h-7));}
        // Hand-drawn bone seals occupy the unused lower lead/adlib space.
        if(h>285)for(int col=0;col<2;++col){
            const float x=w*(col+.5f)/3.f,y=h-45.f;const auto bone=Colour(0xffc7b38c).withAlpha(.59f);g.setColour(bone);g.drawEllipse(x-24,y-24,48,48,.8f);g.drawEllipse(x-21,y-21,42,42,.6f);
            juce::Path skull;skull.startNewSubPath(x-9,y+1);skull.cubicTo(x-17,y-19,x+17,y-19,x+9,y+1);skull.lineTo(x+6,y+5);skull.lineTo(x+6,y+12);skull.lineTo(x-6,y+12);skull.lineTo(x-6,y+5);skull.closeSubPath();g.strokePath(skull,juce::PathStrokeType(1.2f));
            g.fillEllipse(x-8,y-5,6,5);g.fillEllipse(x+2,y-5,6,5);juce::Path nose;nose.addTriangle(x,y,x-2,y+4,x+2,y+4);g.fillPath(nose);
            for(int i=-1;i<=1;++i)g.drawVerticalLine(int(x+3*i),y+7,y+12);g.drawLine(x-44,y,x-27,y,.8f);g.drawLine(x+27,y,x+44,y,.8f);
            // Symmetric carved filigree; keep ornament away from preset rows.
            for(int dir:{-1,1}){juce::Path curl;curl.startNewSubPath(x+dir*24,y-9);curl.cubicTo(x+dir*51,y-32,x+dir*67,y-3,x+dir*48,y-2);curl.cubicTo(x+dir*34,y-2,x+dir*41,y+14,x+dir*57,y+9);g.strokePath(curl,juce::PathStrokeType(.85f));}
            g.setColour(bone);
            for(int dir:{-1,1}){float bx=x+dir*33;g.drawLine(bx-4,y-4,bx+4,y+4,1.8f);g.fillEllipse(bx-6,y-6,4,4);g.fillEllipse(bx+2,y+2,4,4);}
        }
        for(int side:{0,1}){const float x=side?float(w-5):5.f;auto roll=juce::Rectangle<float>(x-3,8,6,float(h-16));juce::ColourGradient rolled(Colour(0xff211b14),roll.getX(),0,Colour(0xff292219),roll.getRight(),0,false);rolled.addColour(.46,Colour(0xffa38b63));g.setGradientFill(rolled);g.fillRoundedRectangle(roll,2.6f);}
        // An etched continuous double-line frame with mirrored knotwork at
        // the corners. Confine flourishes to the border and outer gutter.
        g.setColour(Colour(0xff80725b));g.drawRoundedRectangle(r.reduced(3),5,1.1f);
        g.setColour(Colour(0xff151310));g.drawRoundedRectangle(r.reduced(7),4,.8f);
        for(int sx:{-1,1})for(int sy:{-1,1}){
            const float ox=sx>0?8.f:float(w-8),oy=sy>0?8.f:float(h-8);
            juce::Path knot;
            knot.startNewSubPath(0,30);knot.cubicTo(0,12,2,4,13,4);
            knot.cubicTo(25,4,25,15,16,15);knot.cubicTo(7,15,5,4,17,0);
            knot.cubicTo(25,-1,30,0,48,0);
            juce::Path inner;inner.startNewSubPath(0,20);inner.cubicTo(2,10,15,3,19,9);
            inner.cubicTo(22,14,11,18,8,10);inner.cubicTo(6,2,21,0,35,0);
            auto mirror=juce::AffineTransform::scale(float(sx),float(sy)).translated(ox,oy);
            g.setColour(Colour(0xff12100d));g.strokePath(knot,juce::PathStrokeType(2.6f),mirror);
            g.setColour(Colour(0xffa89472));g.strokePath(knot,juce::PathStrokeType(.85f),mirror);
            g.setColour(Colour(0xff76654c));g.strokePath(inner,juce::PathStrokeType(.6f),mirror);
        }
    }
    void getIdealPopupMenuSectionHeaderSizeWithOptions(const juce::String& name,int height,int& w,int& h,const juce::PopupMenu::Options& options) override {
        juce::LookAndFeel_V4::getIdealPopupMenuSectionHeaderSizeWithOptions(name,height,w,h,options);
        if(rackMenu(options)){h=24;w=216;}
    }
    void drawPopupMenuSectionHeaderWithOptions(Graphics& g,const juce::Rectangle<int>& area,const juce::String& name,const juce::PopupMenu::Options& options) override {
        if(!rackMenu(options)){juce::LookAndFeel_V4::drawPopupMenuSectionHeaderWithOptions(g,area,name,options);return;}
        auto r=area.toFloat().reduced(8.f,2.f);g.setColour(Colour(0xffb39b71));g.drawHorizontalLine(int(r.getBottom()),r.getX(),r.getRight());g.setColour(Colour(0xffdbc59f));g.setFont(font(10.5f,true).withExtraKerningFactor(.10f));const bool columnTitle=name=="LEAD VOCALS"||name=="ADLIB COMPANIONS"||name=="RACK MEMORY";g.drawFittedText(name,r.reduced(columnTitle?28.f:6.f,0).toNearestInt(),columnTitle?juce::Justification::centred:juce::Justification::centredLeft,1);
    }

    void fillTextEditorBackground(Graphics& g,int w,int h,juce::TextEditor&) override {
        auto r=juce::Rectangle<float>(0,0,float(w),float(h)).reduced(.5f);
        paintRecessedWindow(g,r,6.f);
    }
    void drawTextEditorOutline(Graphics& g,int w,int h,juce::TextEditor& editor) override {
        auto r=juce::Rectangle<float>(0,0,float(w),float(h)).reduced(.6f);
        g.setColour(editor.hasKeyboardFocus(true)?pal::amber:Colour(0xff827664).withAlpha(.65f));
        g.drawRoundedRectangle(r,5.f,1.f);
        if(editor.getProperties().contains("skellSearch")){
            const float cy=h*.5f;g.setColour(pal::inkDim);
            g.drawEllipse(10.f,cy-6.f,10.f,10.f,1.2f);
            g.drawLine(18.f,cy+2.f,23.f,cy+7.f,1.2f);
        }
    }
    void drawButtonBackground(Graphics& g, juce::Button& b, const Colour&, bool hover, bool down) override {
        auto r = b.getLocalBounds().toFloat().reduced(1.f);
        if(b.getProperties().contains("moduleClose")){
            paintModuleActuator(g,b.getLocalBounds().toFloat(),false,false,hover,down,b.hasKeyboardFocus(false));return;
        }
        if(b.getProperties().contains("moduleHeader")){
            g.setColour(Colour(0xff111513));g.fillRoundedRectangle(r,3.f);
            g.setGradientFill(juce::ColourGradient::vertical(Colour(hover?0xff353935:0xff292c28),r.getY()+1,Colour(0xff181c19),r.getBottom()-1));g.fillRoundedRectangle(r.reduced(1),2.f);
            g.setColour(Colour(0xffa8b5b6).withAlpha(.26f));g.drawRoundedRectangle(r,3.f,.65f);
            if(b.hasKeyboardFocus(false)){g.setColour(pal::amber);g.drawRoundedRectangle(r.reduced(.5f),2.5f,.8f);}return;
        }
        if(b.getProperties().contains("rackClear")){
            if(hover||down){g.setColour(Colour(0xff7d7160).withAlpha(down?.23f:.12f));g.fillRoundedRectangle(r,3.f);}
            if(b.hasKeyboardFocus(false)){g.setColour(pal::amber);g.drawRoundedRectangle(r,3.f,.8f);}return;
        }
        if(b.getProperties().contains("rackBypass")){
            paintRecessedWindow(g,r,4.f);const bool active=b.getToggleState();
            paintStatusLamp(g,r.withWidth(18.f).reduced(1.f,4.f),active,Colour(0xfff6a13e),hover);
            if(active){g.setColour(Colour(0xffbf7739).withAlpha(.8f));g.drawRoundedRectangle(r.reduced(.7f),3.f,.8f);}
            if(b.hasKeyboardFocus(false)){g.setColour(pal::amber);g.drawRoundedRectangle(r,4.f,.9f);}return;
        }
        const bool enabled=b.isEnabled(),on=b.getToggleState()&&enabled;
        Colour top=on?Colour(0xffe0c39a):Colour(0xff35312c),bot=on?Colour(0xffb08f65):Colour(0xff1c1916);
        if(b.getProperties().contains("quiet")) {top=on?Colour(0xff494238):Colour(0xff282522);bot=Colour(0xff191714);}
        if (down) std::swap(top, bot);
        if (hover && !down && enabled) { top = top.brighter(0.12f); bot = bot.brighter(0.08f); }
        if(!enabled){top=top.darker(.25f);bot=bot.darker(.18f);}
        paintRaisedKey(g,r,top.interpolatedWith(bot,.35f),on,down);
        g.setColour(on?Colour(0xffe9cba0):Colour(0xff928573).withAlpha(enabled?.55f:.26f));g.drawRoundedRectangle(r,5.f,.7f);
        if(b.hasKeyboardFocus(false)){g.setColour(pal::amber);g.drawRoundedRectangle(r.reduced(.5f),4.5f,1.f);}
        if (on && b.getClickingTogglesState() && !b.getProperties().contains("plain")) {   // lit LED on latching buttons
            const float cx = r.getX() + 9.0f, cy = r.getCentreY();
            g.setColour(pal::amber.withAlpha(0.35f)); g.fillEllipse(cx - 5.0f, cy - 5.0f, 10.0f, 10.0f);
            g.setColour(pal::amber); g.fillEllipse(cx - 2.5f, cy - 2.5f, 5.0f, 5.0f);
        }
    }
    void drawButtonText(Graphics& g, juce::TextButton& b, bool hover, bool) override {
        if(b.getProperties().contains("moduleClose"))return; // engraved in background
        if(b.getProperties().contains("rackClear")||b.getProperties().contains("rackBypass")){
            const bool bypass=b.getProperties().contains("rackBypass");
            g.setFont(font(11.5f,bypass).withExtraKerningFactor(.055f));
            g.setColour(bypass?(b.getToggleState()?Colour(0xffffbc76):pal::ink):Colour(hover?0xffd7c7af:0xffa69b8a));
            g.drawFittedText(b.getButtonText(),b.getLocalBounds().withTrimmedLeft(bypass?18:0),juce::Justification::centred,1);return;
        }
        g.setFont(font(b.getProperties().contains("moduleHeader")?10.f:(b.getHeight()>=32?15.f:12.f),false).withExtraKerningFactor(.035f));
        g.setColour((b.getToggleState()&&!b.getProperties().contains("quiet") ? Colour(0xff20180f) : pal::ink).withMultipliedAlpha(b.isEnabled()?1.f:.36f));
        auto r = b.getLocalBounds();
        if (b.getToggleState() && b.getClickingTogglesState() && !b.getProperties().contains("plain")) r = r.withTrimmedLeft(12);
        if(b.getProperties().contains("modulePreset")){auto arrow=r.removeFromRight(11).toFloat();g.drawFittedText(b.getButtonText(),r.withTrimmedLeft(11),juce::Justification::centred,1);juce::Path p;p.startNewSubPath(arrow.getCentreX()-2.5f,arrow.getCentreY()-1.f);p.lineTo(arrow.getCentreX()+2.5f,arrow.getCentreY()-1.f);p.lineTo(arrow.getCentreX(),arrow.getCentreY()+2.f);p.closeSubPath();g.fillPath(p);return;}
        g.drawFittedText(b.getButtonText(), r, juce::Justification::centred, 1);
    }

    void drawComboBox(Graphics& g, int w, int h, bool buttonDown, int, int, int, int, juce::ComboBox& box) override {
        auto r = juce::Rectangle<float>(0, 0, (float) w, (float) h);
        if(box.getProperties().contains("rackPresetMenu")){
            paintHardwarePlate(g,r.reduced(.5f),Colour(0xff66594a),true,5.f,2.6f);
            paintRecessedWindow(g,r.reduced(3.4f),3.f);
            const auto display=r.reduced(5.f,5.f);
            g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff171b16),display.getY(),Colour(0xff2e2c22),display.getBottom()));g.fillRoundedRectangle(display,2.f);
            if(box.isPopupActive()||buttonDown||box.hasKeyboardFocus(true)){g.setColour(Colour(0xffd7bf96).withAlpha(.86f));g.drawRoundedRectangle(r.reduced(2.f),4.f,.8f);}
            g.setColour(Colour(0xffbdab8c).withAlpha(.35f));g.drawVerticalLine(w-25,7,h-7);
            juce::Path arrow;arrow.addTriangle(w-19.f,h*.43f,w-9.f,h*.43f,w-14.f,h*.62f);g.setColour(Colour(0xffd7bf96));g.fillPath(arrow);return;
        }
        g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff080706),r.getY(),Colour(0xff28221a),r.getBottom()));g.fillRoundedRectangle(r,5.f);
        g.setColour(juce::Colours::white.withAlpha(.045f));g.fillRoundedRectangle(r.reduced(3.f).withHeight(r.getHeight()*.35f),3.f);
        g.setColour(box.hasKeyboardFocus(true)?pal::amber:Colour(0xff847766).withAlpha(.75f));g.drawRoundedRectangle(r.reduced(.6f),5.f,1.f);
        g.setColour(juce::Colours::black.withAlpha(.65f));g.drawRoundedRectangle(r.reduced(2.f),4.f,.8f);
        g.setColour(juce::Colours::white.withAlpha(0.13f)); g.drawHorizontalLine(h - 2, 4.0f, (float) w - 4.0f);
        juce::Path p;
        p.addTriangle((float) w - 18.0f, h * 0.42f, (float) w - 8.0f, h * 0.42f, (float) w - 13.0f, h * 0.62f);
        g.setColour(pal::amber); g.fillPath(p);
    }

    void drawLinearSlider(Graphics& g,int x,int y,int w,int h,float sliderPos,float minPos,float maxPos,const juce::Slider::SliderStyle style,juce::Slider& s) override {
        if(s.getProperties().contains("tuneDetune")){const float cy=y+h*.5f;g.setColour(Colour(0xff0a100c));g.fillRoundedRectangle(Rectangle<float>(x+2.f,cy-3,w-4.f,6),2);g.setColour(Colour(0xff719b7b));g.drawLine(x+w*.5f,cy-5,x+w*.5f,cy+5,.8f);g.setColour(Colour(0xffc4dcc4));g.fillRoundedRectangle(Rectangle<float>(juce::jlimit(float(x)+3,float(x+w)-3,sliderPos)-3,cy-6,6,12),2);return;}
        if(!bool(s.getProperties().getWithDefault("hushFader",false))){juce::LookAndFeel_V4::drawLinearSlider(g,x,y,w,h,sliderPos,minPos,maxPos,style,s);return;}
        const float cx=x+w*.5f,top=y+9.f,bottom=y+h-9.f;auto track=juce::Rectangle<float>(cx-5,top,10,bottom-top);
        g.setColour(Colour(0xff0c0e10));g.fillRoundedRectangle(track.expanded(3),4);g.setColour(Colour(0xff727c80));g.drawRoundedRectangle(track.expanded(2),3,.8f);g.setColour(Colour(0xff181b1b));g.fillRoundedRectangle(track,2);
        for(int i=0;i<=10;++i){float yy=top+(bottom-top)*i/10.f;g.setColour(Colour(0xffc8d4cc).withAlpha(.65f));g.drawHorizontalLine(int(yy),cx+11,cx+(i%5==0?22:17));}
        const float cy=juce::jlimit(top,bottom,sliderPos);auto cap=juce::Rectangle<float>(cx-22,cy-13,44,26);g.setColour(juce::Colours::black.withAlpha(.8f));g.fillRoundedRectangle(cap.translated(1,4).expanded(2),4);g.setGradientFill(juce::ColourGradient::vertical(Colour(0xffe1dfd1),cap.getY(),Colour(0xff514d45),cap.getBottom()));g.fillRoundedRectangle(cap,3);g.setColour(Colour(0xffeee4c8));g.drawRoundedRectangle(cap.reduced(.5f),3,.8f);g.setColour(Colour(0xff252322));for(int i=-2;i<=2;++i)g.drawHorizontalLine(int(cy+i*3),cx-16,cx+16);g.setColour(Colour(0xffd1ffa2));g.drawHorizontalLine(int(cy),cx-16,cx+16);
        g.setColour(Colour(0xffbaff8f).withAlpha(.34f));g.fillRoundedRectangle(Rectangle<float>(cx-16,cy-2,32,4),1.f);
    }
    void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float a0,float a1,juce::Slider& s) override {
        const float size=float(juce::jmin(w,h)),cx=x+w*.5f,cy=y+h*.5f;
        if(size<2.f)return;
        const bool light=bool(s.getProperties().getWithDefault("lightFace",false));
        const bool utility=size<61.f;
        const float p=juce::jlimit(0.f,1.f,pos),angle=a0+p*(a1-a0);
        if(bool(s.getProperties().getWithDefault("sslSwitch",false))){
            // Both positions are visible, and match the horizontal hit test.
            const auto names=juce::StringArray::fromTokens(s.getProperties().getWithDefault("switchLabels",juce::var("0,1")).toString(),",","");
            auto key=Rectangle<float>(cx-size*.47f,cy-size*.25f,size*.94f,size*.50f);
            paintRecessedWindow(g,key.expanded(1.5f),2.f);
            for(int i=0;i<2;++i){auto a=key.withWidth(key.getWidth()*.5f).translated(i*key.getWidth()*.5f,0).reduced(.7f);const bool on=(p>=.5f)==(i==1);
                const auto col=on?Colour(0xffdfc6a0):Colour(0xff514e46);
                g.setGradientFill(juce::ColourGradient::vertical(col.brighter(.25f),a.getY(),col.darker(.38f),a.getBottom()));g.fillRoundedRectangle(a,1.3f);
                g.setColour(on?Colour(0xff242018):Colour(0xffddd5c3));g.setFont(font(juce::jlimit(6.f,9.f,size*.19f),true));g.drawFittedText(names[i],a.toNearestInt(),juce::Justification::centred,1);
            }return;
        }
        if(bool(s.getProperties().getWithDefault("tapeSelector",false))){
            // Horizontal detents in the same nickel material as the knobs.
            // Shared machined-cap raster supplies the actual metal grain.
            const int active=p>=.5f?1:0;const float u=size/58.f;
            const auto names=juce::StringArray::fromTokens(s.getProperties().getWithDefault("switchLabels",juce::var("0,1")).toString(),",","");
            const auto plate=Rectangle<float>(cx-26*u,cy-13*u,52*u,22*u);
            paintRecessedWindow(g,plate.expanded(2*u),4*u);
            g.setColour(Colour(0xffb9a88c).withAlpha(.7f));g.drawRoundedRectangle(plate.expanded(u),3*u,.8f*u);
            const auto slot=plate.reduced(5*u,7*u);g.setColour(Colour(0xff070707));g.fillRoundedRectangle(slot,3*u);
            const float detent=plate.getX()+plate.getWidth()*(active?.75f:.25f),yy=plate.getCentreY();
            const auto cap=Rectangle<float>(detent-11*u,yy-11*u,22*u,22*u);
            g.setColour(juce::Colours::black.withAlpha(.72f));g.fillEllipse(cap.translated(1*u,2*u).expanded(u));
            g.setOpacity(1.f);g.drawImage(machinedCap(Colour(0xffb6ada0)),cap);
            g.setColour(Colour(0xff211b14));g.drawVerticalLine(int(detent),yy-5*u,yy+5*u);
            for(int i=0;i<2;++i){const bool selected=i==active;auto label=Rectangle<float>(cx-28*u+i*28*u,cy+17*u,28*u,11*u);g.setColour(selected?Colour(0xffffe2b3):Colour(0xffc0b1a0));g.setFont(font(8.4f*u,true));g.drawFittedText(names[i].toUpperCase(),label.toNearestInt(),juce::Justification::centred,1);if(selected){g.setColour(Colour(0xffe3b66f));g.fillEllipse(label.getCentreX()-1.3f*u,label.getY()-3*u,2.6f*u,2.6f*u);}}
            return;
        }
        if(s.getProperties().contains("fetRatio")){
            const char* labels[]={"4","8","12","20","ALL"};const int active=juce::jlimit(0,4,int(std::lround(p*4)));auto lane=Rectangle<float>(float(x)+w*.20f,float(y),w*.60f,float(h));
            g.setColour(Colour(0xff0b0c0b));g.fillRoundedRectangle(lane,2);for(int j=0;j<5;++j){auto b=lane.withY(lane.getY()+lane.getHeight()*j/5.f).withHeight(lane.getHeight()/5.f).reduced(1.1f,.7f);const auto col=j==active?Colour(0xffe9d2a5):Colour(0xff333637);g.setGradientFill(juce::ColourGradient::vertical(col.brighter(.2f),b.getY(),col.darker(.38f),b.getBottom()));g.fillRoundedRectangle(b,1.5f);g.setColour(j==active?Colour(0xff161713):Colour(0xffe1ded0));g.setFont(font(std::min(10.f,b.getHeight()*.8f),true));g.drawFittedText(labels[j],b.toNearestInt(),juce::Justification::centred,1);}return;
        }
        if(bool(s.getProperties().getWithDefault("colorSwitch",false))){
            const bool isDope=bool(s.getProperties().getWithDefault("dopeSwitch",false));
            auto r=juce::Rectangle<float>(cx-size*(isDope?.38f:.31f),cy-size*(isDope?.40f:.35f),size*(isDope?.76f:.62f),size*(isDope?.80f:.70f));
            g.setColour(Colour(0xff100f0c));g.fillRoundedRectangle(r.expanded(3.f),4.f);
            g.setColour(Colour(0xffb2a28c).withAlpha(.7f));g.drawRoundedRectangle(r.expanded(2.f),4.f,1.f);
            const bool dope=bool(s.getProperties().getWithDefault("dopeSwitch",false));
            for(int i=0;i<2;++i){
                auto a=r.withY(r.getY()+i*r.getHeight()*.5f).withHeight(r.getHeight()*.5f).reduced(1.3f);
                const bool on=(p>=.5f)==(i==1);const bool fet=s.getProperties().contains("fetRevision");const auto c=fet?Colour(i==0?0xff64b5e7:0xffb1b2ab):i==0?Colour(dope?0xffff9418:0xfff1a23b):Colour(dope?0xff169eff:0xffd9cdb3);
                g.setGradientFill(juce::ColourGradient::vertical(on?c.brighter(.45f):c.darker(dope?.75f:2.f),a.getY(),on?c.darker(.32f):dope?c.darker(1.55f):Colour(0xff1a1713),a.getBottom()));g.fillRoundedRectangle(a,2.f);
                if(dope){g.setColour(juce::Colours::black.withAlpha(.38f));g.drawRoundedRectangle(a.reduced(.6f),2.f,1.f);g.setColour(c.brighter(.5f).withAlpha(on?.35f:.13f));for(float yy=a.getY()+4;yy<a.getBottom()-2;yy+=3.f)for(float xx=a.getX()+3;xx<a.getRight()-2;xx+=3.f)g.fillEllipse(xx,yy,.85f,.85f);}
                g.setColour(on?c.brighter(.7f):Colour(0xff776954));g.drawRoundedRectangle(a,2.f,.8f);
                if(on){g.setColour(juce::Colours::white.withAlpha(.4f));g.drawHorizontalLine(int(a.getY()+2),a.getX()+3,a.getRight()-3);}
                const auto choices=juce::StringArray::fromTokens(s.getProperties().getWithDefault("switchLabels",juce::var("0,1")).toString(),",","");
                g.setColour(on?Colour(0xff211b14):dope?Colour(0xfff4ead7):Colour(0xffb1a99a));g.setFont(font(juce::jlimit(8.f,12.f,size*.14f),true));
                g.drawFittedText(choices[i],a.toNearestInt(),juce::Justification::centred,1);
            }
            return;
        }
        if(bool(s.getProperties().getWithDefault("sslConsoleCap",false))){
            // Compact molded console cap, fluted skirt, painted pointer.
            const float r=size*.365f;
            auto disk=[&](float rr,float dy=0.f){return juce::Rectangle<float>(cx-rr,cy-rr+dy,rr*2,rr*2);};
            const auto tint=s.getProperties().getWithDefault("houseTint",juce::var(juce::String("ffa5a6a0"))).toString();
            const auto col=Colour(unsigned(tint.getHexValue32()));
            g.setColour(juce::Colours::black.withAlpha(.55f));g.fillEllipse(disk(r*1.22f,1.5f));
            g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff333633),cy-r,Colour(0xff070909),cy+r+1));g.fillEllipse(disk(r*1.11f,1.f));
            for(int i=0;i<24;++i){const float a=float(i)*juce::MathConstants<float>::twoPi/24.f;g.setColour(Colour(0xffa2a29b).withAlpha(.14f+.18f*juce::jmax(0.f,-std::sin(a))));g.drawLine(cx+std::sin(a)*r*.96f,cy-std::cos(a)*r*.96f,cx+std::sin(a)*r*1.08f,cy-std::cos(a)*r*1.08f,.6f);}
            g.setGradientFill(juce::ColourGradient::vertical(col.brighter(.28f),cy-r,col.darker(.58f),cy+r));g.fillEllipse(disk(r));
            g.setColour(col.brighter(.36f).withAlpha(.9f));g.drawEllipse(disk(r*.95f),.65f);
            juce::Path rim;rim.addCentredArc(cx,cy,r*.94f,r*.94f,0.f,-1.9f,.25f,true);g.setColour(Colour(0xfff2e5d0).withAlpha(.35f));g.strokePath(rim,juce::PathStrokeType(.7f));
            g.setGradientFill(juce::ColourGradient(col.brighter(.17f),cx-r*.55f,cy-r*.7f,col.darker(.18f),cx+r*.55f,cy+r*.65f,false));g.fillEllipse(disk(r*.78f));
            const auto ticks=light?Colour(0xff282c29):Colour(0xffd0d1c4);
            for(int i=0;i<=10;++i){const float a=a0+(a1-a0)*i*.1f;g.setColour(ticks.withAlpha(i%5==0?.9f:.49f));g.drawLine(cx+std::sin(a)*r*1.20f,cy-std::cos(a)*r*1.20f,cx+std::sin(a)*r*1.34f,cy-std::cos(a)*r*1.34f,.62f);}
            paintNeutralIndex(g,s,cx,cy,r*1.15f,r*1.35f,a0,a1,light);
            const float sn=std::sin(angle),cs=-std::cos(angle);g.setColour(Colour(0xff151715).withAlpha(.85f));g.drawLine(cx+sn*r*.27f,cy+cs*r*.27f,cx+sn*r*.89f,cy+cs*r*.89f,2.4f);
            g.setColour(Colour(0xfff0eee1));g.drawLine(cx+sn*r*.31f,cy+cs*r*.31f,cx+sn*r*.89f,cy+cs*r*.89f,1.25f);
            if(s.isMouseOverOrDragging()||s.hasKeyboardFocus(false)){g.setColour(pal::amber);g.fillEllipse(cx+sn*r*1.25f-1.f,cy+cs*r*1.25f-1.f,2,2);}
            return;
        }
        if(bool(s.getProperties().getWithDefault("blackSelector",false))){
            const float rad=size*.36f;g.setOpacity(1.f);g.drawImage(capMount(),juce::Rectangle<float>(cx-rad*1.43f,cy-rad*1.43f,rad*2.86f,rad*2.86f));g.setColour(Colour(0xff131211));g.fillEllipse(cx-rad*1.04f,cy-rad*1.04f,rad*2.08f,rad*2.08f);
            const bool dope=bool(s.getProperties().getWithDefault("plainSilver",false))&&!light;
            const bool selector=bool(s.getProperties().getWithDefault("frequencySelector",false));
            const auto overrideColour=s.getProperties().getWithDefault("capColorOverride",juce::var(juce::String())).toString();
            const auto cap=overrideColour.isNotEmpty()?Colour(unsigned(overrideColour.getHexValue32())):(dope?Colour(0xffc8c9c4):Colour(0xff35322d));
            g.setOpacity(1.f);g.drawImage(machinedCap(cap),juce::Rectangle<float>(cx-rad,cy-rad,rad*2,rad*2));
            const auto ink=light?Colour(0xff392f24):(dope?Colour(0xffe4e4dd):Colour(0xffe5c27c));for(int i=0;i<=10;++i){const float a=a0+(a1-a0)*i/10.f;g.setColour(ink.withAlpha(i%5==0?1.f:.65f));g.drawLine(cx+std::sin(a)*rad*1.14f,cy-std::cos(a)*rad*1.14f,cx+std::sin(a)*rad*1.27f,cy-std::cos(a)*rad*1.27f,1.f);}
            paintNeutralIndex(g,s,cx,cy,rad*1.12f,rad*1.30f,a0,a1,light);
            if(selector){
                juce::Path lever;lever.startNewSubPath(0,-rad*.96f);lever.lineTo(rad*.30f,rad*.46f);lever.quadraticTo(0,rad*.72f,-rad*.30f,rad*.46f);lever.closeSubPath();
                lever.applyTransform(juce::AffineTransform::rotation(angle).translated(cx,cy));
                g.setColour(Colour(0xff131312));g.fillPath(lever);g.setColour(Colour(0xff84715c));g.strokePath(lever,juce::PathStrokeType(.7f));
            }
            g.setColour(dope?Colour(0xff191816):ink);g.drawLine(cx+std::sin(angle)*rad*.4f,cy-std::cos(angle)*rad*.4f,cx+std::sin(angle)*rad*.9f,cy-std::cos(angle)*rad*.9f,1.9f);return;
        }
        // Individually machined physical controls, rather than tinted copies of
        // the skull cap. Every moving lever and pointer uses the real slider angle.
        const int hardware=int(s.getProperties().getWithDefault("physicalControl",0));
        if(hardware>0){
            const float r=size*.36f;auto disc=[&](float rr,float dy=0.f){return juce::Rectangle<float>(cx-rr,cy-rr+dy,2*rr,2*rr);};
            const Colour ivory(0xffded5ba), dark(0xff161a18), brass(0xffa28c60), nickel(0xffa8b3ae);
            const Colour metal=hardware==5?ivory:hardware==6?brass:hardware==7?Colour(0xff9c3e31):hardware==8?Colour(0xff546d62):hardware==4?nickel:Colour(0xff454b46);
            g.setColour(juce::Colours::black.withAlpha(.55f));g.fillEllipse(disc(r*1.20f,2));
            g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff8f887a),cy-r*1.2f,Colour(0xff0e100f),cy+r*1.2f));g.fillEllipse(disc(r*1.12f));
            g.setColour(Colour(0xff101311));g.fillEllipse(disc(r*1.02f));
            // Fluted bakelite, polygonal nickel, ceramic, lacquered square, and optical collars.
            juce::Path cap;const int sides=hardware==6?12:hardware==7?4:hardware==4?8:0;
            if(sides){for(int k=0;k<sides;++k){const float a=angle+juce::MathConstants<float>::twoPi*k/sides+(sides==4?.785398f:0.f),rr=r*(sides==4?1.02f:.96f);const auto pt=juce::Point<float>(cx+std::sin(a)*rr,cy-std::cos(a)*rr);if(!k)cap.startNewSubPath(pt);else cap.lineTo(pt);}cap.closeSubPath();}
            else cap.addEllipse(disc(r*.96f));
            juce::ColourGradient cg(metal.brighter(.62f),cx-r*.85f,cy-r*.95f,metal.darker(.62f),cx+r*.9f,cy+r*.94f,false);cg.addColour(.38,metal.brighter(.19f));cg.addColour(.59,metal.darker(.17f));g.setGradientFill(cg);g.fillPath(cap);g.setColour(metal.brighter(.40f));g.strokePath(cap,juce::PathStrokeType(.65f));
            if(hardware==1||hardware==8||hardware==6){for(int i=0;i<(hardware==8?36:24);++i){float a=angle+i*juce::MathConstants<float>::twoPi/(hardware==8?36:24);g.setColour(Colour(0xff0b0d0c).withAlpha(.55f));g.drawLine(cx+std::sin(a)*r*.79f,cy-std::cos(a)*r*.79f,cx+std::sin(a)*r*.96f,cy-std::cos(a)*r*.96f,juce::jmax(.65f,r*.054f));}}
            if(hardware==2||hardware==3){juce::Path handle;if(hardware==2){handle.startNewSubPath(0,-r*1.06f);handle.lineTo(r*.33f,r*.47f);handle.quadraticTo(0,r*.72f,-r*.33f,r*.47f);handle.closeSubPath();}else handle.addRoundedRectangle(-r*.88f,-r*.24f,r*1.76f,r*.48f,r*.13f);handle.applyTransform(juce::AffineTransform::rotation(angle).translated(cx,cy));g.setColour(juce::Colours::black.withAlpha(.72f));g.fillPath(handle,juce::AffineTransform::translation(1,1.5f));juce::ColourGradient lever(Colour(0xffe3d9be),cx-r,cy-r,Colour(0xff69665b),cx+r,cy+r,false);g.setGradientFill(lever);g.fillPath(handle);g.setColour(Colour(0xffe7dfcc));g.strokePath(handle,juce::PathStrokeType(.65f));}
            else if(hardware==8){g.setColour(Colour(0xff131f19));g.fillEllipse(disc(r*.62f));g.setGradientFill(juce::ColourGradient(Colour(0xff9cbb9a),cx-r*.37f,cy-r*.45f,Colour(0xff203129),cx+r*.35f,cy+r*.42f,true));g.fillEllipse(disc(r*.54f));g.setColour(Colour(0xffc7d9ba).withAlpha(.8f));g.drawEllipse(disc(r*.55f),.7f);}
            else {const float slot=hardware==5?r*.65f:r*.39f;g.setColour(Colour(0xff151714).withAlpha(.85f));g.drawLine(cx-std::sin(angle)*slot,cy+std::cos(angle)*slot,cx+std::sin(angle)*slot,cy-std::cos(angle)*slot,hardware==5?2.6f:1.4f);}
            const auto ink=light?Colour(0xff302820):Colour(0xffe6d7bc);for(int i=0;i<=12;++i){const float a=a0+(a1-a0)*i/12.f;g.setColour(ink.withAlpha(i%3==0?.91f:.55f));g.drawLine(cx+std::sin(a)*r*1.20f,cy-std::cos(a)*r*1.20f,cx+std::sin(a)*r*(i%3==0?1.34f:1.28f),cy-std::cos(a)*r*(i%3==0?1.34f:1.28f),i%3==0?.95f:.7f);}
            paintNeutralIndex(g,s,cx,cy,r*1.16f,r*1.36f,a0,a1,light);
            const float sn=std::sin(angle),cs=-std::cos(angle);g.setColour(Colour(0xff121511));g.drawLine(cx+sn*r*.67f,cy+cs*r*.67f,cx+sn*r*.94f,cy+cs*r*.94f,3.4f);g.setColour(hardware==1&&s.getName()=="Retune"?Colour(0xff91e2a0):ivory);g.drawLine(cx+sn*r*.69f,cy+cs*r*.69f,cx+sn*r*.94f,cy+cs*r*.94f,1.6f);return;
        }
        // Nearly all of the original rack knob area is now the actual metal
        // cap rather than a small cap surrounded by Necromancer's black well.
        const float capR=size*(utility?.378f:.388f);
        const float shadowR=capR*192.f/132.f;
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.setOpacity(1.f);
        g.drawImage(capMount(),juce::Rectangle<float>(cx-shadowR,cy-shadowR,2*shadowR,2*shadowR));
        const auto tint=s.getProperties().getWithDefault("houseTint",juce::var(juce::String())).toString();
        paintNecromancerCap(g,cx,cy,capR,p,bool(s.getProperties().getWithDefault("silverCap",false)),tint.isEmpty()?juce::Colours::transparentBlack:Colour(unsigned(tint.getHexValue32())));
        // Fixed reflected studio light; the original cap itself still rotates.
        {juce::Graphics::ScopedSaveState save(g);
            juce::Path clip;clip.addEllipse(cx-capR*.94f,cy-capR*.94f,capR*1.88f,capR*1.88f);g.reduceClipRegion(clip);
            juce::ColourGradient sheen(Colour(0xffffe8c5).withAlpha(.055f),cx-capR*.65f,cy-capR*.7f,
                juce::Colours::transparentWhite,cx+capR*.35f,cy+capR*.25f,true);
            sheen.addColour(.5,juce::Colours::transparentWhite);g.setGradientFill(sheen);
            g.fillEllipse(cx-capR*.94f,cy-capR*.94f,capR*1.88f,capR*1.88f);
        }
        juce::Path edge;edge.addCentredArc(cx,cy,capR*.955f,capR*.955f,0.f,-1.6f,.65f,true);
        g.setColour(Colour(0xffffebcb).withAlpha(.45f));g.strokePath(edge,juce::PathStrokeType(juce::jmax(.55f,capR*.022f)));
        // Original rack-style scale engraved on the FACEPLATE, not on a ring.
        const auto tick=light?Colour(0xff392f24):Colour(0xffe9ddc6);
        const int marks=utility?10:12;
        for(int k=0;k<=marks;++k){
            const float a=a0+(a1-a0)*k/marks,sine=std::sin(a),cosine=-std::cos(a);
            const bool major=k==0||k==marks;
            if(major){
                g.setColour(tick.withAlpha(.95f));
                g.drawLine(cx+sine*capR*1.105f,cy+cosine*capR*1.105f,
                           cx+sine*capR*1.245f,cy+cosine*capR*1.245f,juce::jmax(.9f,capR*.038f));
            }else{
                const float inner=capR*1.135f,outer=capR*1.245f;
                g.setColour(tick.withAlpha(.90f));
                g.drawLine(cx+sine*inner,cy+cosine*inner,cx+sine*outer,cy+cosine*outer,juce::jmax(.8f,capR*.029f));
            }
        }
        paintNeutralIndex(g,s,cx,cy,capR*1.08f,capR*1.27f,a0,a1,light);
        // A narrow pointer at the metal rim: never crosses the skull, and
        // remains visible without an extra black circle or luminous arc.
        const float sn=std::sin(angle),cs=-std::cos(angle);
        const float start=capR*.51f,end=capR*.94f;
        g.setColour(Colour(0xff10100f));
        g.drawLine(cx+sn*start,cy+cs*start,cx+sn*end,cy+cs*end,juce::jmax(2.f,capR*.082f));
        g.setColour(Colour(0xfff8e8c9).withAlpha(.46f));
        g.drawLine(cx+sn*start+.65f,cy+cs*start+.65f,cx+sn*end+.65f,cy+cs*end+.65f,juce::jmax(.55f,capR*.023f));
        if(s.isMouseOverOrDragging()||s.hasKeyboardFocus(false)){
            g.setColour(pal::amber.withAlpha(s.hasKeyboardFocus(false)?.94f:.55f));
            g.fillEllipse(cx+sn*capR*1.16f-1.7f,cy+cs*capR*1.16f-1.7f,3.4f,3.4f);
        }
    }

    void drawScrollbar(Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart, int thumbSize, bool over, bool down) override {
        g.setColour(Colour(0xff0d0c0b));g.fillRect(x,y,w,h);
        auto t = vertical ? juce::Rectangle<int>(x + 2, thumbStart, w - 4, thumbSize) : juce::Rectangle<int>(thumbStart, y + 2, thumbSize, h - 4);
        const auto thumb=t.toFloat();
        if(thumb.isEmpty())return;
        if(vertical){g.setColour(Colour(down?0xffaa9c82:over?0xff8f806b:0xff2a2722));g.fillRoundedRectangle(thumb,3.f);return;}
        // Engraved rack rail, with recessed subdivisions and a substantial
        // brushed-metal carriage. Same palette as the hardware faceplates.
        const auto rail=Rectangle<float>(float(x)+1,float(y)+1,float(w)-2,float(h)-2);
        paintRecessedWindow(g,rail,3.f);
        auto lane=rail.reduced(3.f,3.f);
        g.setColour(Colour(0xff40392e));g.drawHorizontalLine(int(lane.getCentreY()),lane.getX(),lane.getRight());
        for(int i=0;i<=21;++i){const float xx=lane.getX()+lane.getWidth()*i/21.f;g.setColour(Colour(0xffb7a58a).withAlpha(i%5==0?.48f:.24f));g.drawVerticalLine(int(xx),lane.getY()+1,lane.getBottom()-1);}
        const auto slider=thumb.reduced(1.f,0.f);
        if(slider.isEmpty())return;
        const auto metal=Colour(down?0xffcebda2:over?0xffb6a88e:0xff918779);
        g.setColour(Colour(0xff050504));g.fillRoundedRectangle(slider.translated(0,1),3.f);
        g.setGradientFill(juce::ColourGradient::vertical(metal.brighter(.48f),slider.getY(),metal.darker(.62f),slider.getBottom()));g.fillRoundedRectangle(slider,3.f);
        {juce::Graphics::ScopedSaveState scoped(g);g.reduceClipRegion(slider.reduced(1.f).toNearestInt());g.setOpacity(.13f);g.drawImage(brushedImage(),slider);g.setOpacity(1.f);}
        g.setColour(Colour(0xfff3ddbb).withAlpha(.6f));g.drawHorizontalLine(int(slider.getY()+1),slider.getX()+4,slider.getRight()-4);
        g.setColour(Colour(0xff3d3428));g.drawRoundedRectangle(slider.reduced(.35f),3.f,.7f);
        if(slider.getWidth()>38){auto grip=slider.withSizeKeepingCentre(27.f,slider.getHeight()-4.f);paintRecessedWindow(g,grip,1.5f);for(int j=-2;j<=2;++j){const int xx=int(grip.getCentreX()+j*4);g.setColour(Colour(0xffc6b495));g.drawVerticalLine(xx,grip.getY()+2,grip.getBottom()-2);}}

    }
};

} // namespace skl::ui
