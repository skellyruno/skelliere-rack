#pragma once
#include "IdentityPanels.h"
#include "CoffinBay.h"
#include "IdentitySignal.h"
namespace skl::ui {
// These thirteen identities are intentionally scoped to the requested modules.
// All other faceplates, knobs and parameter attachments use the old renderer.
inline bool signatureDetail(int t) noexcept {return t==Chorus||t==DualFilter||t==Tremolo||t==Phaser||t==ClipUnified||t==Exciter||t==RoomUnified||t==DriveUnified;}
inline bool signatureMeter(int t) noexcept {return t==BusComp||t==Flanger||t==StereoUnified||t==DeEsserUnified||t==LevelUnified;}
inline bool signatureEffect(int t) noexcept {return signatureDetail(t)||signatureMeter(t);}
inline Colour signatureInk(int t){switch(t){case Chorus:return Colour(0xff9adbe8);case BusComp:return Colour(0xffddba83);case DualFilter:return Colour(0xffb9dce8);case Tremolo:return Colour(0xffb5e0ab);case Phaser:return Colour(0xffceb5f4);case Flanger:return Colour(0xffa3d8f0);case StereoUnified:return Colour(0xff86a9c7);case LevelUnified:return Colour(0xffb7e3aa);case ClipUnified:return Colour(0xff75e4a3);case DeEsserUnified:return Colour(0xff8fb3c6);case Exciter:return Colour(0xffffbc70);case RoomUnified:return Colour(0xffa5c2d7);case DriveUnified:return Colour(0xffed7e3f);default:return Colour(0xffc4c4b4);}}
inline const char* signatureLegend(int t){switch(t){case Chorus:return "DUAL VOICE MODULATION";case BusComp:return "LINKED BUS / GR";case DualFilter:return "CROSSOVER SHAPE";case Tremolo:return "PULSE ENVELOPE";case Phaser:return "PHASE SWEEP";case Flanger:return "FLANGE MODULATION";case StereoUnified:return "STEREO IMAGE";case LevelUnified:return "OUTPUT PEAK / dBFS";case ClipUnified:return "EMERALD RESERVE";case DeEsserUnified:return "INPUT SPECTRUM";case Exciter:return "HARMONIC EXCITATION";case RoomUnified:return "VAULTED CHAMBER";case DriveUnified:return "SATURATION CELL";default:return "";}}
inline void signatureStroke(Graphics& g,const juce::Path& p,Colour c,float width=1.2f){g.setColour(c.withMultipliedAlpha(.12f));g.strokePath(p,juce::PathStrokeType(width+4.f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));g.setColour(c);g.strokePath(p,juce::PathStrokeType(width,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));}
inline void signatureMetal(Graphics& g,juce::Rectangle<float> r,Colour c,float rad=3.f){g.setColour(Colour(0xff080706).withAlpha(.8f));g.fillRoundedRectangle(r.translated(0,2),rad);juce::ColourGradient grad(c.brighter(.45f),r.getX(),r.getY(),c.darker(.85f),r.getRight(),r.getBottom(),false);grad.addColour(.45,c);g.setGradientFill(grad);g.fillRoundedRectangle(r,rad);g.setColour(c.brighter(.55f).withAlpha(.7f));g.drawRoundedRectangle(r.reduced(.5f),rad,.7f);}
inline juce::Rectangle<float> signatureChart(juce::Rectangle<float> r,int t){return r.reduced(10.f).withTrimmedTop(17.f).withTrimmedBottom(t==LevelUnified||t==StereoUnified||t==DeEsserUnified||t==Flanger||t==BusComp?22.f:14.f);}
inline void signatureGlow(Graphics& g,float x,float y,float rad,Colour c,float a){g.setGradientFill(juce::ColourGradient(c.withAlpha(a),x,y,juce::Colours::transparentBlack,x+rad,y,true));g.fillEllipse(x-rad,y-rad,2*rad,2*rad);}
inline void signatureGem(Graphics& g,float x,float y,float s,int k){juce::Path p;p.startNewSubPath(x-s*.64f,y-s*.35f);p.lineTo(x-s*.22f,y-s*.8f);p.lineTo(x+s*.42f,y-s*.62f);p.lineTo(x+s*.72f,y-s*.18f);p.lineTo(x+s*.14f,y+s*.72f);p.closeSubPath();g.setColour(Colour(0xff071e16));g.fillPath(p,juce::AffineTransform::translation(.7f,1.2f));g.setGradientFill(juce::ColourGradient(Colour(0xffa3f4c4),x-s*.4f,y-s*.6f,Colour(0xff176344),x+s*.6f,y+s*.5f,false));g.fillPath(p);juce::Path facet;facet.addTriangle(x-s*.64f,y-s*.35f,x+s*.42f,y-s*.62f,x+s*.14f,y+s*.72f);g.setColour(Colour(k%2?0xff2c9870:0xff155b41));g.fillPath(facet);g.setColour(Colour(0xffd5ffe1).withAlpha(.62f));g.drawLine(x-s*.22f,y-s*.8f,x+s*.42f,y-s*.62f,.65f);g.strokePath(p,juce::PathStrokeType(.45f));}
inline void paintTinySkeleton(Graphics& g,juce::Rectangle<float> r,Colour bone,float pose=0.f,bool mirrored=false){
    paintEngravedFigure(g,r,bone,mirrored?BonePose::reverse:BonePose::mirror,pose);
}
inline void paintJetSilhouette(Graphics& g,juce::Rectangle<float> r,Colour c,float tilt){
    juce::Graphics::ScopedSaveState save(g);g.addTransform(juce::AffineTransform::rotation(tilt,r.getCentreX(),r.getCentreY()));
    const float x=r.getX(),y=r.getY(),w=r.getWidth(),h=r.getHeight();
    auto P=[&](float a,float b){return juce::Point<float>(x+a*w,y+b*h);};
    juce::Path jet;jet.startNewSubPath(P(.98f,.50f));jet.quadraticTo(P(.84f,.40f),P(.66f,.43f));jet.lineTo(P(.37f,.06f));jet.lineTo(P(.24f,.09f));jet.lineTo(P(.43f,.43f));jet.lineTo(P(.20f,.44f));jet.lineTo(P(.10f,.22f));jet.lineTo(P(.04f,.23f));jet.lineTo(P(.10f,.50f));jet.lineTo(P(.04f,.77f));jet.lineTo(P(.10f,.78f));jet.lineTo(P(.20f,.56f));jet.lineTo(P(.43f,.57f));jet.lineTo(P(.24f,.91f));jet.lineTo(P(.37f,.94f));jet.lineTo(P(.66f,.57f));jet.quadraticTo(P(.84f,.60f),P(.98f,.50f));jet.closeSubPath();
    g.setColour(Colour(0xff060b10));g.fillPath(jet,juce::AffineTransform::translation(1,2));g.setGradientFill(juce::ColourGradient::vertical(c.brighter(.35f),y,c.darker(.65f),y+h));g.fillPath(jet);g.setColour(c.brighter(.55f));g.strokePath(jet,juce::PathStrokeType(.65f));
    g.setColour(Colour(0xff294c63));g.fillEllipse(x+w*.70f,y+h*.455f,w*.13f,h*.09f);g.setColour(c.darker(.5f));g.drawLine(juce::Line<float>(P(.12f,.50f),P(.68f,.50f)),.8f);
}
inline void paintHorizontalFillBar(Graphics& g, juce::Rectangle<float> r, Colour ink, float amount){
    signatureMetal(g,r.expanded(2.5f,2.f),Colour(0xff50554a),2.f);
    paintRecessedWindow(g,r,2.f);
    const auto inner=r.reduced(3.f,3.f);
    g.setColour(Colour(0xff243026)); g.fillRoundedRectangle(inner,1.6f);
    auto fill=inner.withWidth(inner.getWidth()*std::clamp(amount,0.f,1.f));if(fill.isEmpty())return;
    g.setGradientFill(juce::ColourGradient(ink.brighter(.35f),fill.getX(),fill.getCentreY(),ink.darker(.35f),fill.getRight(),fill.getCentreY(),false));
    g.fillRoundedRectangle(fill,1.4f);
}

// Backdrop is painted only into the cached faceplate, before any controls or
// engraving. Keep it subtle enough that the labels retain their contrast.
inline void paintSignatureBackdrop(Graphics& g,juce::Rectangle<float> r,int t,bool lightFace){
    if(t!=Chorus&&t!=Tremolo&&t!=Phaser&&t!=Flanger&&t!=RoomUnified&&t!=DriveUnified&&t!=Exciter&&t!=ClipUnified)return;
    auto a=r.reduced(9.f).withTrimmedTop(86.f).withTrimmedBottom(22.f);if(a.isEmpty())return;
    juce::Graphics::ScopedSaveState saved(g);g.reduceClipRegion(a.toNearestInt());const auto ink=signatureInk(t);const float x=a.getX(),y=a.getY(),w=a.getWidth(),h=a.getHeight(),cx=a.getCentreX(),cy=a.getCentreY();
    const float opacity=lightFace?.46f:1.f;
    // A soft directional optical wash. Only cached artwork, never a reading.
    g.setGradientFill(juce::ColourGradient(ink.withAlpha(.095f*opacity),cx,y+h*.24f,juce::Colours::transparentBlack,cx+w*.95f,y+h*.77f,true));g.fillRect(a);
    if(t==Chorus||t==Tremolo||t==Flanger){
        for(int j=0;j<(t==Tremolo?7:8);++j){juce::Path p;for(int i=0;i<=110;++i){float f=i/110.f,xx=x+w*f;float yy=y+h*(.12f+.12f*j);if(t==Chorus)yy+=h*.048f*std::sin(f*10.3f+j*.72f)+h*.017f*std::sin(f*26.0f+j*.95f);if(t==Flanger)yy+=h*.11f*(f-.5f)+h*.030f*std::sin(f*9.0f+j*.42f);if(t==Tremolo)yy+=h*.020f*std::sin(f*22.0f+j*.5f);if(!i)p.startNewSubPath(xx,yy);else p.lineTo(xx,yy);}for(int k=5;k>=1;--k){g.setColour(ink.withAlpha(.010f*opacity));g.strokePath(p,juce::PathStrokeType(float(k)*4.3f));}g.setColour(ink.withAlpha((t==Chorus?.13f:.09f)*opacity));g.strokePath(p,juce::PathStrokeType(.8f));}
        if(t==Chorus){for(int j=0;j<10;++j){float xx=x+w*(.08f+.084f*j);g.setColour(ink.withAlpha(.05f*opacity));g.drawVerticalLine(int(xx),y+5,y+h-5);} }
        if(t==Tremolo){for(int j=0;j<6;++j){auto beam=juce::Rectangle<float>(x+w*(.05f+j*.155f),y+h*.10f,18.f,h*.78f);g.setColour(ink.withAlpha(.038f*opacity));g.fillRoundedRectangle(beam,2.f);} }
        if(t==Flanger){for(int j=0;j<5;++j){juce::Path trail;trail.startNewSubPath(x+w*.56f,y+h*(.22f+.14f*j));trail.cubicTo(x+w*.70f,y+h*(.16f+.14f*j),x+w*.86f,y+h*(.19f+.13f*j),x+w*.98f,y+h*(.16f+.13f*j));g.setColour(ink.withAlpha(.06f*opacity));g.strokePath(trail,juce::PathStrokeType(2.1f));}}
    }else if(t==Phaser){for(int j=0;j<8;++j){float rx=w*(.16f+.065f*j),ry=h*(.10f+.040f*j);auto ring=juce::Rectangle<float>(cx-rx,cy-ry,2*rx,2*ry);g.setColour(ink.withAlpha(.020f*opacity));g.drawEllipse(ring,6.5f);g.setColour(ink.withAlpha(.078f*opacity));g.drawEllipse(ring,1.f);}for(int j=0;j<6;++j){juce::Path sweep;sweep.addCentredArc(cx+std::sin(j*.7f)*w*.08f,cy,w*(.12f+.06f*j),h*(.09f+.04f*j),j*.15f,-2.3f,2.1f,true);g.setColour(ink.withAlpha(.04f*opacity));g.strokePath(sweep,juce::PathStrokeType(2.4f));}}
    else if(t==RoomUnified){for(int j=0;j<5;++j){float ww=w*(.50f-.07f*j),top=y+h*(.02f+.068f*j),bottom=y+h*.96f;juce::Path arch;arch.startNewSubPath(cx-ww,bottom);arch.lineTo(cx-ww,top+h*.18f);arch.quadraticTo(cx-ww,top,cx,top-h*.025f);arch.quadraticTo(cx+ww,top,cx+ww,top+h*.18f);arch.lineTo(cx+ww,bottom);g.setColour(ink.withAlpha(.035f*opacity));g.strokePath(arch,juce::PathStrokeType(4.f));}}
    else if(t==DriveUnified||t==Exciter){for(int j=0;j<3;++j){const float xx=x+w*(.2f+j*.3f);g.setGradientFill(juce::ColourGradient(ink.withAlpha(.09f*opacity),xx,y+h*.32f,juce::Colours::transparentBlack,xx+w*.25f,y+h*.72f,true));g.fillRect(a);} if(t==Exciter){for(int j=0;j<11;++j){float xx=x+w*(.10f+.08f*j);g.setColour(Colour(0xffffd08e).withAlpha(.05f*opacity));g.drawLine(xx,y+h*.84f,xx,y+h*(.42f+.18f*std::sin(j*.8f)),1.1f);} } else {for(int j=0;j<4;++j){juce::Path flame;float xx=x+w*(.18f+.22f*j);flame.startNewSubPath(xx,y+h*.86f);flame.quadraticTo(xx-10,y+h*.55f,xx,y+h*.32f);flame.quadraticTo(xx+12,y+h*.58f,xx+3,y+h*.88f);g.setColour(ink.withAlpha(.055f*opacity));g.strokePath(flame,juce::PathStrokeType(3.f));}}}
    else if(t==ClipUnified){for(int j=0;j<14;++j){float xx=x+w*(.07f+.86f*((j%5)/4.f)),yy=y+h*(.14f+.18f*(j/5));juce::Path p;p.startNewSubPath(xx,yy-13);p.lineTo(xx+10,yy-3);p.lineTo(xx+2,yy+12);p.lineTo(xx-9,yy-2);p.closeSubPath();g.setColour(ink.withAlpha(.05f*opacity));g.strokePath(p,juce::PathStrokeType(1.0f));} for(int j=0;j<5;++j){juce::Path seam; seam.startNewSubPath(x+w*.04f,y+h*(.25f+.13f*j)); seam.lineTo(x+w*.96f,y+h*(.18f+.11f*j)); g.setColour(ink.withAlpha(.024f*opacity)); g.strokePath(seam,juce::PathStrokeType(2.0f)); }}
}
inline void paintClimbingRelief(Graphics& g,juce::Rectangle<float> r){
    // Articulated cast-bone climber. Hands are at the ladder rails, feet
    // staggered on successive rungs. Drawn at the measured peak position.
    juce::Graphics::ScopedSaveState saved(g);const float s=std::min(r.getWidth()/50.f,r.getHeight()/82.f);g.addTransform(juce::AffineTransform::scale(s).translated(r.getCentreX()-25*s,r.getCentreY()-41*s));
    const Colour dark(0xff534637),mid(0xffb5a68c),lit(0xffeee0c3),socket(0xff241f1a);
    auto bone=[&](float x,float y,float xx,float yy,float width){juce::Path p;p.startNewSubPath(x,y);p.lineTo(xx,yy);g.setColour(Colour(0xff100d0b).withAlpha(.85f));g.strokePath(p,juce::PathStrokeType(width+1.f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded),juce::AffineTransform::translation(.8f,1.f));g.setColour(dark);g.strokePath(p,juce::PathStrokeType(width,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));g.setColour(mid);g.strokePath(p,juce::PathStrokeType(width*.78f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));g.setColour(lit.withAlpha(.84f));g.strokePath(p,juce::PathStrokeType(width*.28f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded),juce::AffineTransform::translation(-.38f,-.40f));};
    auto joint=[&](float x,float y,float rad){g.setGradientFill(juce::ColourGradient(lit,x-rad*.5f,y-rad*.6f,dark,x+rad,y+rad,true));g.fillEllipse(x-rad,y-rad,rad*2,rad*2);};
    auto cast=[&](const juce::Path& p,juce::Rectangle<float> bounds){g.setColour(Colour(0xff100d0b));g.fillPath(p,juce::AffineTransform::translation(.8f,1.f));g.setGradientFill(juce::ColourGradient(lit,bounds.getX(),bounds.getY(),dark,bounds.getRight(),bounds.getBottom(),false));g.fillPath(p);g.setColour(lit.withAlpha(.44f));g.strokePath(p,juce::PathStrokeType(.6f));};
    for(int j=0;j<9;++j)joint(25.f,24.f+j*3.f,1.9f);bone(18,28,25,26,2.6f);bone(25,26,32,28,2.6f);
    for(int j=0;j<5;++j){float y=30+j*3.8f;for(float d:{-1.f,1.f}){juce::Path p;p.startNewSubPath(25,y);p.quadraticTo(25+d*11,y-2,25+d*5,y+5);g.setColour(dark);g.strokePath(p,juce::PathStrokeType(2.4f));g.setColour(mid);g.strokePath(p,juce::PathStrokeType(1.6f),juce::AffineTransform::translation(-.3f,-.4f));}}
    // A different reach on each side gives a real climbing pose.
    bone(18,28,10,33,3.4f);joint(10,33,2.3f);bone(10,33,13,19,2.8f);joint(13,19,2.f);bone(32,28,39,16,3.4f);joint(39,16,2.3f);bone(39,16,37,5,2.7f);joint(37,5,2.f);
    juce::Path pelvis;pelvis.startNewSubPath(25,52);pelvis.cubicTo(12,45,13,60,21,60);pelvis.lineTo(25,57);pelvis.lineTo(29,60);pelvis.cubicTo(37,60,38,45,25,52);pelvis.closeSubPath();cast(pelvis,{14,46,22,16});
    bone(20,59,14,69,3.8f);joint(14,69,2.4f);bone(14,69,14,79,2.8f);bone(14,79,21,79,2.6f);bone(30,59,37,58,3.8f);joint(37,58,2.4f);bone(37,58,37,69,2.8f);bone(37,69,31,69,2.6f);
    juce::Path skull;skull.startNewSubPath(18,18);skull.cubicTo(11,7,18,1,25,1);skull.cubicTo(34,1,39,7,32,18);skull.lineTo(29,22);skull.lineTo(21,22);skull.closeSubPath();cast(skull,{12,1,26,22});g.setColour(socket);g.fillEllipse(18,9,6,5);g.fillEllipse(27,9,6,5);juce::Path nose;nose.addTriangle(25,13,23,17,27,17);g.fillPath(nose);g.drawLine(21,20,29,20,.8f);for(int i=0;i<4;++i)g.drawVerticalLine(22+2*i,18,22);
}
inline void signatureFrame(Graphics& g,juce::Rectangle<float> r,int t){
    if(t==LevelUnified)return;
    const auto ink=signatureInk(t);const auto bezel=t==BusComp?Colour(0xff79674a):t==ClipUnified?Colour(0xff465b3e):t==DriveUnified||t==Exciter?Colour(0xff6b4831):Colour(0xff454c4d);
    paintHardwarePlate(g,r,bezel,true,6.f,3.2f);paintRecessedWindow(g,r.reduced(4),3.f);
    auto glass=r.reduced(7);g.setGradientFill(juce::ColourGradient(ink.darker(4.2f),glass.getCentreX(),glass.getY(),Colour(0xff0a100f),glass.getRight(),glass.getBottom(),false));g.fillRoundedRectangle(glass,2.f);
    juce::Graphics::ScopedSaveState saved(g);g.reduceClipRegion(glass.toNearestInt());auto a=signatureChart(r,t);const float x=a.getX(),y=a.getY(),w=a.getWidth(),h=a.getHeight(),cx=a.getCentreX(),cy=a.getCentreY();
    const bool measured=t==StereoUnified||t==DeEsserUnified||t==LevelUnified||t==BusComp;
    if(!measured&&t!=ClipUnified&&t!=RoomUnified){for(int j=0;j<=4;++j){g.setColour(ink.withAlpha(.07f));g.drawHorizontalLine(int(y+h*j/4),x,x+w);}}
    identityLabel(g,glass.withHeight(16),signatureLegend(t),ink.withAlpha(.92f),9.3f);
    if(t==Chorus){
        for(int j=0;j<12;++j){g.setColour(ink.withAlpha(.09f));g.drawVerticalLine(int(x+w*j/11.f),y+5,y+h-5);}
    }else if(t==BusComp){
        // Individual normalized parameter bars are painted in the live layer.
    }else if(t==DualFilter){
        for(int j=0;j<8;++j){g.setColour(ink.withAlpha(.12f));g.drawVerticalLine(int(x+w*j/7.f),y,y+h);}
    }else if(t==Tremolo){
        for(int j=0;j<9;++j){auto gate=juce::Rectangle<float>(x+j*w/9+2,y+3,w/9-4,h-6);signatureMetal(g,gate,Colour(0xff333e32),2);paintRecessedWindow(g,gate.reduced(2.f),1.5f);}
    }else if(t==Phaser){
        for(int k=0;k<5;++k){float rr=h*(.12f+.085f*k);g.setColour(ink.withAlpha(.18f));g.drawEllipse(cx-rr,cy-rr,2*rr,2*rr,1.f);}
        for(int k=0;k<12;++k){float th=k*.5235988f,rr=h*.45f;g.setColour(ink.withAlpha(.32f));g.drawLine(cx+std::cos(th)*rr,cy+std::sin(th)*rr,cx+std::cos(th)*(rr+3),cy+std::sin(th)*(rr+3),.7f);}
    }else if(t==Flanger){
        for(int j=0;j<5;++j){g.setColour(ink.withAlpha(.11f));g.drawHorizontalLine(int(y+h*j/4.f),x,x+w);}
        signatureGlow(g,cx,cy,w*.43f,ink,.13f);
    }else if(t==StereoUnified){
        // SSL-inspired blue optical fan, designed for the narrow vertical rack.
        auto scope=a.reduced(14.f,0.f).withTrimmedBottom(8.f);const float rad=std::min(scope.getWidth()*.43f,scope.getHeight()*.91f),base=scope.getBottom()-3.f;juce::Path arc;arc.addCentredArc(cx,base,rad,rad,0,-juce::MathConstants<float>::halfPi,juce::MathConstants<float>::halfPi,true);g.setColour(ink.withAlpha(.44f));g.strokePath(arc,juce::PathStrokeType(1.2f));for(int j=0;j<=4;++j){float q=-juce::MathConstants<float>::halfPi+j*juce::MathConstants<float>::pi/4;g.setColour(ink.withAlpha(j==2?.38f:.18f));g.drawLine(cx,base,cx+std::sin(q)*rad,base-std::cos(q)*rad,.75f);}for(float yy=y;yy<base;yy+=3){g.setColour(ink.withAlpha(.035f));g.drawHorizontalLine(int(yy),x,x+w);}
    }else if(t==LevelUnified){
        // No optical screen: Level uses a direct physical bar between controls.
    }else if(t==ClipUnified){
        // Original cast-metal treasure keeper: the approved coffin relief is
        // reused as a skeleton, with a tailored hat and a faceted emerald sack.
        signatureGlow(g,cx+w*.17f,cy+7,w*.40f,ink,.20f);
        const auto body=juce::Rectangle<float>(x+w*.08f,y+9,w*.39f,h-9);paintCoffinRelief(g,body);
        const float hx=body.getCentreX(),hy=body.getY()-5;juce::Path hat;hat.addRoundedRectangle(hx-10,hy-2,20,11,2);hat.addRoundedRectangle(hx-15,hy+7,30,4,1.5f);g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff536b43),hy-2,Colour(0xff142e21),hy+11));g.fillPath(hat);g.setColour(Colour(0xffb9aa70));g.fillRect(hx-10,hy+4,20.f,2.f);g.drawRect(hx-3,hy+3,6.f,4.f,.8f);
        const float bx=x+w*.69f,by=y+h*.58f;juce::Path bag;bag.startNewSubPath(bx-14,by-20);bag.cubicTo(bx-30,by+3,bx-32,by+29,bx,by+30);bag.cubicTo(bx+34,by+29,bx+29,by+3,bx+14,by-20);bag.closeSubPath();g.setGradientFill(juce::ColourGradient(Colour(0xff88744f),bx-22,by-15,Colour(0xff352b20),bx+25,by+28,false));g.fillPath(bag);g.setColour(Colour(0xffbca574).withAlpha(.7f));g.strokePath(bag,juce::PathStrokeType(.8f));for(int j=0;j<5;++j){juce::Path seam;seam.startNewSubPath(bx-13+j*6.5f,by-15);seam.quadraticTo(bx-24+j*12,by+10,bx-13+j*6.5f,by+25);g.setColour(Colour(0xff21180e).withAlpha(.55f));g.strokePath(seam,juce::PathStrokeType(2.f));g.setColour(Colour(0xffbbaa7e).withAlpha(.38f));g.strokePath(seam,juce::PathStrokeType(.65f),juce::AffineTransform::translation(-1,0));}g.setColour(Colour(0xffab945e));g.drawLine(bx-15,by-19,bx+15,by-19,2.f);for(int j=0;j<9;++j)signatureGem(g,bx-20+(j%4)*11,by-22+(j/4)*7,6.f,j);for(int j=0;j<5;++j)signatureGem(g,bx-20+j*10,y+h-5-j%2*5,6.f,j);
    }else if(t==DeEsserUnified){
        // Analysis grid only; no fabricated spectrum in the static background.
        auto plot=a.withHeight(h*.68f);for(int j=0;j<=6;++j){g.setColour(ink.withAlpha(.10f));g.drawHorizontalLine(int(plot.getY()+plot.getHeight()*j/6),plot.getX(),plot.getRight());}for(int j=0;j<=8;++j)g.drawVerticalLine(int(x+w*j/8),y,plot.getBottom());
        g.setColour(ink.withAlpha(.27f));g.drawHorizontalLine(int(plot.getBottom()+4),x,x+w);
    }else if(t==Exciter){
        // Ceramic ignition electrodes and a warm copper harmonic resonator.
        for(int side:{-1,1}){auto electrode=juce::Rectangle<float>(cx+side*w*.32f-12,cy-24,24,48);signatureMetal(g,electrode,Colour(0xff846547),4);for(int j=0;j<7;++j){g.setColour(Colour(0xffd4a16f).withAlpha(.72f));g.drawHorizontalLine(int(electrode.getY()+4+j*6),electrode.getX()+1,electrode.getRight()-1);}g.setColour(Colour(0xffe3c69e));g.drawLine(electrode.getCentreX(),cy,cx+side*12,cy,3.f);}
        signatureGlow(g,cx,cy,34,ink,.18f);
    }else if(t==RoomUnified){
        // Perspective vaulted crypt: receding stone arches and floor tiles.
        for(int j=0;j<6;++j){float s=std::pow(.74f,j),aw=w*.47f*s,ah=h*.91f*s,base=y+h*.83f;float top=base-ah*.90f;juce::Path arch;arch.startNewSubPath(cx-aw,base);arch.lineTo(cx-aw,top+ah*.42f);arch.quadraticTo(cx-aw,top,cx,top-ah*.06f);arch.quadraticTo(cx+aw,top,cx+aw,top+ah*.42f);arch.lineTo(cx+aw,base);g.setColour(Colour(0xff090f12));g.strokePath(arch,juce::PathStrokeType(9.f*s+1.f),juce::AffineTransform::translation(2.f*s,2.f*s));g.setGradientFill(juce::ColourGradient(Colour(0xff7a8687).withAlpha(.85f),cx-aw,top,Colour(0xff29343a),cx+aw,base,false));g.strokePath(arch,juce::PathStrokeType(4.7f*s+.8f));g.setColour(Colour(0xffbac3be).withAlpha(.38f*s));g.strokePath(arch,juce::PathStrokeType(.85f),juce::AffineTransform::translation(-1.2f*s,-1.3f*s));}
        for(int j=-3;j<=3;++j){g.setColour(ink.withAlpha(.19f));g.drawLine(cx,y+h*.70f,cx+j*w*.15f,y+h,.65f);}signatureGlow(g,cx,y+h*.56f,h*.38f,ink,.15f);
    }else if(t==DriveUnified){
        // Three glass envelopes, cathodes and brass sockets with a heated core.
        for(int j=0;j<3;++j){auto tube=juce::Rectangle<float>(x+w*(.18f+.32f*j)-17,y+4,34,h-8);signatureMetal(g,tube.withY(tube.getBottom()-10).withHeight(11).expanded(3,0),Colour(0xff846044),2);g.setGradientFill(juce::ColourGradient(Colour(0xffbe9a65).withAlpha(.32f),tube.getX(),tube.getY(),Colour(0xff381b12).withAlpha(.72f),tube.getRight(),tube.getBottom(),false));g.fillRoundedRectangle(tube.withTrimmedBottom(9),10);g.setColour(Colour(0xffe5a66e).withAlpha(.55f));g.drawRoundedRectangle(tube.withTrimmedBottom(9),10,.8f);const auto inner=tube.reduced(7,11).withTrimmedBottom(5);g.setGradientFill(juce::ColourGradient(Colour(0xff301b12),inner.getX(),inner.getY(),Colour(0xffb97039).withAlpha(.82f),inner.getRight(),inner.getBottom(),false));g.fillRoundedRectangle(inner,5);g.setColour(Colour(0xffd8b17a).withAlpha(.68f));g.drawHorizontalLine(int(inner.getY()+4),inner.getX()+2,inner.getRight()-2);for(int k=0;k<3;++k){g.setColour(Colour(0xffa66e43));g.drawVerticalLine(int(tube.getCentreX()-7+k*7),tube.getY()+12,tube.getBottom()-13);}g.setColour(Colour(0xfff6d3a5).withAlpha(.33f));g.drawLine(tube.getX()+5,tube.getY()+13,tube.getX()+5,tube.getBottom()-18,1.2f);}
    }
    paintOpticalFinish(g,glass);
}
inline void paintSignatureLive(Graphics& g,juce::Rectangle<float> r,int t,float phase,float light,const std::array<float,6>& v,float meter,float outputDb,const IdentitySignalDisplay* signal=nullptr,float busRunner=0.f,int busTarget=0){
    juce::Graphics::ScopedSaveState saved(g);
    if(t==LevelUnified){
        g.reduceClipRegion(r.toNearestInt());const auto ink=signatureInk(t);const float db=std::isfinite(outputDb)?outputDb:-60.f,norm=std::clamp((db+60.f)/60.f,0.f,1.f);
        const auto track=r.reduced(9.f,18.f);signatureMetal(g,track.expanded(2.f,2.f),Colour(0xff4b544a),2.f);paintRecessedWindow(g,track,2.f);
        auto inner=track.reduced(3.f);auto fill=inner.withY(inner.getBottom()-inner.getHeight()*norm).withHeight(inner.getHeight()*norm);
        if(!fill.isEmpty()){g.setGradientFill(juce::ColourGradient::vertical(Colour(0xffe6be7c),inner.getY(),ink.darker(.28f),inner.getBottom()));g.fillRoundedRectangle(fill,1.f);}
        for(int j=1;j<10;++j){g.setColour(Colour(0xff142119).withAlpha(.65f));g.drawHorizontalLine(int(inner.getY()+j*inner.getHeight()/10.f),inner.getX(),inner.getRight());}
        const float sh=std::min(54.f,r.getHeight()*.20f),sy=inner.getY()+(inner.getHeight()-sh)*(1.f-norm);paintClimbingRelief(g,{r.getCentreX()-r.getWidth()*.5f,sy,r.getWidth(),sh});
        identityLabel(g,r.withHeight(14.f),"PEAK",ink,8.f);identityLabel(g,r.withY(r.getBottom()-15.f).withHeight(14.f),juce::String(db,0),ink,9.f);return;
    }
    g.reduceClipRegion(r.reduced(8).toNearestInt());auto a=signatureChart(r,t);const auto ink=signatureInk(t);const float x=a.getX(),y=a.getY(),w=a.getWidth(),h=a.getHeight(),cx=a.getCentreX(),cy=a.getCentreY();constexpr float pi=3.14159265f;light=std::clamp(light,0.f,1.f);
    auto footer=[&](const juce::String& label){identityLabel(g,r.reduced(10.f).withY(r.getBottom()-27).withHeight(16),label,ink,10.f);};
    if(t==Chorus){
        for(int j=0;j<4;++j){juce::Path p;for(int k=0;k<=96;++k){float f=k/96.f;float amp=(.15f+.16f*v[1])*(.78f+.22f*std::sin(pi*f));float yy=cy+h*(amp*std::sin(f*4.5f*pi+phase*(.56f+.10f*j)+j*.95f)+.06f*(j-1.5f));float xx=x+24+(w-48)*f;if(!k)p.startNewSubPath(xx,yy);else p.lineTo(xx,yy);}signatureStroke(g,p,ink.withAlpha(j==1||j==2?.92f:.38f),j>=1&&j<=2?1.8f:1.0f);} 
        paintTinySkeleton(g,{x+3.f,y+h*.18f,24.f,h*.60f},Colour(0xffe8dfc6),phase*.9f,false);
        paintTinySkeleton(g,{x+w-27.f,y+h*.18f,24.f,h*.60f},Colour(0xffe8dfc6),phase*.9f,true);
        for(int j=0;j<8;++j){float xx=x+18.f+j*(w-36.f)/7.f;g.setColour(ink.withAlpha(.22f));g.drawVerticalLine(int(xx),y+h*.16f,y+h*.86f);} 
    }
    else if(t==BusComp){
        const float gr=std::clamp(meter/20.f,0.f,1.f);
        const float row=(h-9.f)/5.f;
        const char* names[]={"THR","RAT","ATK","REL","MAKE"};
        for(int j=0;j<5;++j){
            const auto bar=juce::Rectangle<float>(x+31.f,y+j*row+2.f,w-59.f,std::max(8.f,row-4.f));
            const auto c=j==busTarget?ink.brighter(.35f):ink.darker(.15f);
            paintHorizontalFillBar(g,bar,c,toNorm(info(BusComp).knobs[j],v[j]));
            identityLabel(g,{x,y+j*row,28.f,row},names[j],c,8.f);
        }
        paintTinySkeleton(g,{x+w-26.f,y+std::clamp(busRunner,0.f,4.f)*row-4.f,23.f,row+8.f},Colour(0xffead9b4),phase*4.f,false);
        identityLEDs(g,a.withY(a.getBottom()-5).withHeight(5),ink,gr,18);
        footer("GAIN REDUCTION  "+juce::String(std::max(0.f,meter),1)+" dB");}
    else if(t==DualFilter){
        float hp=std::clamp(v[0],20.f,20000.f),lp=std::clamp(v[1],20.f,20000.f);
        float xx1=x+w*std::log(hp/20.f)/std::log(1000.f),xx2=x+w*std::log(lp/20.f)/std::log(1000.f);
        g.setColour(ink.withAlpha(.13f));g.fillRect(x,y,std::max(0.f,xx1-x),h);g.fillRect(xx2,y,std::max(0.f,x+w-xx2),h);
        juce::Path p;for(int i=0;i<=80;++i){float f=20.f*std::pow(1000.f,i/80.f),gain=1.f/std::sqrt((1+std::pow(hp/f,4.f))*(1+std::pow(f/lp,4.f)));float yy=y+h*(.88f-.74f*gain);if(!i)p.startNewSubPath(x,yy);else p.lineTo(x+w*i/80.f,yy);}signatureStroke(g,p,ink,1.5f);
        for(float xx:{xx1,xx2}){g.setColour(ink.withAlpha(.85f));g.drawVerticalLine(int(xx),y,y+h);g.fillEllipse(xx-2.5f,y+3.f,5.f,5.f);}
    }
    else if(t==Tremolo){const float depth=std::clamp(v[1],0.f,1.f),shape=std::clamp(v[2],0.f,1.f);juce::Path envelope;for(int j=0;j<9;++j){float s=.5f+.5f*std::sin(j*.90f+phase*(.65f+v[0]*.16f));s=(1-shape)*s+shape*(s>.5f?1.f:0.f);float bright=1-depth+depth*s;auto beam=juce::Rectangle<float>(x+j*w/9+5,y+8,w/9-10,h-16);g.setGradientFill(juce::ColourGradient::vertical(ink.withAlpha(.15f+bright*.56f),beam.getY(),ink.withAlpha(.08f+bright*.26f),beam.getBottom()));g.fillRoundedRectangle(beam,2);float yy=y+h*(.82f-.64f*bright);if(!j)envelope.startNewSubPath(beam.getCentreX(),yy);else envelope.lineTo(beam.getCentreX(),yy);}for(int j=0;j<5;++j){juce::Path p;for(int i=0;i<=96;++i){float f=i/96.f,xx=x+w*f,yy=y+h*(.18f+.14f*j)+h*.03f*std::sin(f*17.0f+j*.6f+phase*.8f);if(!i)p.startNewSubPath(xx,yy);else p.lineTo(xx,yy);}g.setColour(ink.withAlpha(.16f));g.strokePath(p,juce::PathStrokeType(.8f));}signatureStroke(g,envelope,ink,1.6f);}
    else if(t==Phaser){for(int j=0;j<5;++j){float rad=h*(.12f+j*.078f),shift=std::sin(phase+j*.76f)*w*.13f*std::clamp(v[1],0.f,1.f);juce::Path p;p.addCentredArc(cx+shift,cy,rad*1.55f,rad,phase*.24f+j*.17f,-2.55f,2.55f,true);signatureStroke(g,p,ink.withAlpha(.82f-j*.10f),1.2f);}for(int j=0;j<7;++j){float xx=x+w*(.12f+.11f*j);g.setColour(ink.withAlpha(.06f+.02f*std::sin(phase+j)));g.drawVerticalLine(int(xx),y+h*.12f,y+h*.88f);} }
    else if(t==Flanger){
        for(int j=0;j<6;++j){juce::Path trail;float yy=cy+(j-2.5f)*h*.13f;trail.startNewSubPath(x+w*.52f,cy+(j-2.5f)*h*.045f);trail.cubicTo(x+w*.38f,yy+std::sin(phase+j)*8,x+w*.20f,yy-std::sin(phase+j*.5f)*7,x,yy);signatureStroke(g,trail,ink.withAlpha(.30f+.07f*j),1.2f);}
        paintJetSilhouette(g,{x+w*.36f,y+h*.14f,w*.59f,h*.63f},Colour(0xff98b3c1),-.10f+.05f*std::sin(phase));
        const float db=std::isfinite(outputDb)?outputDb:-60.f;identityLEDs(g,a.withY(a.getBottom()-7).withHeight(6),ink,std::clamp((db+60)/60,0.f,1.f),16);footer("OUTPUT  "+juce::String(db,1)+" dBFS");}
    else if(t==StereoUnified){auto scope=a.reduced(14.f,0.f).withTrimmedBottom(8.f);const float rad=std::min(scope.getWidth()*.43f,scope.getHeight()*.91f),base=scope.getBottom()-3.f;if(signal&&signal->frame.type==t){const auto& f=signal->frame;float pl=0,pr=0;for(int i=0;i<f.size;++i){pl=std::max(pl,std::abs(f.l[i]));pr=std::max(pr,std::abs(f.r[i]));}for(int channel=0;channel<2;++channel){const auto track=juce::Rectangle<float>(channel==0?x+3:x+w-9,y+7,6.f,h-26);g.setColour(Colour(0xff0f161b));g.fillRoundedRectangle(track,1.f);const float amount=std::clamp((20.f*std::log10(std::max(.001f,channel==0?pl:pr))+60.f)/60.f,0.f,1.f);const auto bar=track.withY(track.getBottom()-track.getHeight()*amount).withHeight(track.getHeight()*amount);g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff8cb3d6),bar.getY(),Colour(0xff4f7090),bar.getBottom()));g.fillRoundedRectangle(bar,1.f);identityLabel(g,track.withY(track.getBottom()+2).withHeight(12),channel==0?"L":"R",Colour(0xff97bbd8),8.f);}g.setColour(Colour(0xffa8c7df).withAlpha(.72f));for(int i=0;i<f.size;i+=2){float side=(f.l[i]-f.r[i])*.5f,mid=(f.l[i]+f.r[i])*.5f;if(mid<0){mid=-mid;side=-side;}float mag=std::max(1.f,std::sqrt(mid*mid+side*side));g.fillEllipse(cx+side/mag*rad-.75f,base-mid/mag*rad-.75f,1.5f,1.5f);}}footer("CORR "+juce::String(std::clamp(meter,-1.f,1.f),2)+"   /   WIDTH "+juce::String(v[0]*100.f,0)+"%");}
    else if(t==ClipUnified){signatureGlow(g,x+w*.7f,y+h*.46f,24,ink,.13f+.18f*light);for(int j=0;j<5;++j){float xx=x+w*(.52f+.11f*j),yy=y+h*.21f+std::sin(phase+j*1.5f)*6;g.setColour(ink.withAlpha(.45f+.25f*light));g.drawLine(xx-2,yy,xx+2,yy,.8f);g.drawLine(xx,yy-2,xx,yy+2,.8f);}for(int j=0;j<4;++j){signatureGem(g,x+w*(.54f+.12f*j),y+h*(.70f+.04f*(j%2)),7.5f,j);} }
    else if(t==DeEsserUnified){auto labels=juce::Rectangle<float>(x,y,26.f,h*.68f);auto plot=a.withHeight(h*.68f).withTrimmedLeft(30.f).withTrimmedRight(8.f);if(signal&&signal->filled){const int cols=IdentitySignalDisplay::columns,bands=IdentitySignalFrame::bands;for(int c=0;c<signal->filled;++c){int ix=(signal->head-signal->filled+c+cols)%cols;float xx=plot.getRight()-(signal->filled-c)*plot.getWidth()/cols;for(int j=0;j<bands;++j){float db=signal->history[ix][j],amount=std::clamp((db+78.f)/78.f,0.f,1.f);const float freq=200.f*std::pow(std::min(20000.f,signal->frame.rate*.5f)/200.f,(j+.5f)/bands);auto hue=freq>=v[0]?Colour(0xffe5b36f):Colour(0xff7aa7c5);g.setColour(Colour(0xff12171b).interpolatedWith(hue,std::pow(amount,1.35f)));g.fillRect(xx,plot.getBottom()-(j+1)*plot.getHeight()/bands,plot.getWidth()/cols+.4f,plot.getHeight()/bands+.4f);}}}else identityLabel(g,plot,"WAITING FOR AUDIO",ink.withAlpha(.55f),9.f);const float top=signal&&signal->frame.type==t?std::min(20000.f,signal->frame.rate*.5f):20000.f;for(float freq:{200.f,1000.f,6000.f,16000.f}){if(freq>top)continue;const float yy=plot.getBottom()-plot.getHeight()*std::log(freq/200.f)/std::log(top/200.f);identityLabel(g,{labels.getX(),yy-5,24,10},freq<1000?juce::String(int(freq)):juce::String(freq/1000.f,0)+"k",ink.withAlpha(.78f),7.5f);}g.setColour(ink.withAlpha(.18f));g.drawRect(plot,1.f);auto shape=a.withTrimmedTop(h*.72f);juce::Path p;for(int i=0;i<=64;++i){float freq=200.f*std::pow(100.f,i/64.f),target=1.f/(1.f+std::pow(std::max(1.f,v[0])/freq,4.f));float yy=shape.getY()+shape.getHeight()*(.18f+.65f*target*std::clamp(meter/12.f,0.f,1.f));if(!i)p.startNewSubPath(x+8,yy);else p.lineTo(x+8+(w-18)*i/64.f,yy);}signatureStroke(g,p,Colour(0xffe2bb85),1.2f);footer(juce::String(v[0],0)+" Hz   /   GR "+juce::String(std::max(0.f,meter),1)+" dB");}
    else if(t==Exciter){signatureGlow(g,cx,cy,36,ink,.22f+.36f*light);juce::Path spark;spark.startNewSubPath(cx-18,cy);for(int j=1;j<=14;++j)spark.lineTo(cx-18+j*2.8f,cy+std::sin(j*4.37f+phase*2.4f)*h*.15f*std::sin(j*pi/14));signatureStroke(g,spark,Colour(0xffffddb0),1.5f);for(int j=0;j<10;++j){float xx=x+w*(.10f+.082f*j),hh=h*(.16f+.26f*std::abs(std::sin(phase*.8f+j)));g.setColour(ink.withAlpha(.30f+.40f*light));g.drawLine(xx,y+h-5,xx,y+h-5-hh,1.2f);}for(int j=0;j<8;++j){float ang=j*pi/4.f+phase*.15f;g.setColour(Colour(0xffffc675).withAlpha(.40f+.18f*light));g.drawLine(cx,cy,cx+std::cos(ang)*w*.22f,cy+std::sin(ang)*h*.22f,1.0f);} }
    else if(t==RoomUnified){for(int j=0;j<5;++j){float f=std::fmod(phase*.16f+j*.22f,1.f),rr=8+f*w*.39f;g.setColour(ink.withAlpha((1-f)*(.25f+.18f*light)));g.drawEllipse(cx-rr,y+h*.78f-rr*.16f,2*rr,rr*.32f,1.f);}for(int j=0;j<6;++j){float yy=y+h*.82f-j*h*.10f;g.setColour(ink.withAlpha(.10f));g.drawLine(cx-(j+1)*w*.09f,yy,cx+(j+1)*w*.09f,yy,0.8f);} }
    else if(t==DriveUnified){const float heat=.15f+.22f*light+.30f*std::clamp(v[0]/24.f,0.f,1.f)+.15f*std::clamp(v[2],0.f,1.f)+.08f*toNorm(info(DriveUnified).knobs[1],v[1]);for(int j=0;j<3;++j){float xx=x+w*(.18f+.32f*j);signatureGlow(g,xx,cy,24,ink,heat);g.setColour(Colour(0xffffd09b).withAlpha(.55f+.28f*light));g.drawVerticalLine(int(xx),cy-13,cy+10);juce::Path flame;flame.startNewSubPath(xx,cy+15);flame.quadraticTo(xx-8,cy-std::sin(phase+j)*10-4,xx,cy-24);flame.quadraticTo(xx+9,cy-4,xx+2,cy+15);g.setColour(Colour(0xffffb04c).withAlpha(.32f+.28f*heat));g.strokePath(flame,juce::PathStrokeType(2.1f));}}
}
inline void paintSignatureMini(Graphics& g,juce::Rectangle<float> r,int t){
    // Tiny distinct engraved symbols, not illegibly scaled instrument text.
    auto ink=signatureInk(t);paintRecessedWindow(g,r.reduced(2),3);auto a=r.reduced(7);float x=a.getX(),y=a.getY(),w=a.getWidth(),h=a.getHeight(),cx=a.getCentreX(),cy=a.getCentreY();g.setColour(ink);
    if(t==BusComp){for(int j=0;j<3;++j){g.drawLine(x,y+j*h*.5f,cx,cy,.9f);g.drawLine(x+w,y+j*h*.5f,cx,cy,.9f);}g.fillRoundedRectangle(cx-4,cy-4,8,8,1);}
    else if(t==DualFilter){g.drawLine(x,y+h,x+w,y,1.8f);g.drawLine(x,y,x+w,y+h,1.2f);}
    else if(t==LevelUnified){
        auto screen=r.reduced(3.5f);
        g.setColour(Colour(0xff0b120e));g.fillRoundedRectangle(screen,2.5f);
        g.setColour(Colour(0xff385141).withAlpha(.65f));g.drawRoundedRectangle(screen.reduced(.5f),2.f,.65f);
        const float sx=screen.getX()+2.f,sy=screen.getY()+3.f,sw=screen.getWidth()-4.f,sh=screen.getHeight()-6.f;
        g.setColour(Colour(0xff92bfa0).withAlpha(.30f));g.drawHorizontalLine(int(sy+sh*.5f),sx,sx+sw);
        juce::Path curve;
        curve.startNewSubPath(sx,sy+sh*.66f);
        curve.cubicTo(sx+sw*.22f,sy+sh*.18f,sx+sw*.38f,sy+sh*.82f,sx+sw*.58f,sy+sh*.36f);
        curve.cubicTo(sx+sw*.74f,sy+sh*.08f,sx+sw*.86f,sy+sh*.54f,sx+sw,sy+sh*.42f);
        g.setColour(Colour(0xffd7b76c).withAlpha(.95f));g.strokePath(curve,juce::PathStrokeType(1.45f));
        const float px=sx+sw*.58f,py=sy+sh*.36f;
        g.setColour(Colour(0xff9fe08b));g.fillEllipse(px-2.6f,py-2.6f,5.2f,5.2f);
        g.setColour(Colour(0xfff4f7de));g.fillEllipse(px-1.1f,py-1.1f,2.2f,2.2f);
    }
    else if(t==DeEsserUnified){g.setColour(ink.withAlpha(.6f));for(int i=0;i<7;++i){const float xx=x+(i+.5f)*w/7.f,amp=h*(.15f+.66f*std::exp(-.5f*std::pow((i-4)/1.35f,2.f)));g.drawLine(xx,cy-amp*.5f,xx,cy+amp*.5f,1.15f);}g.setColour(Colour(0xffe7bb7f));g.drawLine(x+w*.60f,y+h*.12f,x+w*.60f,y+h*.88f,1.25f);g.drawLine(x+w*.60f,y+h*.88f,x+w*.83f,y+h*.88f,1.25f);}
    else if(t==ClipUnified){signatureGem(g,cx,cy,h*.58f,0);}
    else if(t==RoomUnified){for(int j=0;j<3;++j){juce::Path arch;float ww=w*(.5f-.13f*j);arch.startNewSubPath(cx-ww,y+h);arch.lineTo(cx-ww,cy);arch.quadraticTo(cx-ww,y+j*3,cx,y+j*3);arch.quadraticTo(cx+ww,y+j*3,cx+ww,cy);arch.lineTo(cx+ww,y+h);g.strokePath(arch,juce::PathStrokeType(.8f));}}
    else if(t==Flanger){paintJetSilhouette(g,a.expanded(1.f),Colour(0xffa5c5d8),-.08f);}
    else if(t==Phaser||t==StereoUnified){for(int j=1;j<=3;++j){float rad=h*j/6;g.drawEllipse(cx-rad,cy-rad,rad*2,rad*2,.85f);}if(t==Flanger)for(int j=0;j<6;++j)g.drawLine(cx,cy,cx+std::cos(j*1.047f)*h*.46f,cy+std::sin(j*1.047f)*h*.46f,1);if(t==StereoUnified)g.drawLine(cx,cy-h*.5f,cx,cy+h*.5f,1);}
    else if(t==Exciter){g.setColour(Colour(0xffedc08e));for(int j=0;j<8;++j){float angle=j*juce::MathConstants<float>::twoPi/8.f;g.drawLine(cx+std::cos(angle)*h*.18f,cy+std::sin(angle)*h*.18f,cx+std::cos(angle)*h*.45f,cy+std::sin(angle)*h*.45f,1.1f);}g.setColour(Colour(0xffffe7bb));g.fillEllipse(cx-h*.12f,cy-h*.12f,h*.24f,h*.24f);}
    else if(t==DeEsserUnified||t==DriveUnified){for(int j=0;j<6;++j){float z=h*(.2f+.7f*std::sin((j+1)*.58f)*std::sin((j+1)*.58f));g.fillRoundedRectangle(x+j*w/6+1,y+h-z,w/6-2,z,1);}}
    else{for(int j=0;j<(t==Chorus?2:1);++j){juce::Path p;for(int i=0;i<=32;++i){float q=i/32.f,yy=cy+h*.32f*std::sin(q*12.56f+j*1.1f);if(!i)p.startNewSubPath(x,yy);else p.lineTo(x+w*q,yy);}g.strokePath(p,juce::PathStrokeType(1.2f));}}
}
}
