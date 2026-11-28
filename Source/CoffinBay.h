#pragma once
#include "Look.h"
#include "CoffinGeometry.h"
namespace skl::ui {
// The real JUCE empty-bay component uses these physical surfaces. Keep the
// silhouette and texture deterministic and the moving area small.
inline juce::Path coffinPath(juce::Rectangle<float> r){
    juce::Path p;bool first=true;
    for(auto v:coffin::outline){const float x=r.getX()+v.x*r.getWidth(),y=r.getY()+v.y*r.getHeight();if(first){p.startNewSubPath(x,y);first=false;}else p.lineTo(x,y);}
    p.closeSubPath();return p;
}
inline void coffinMetal(Graphics& g,juce::Rectangle<float> r,Colour top,Colour bottom,float grain){
    juce::Graphics::ScopedSaveState saved(g);const auto p=coffinPath(r);g.reduceClipRegion(p);
    juce::ColourGradient metal(top,r.getX(),r.getY(),bottom,r.getRight(),r.getBottom(),false);
    metal.addColour(.38,top.interpolatedWith(bottom,.37f));metal.addColour(.52,top.interpolatedWith(bottom,.75f));
    g.setGradientFill(metal);g.fillRect(r);paintBrushed(g,r,grain);
}
inline void coffinRim(Graphics& g,juce::Rectangle<float> r,float thickness){
    coffinMetal(g,r,Colour(0xffd0bb91),Colour(0xff3c3024),.55f);
    const auto inner=r.reduced(thickness,thickness*1.18f);
    g.setColour(Colour(0xff100e0c));g.fillPath(coffinPath(inner));
    const auto& v=coffin::outline;
    // Directional edge faces, not a uniform outline: upper/left catches the
    // softbox, lower/right is the dark return of the machined chamfer.
    for(size_t i=0;i<v.size();++i){const auto a=v[i],b=v[(i+1)%v.size()];
        auto pt=[](juce::Rectangle<float> q,coffin::Point p){return juce::Point<float>{q.getX()+q.getWidth()*p.x,q.getY()+q.getHeight()*p.y};};
        const auto A=pt(r,a),B=pt(r,b),C=pt(inner,b),D=pt(inner,a);juce::Path face;face.startNewSubPath(A);face.lineTo(B);face.lineTo(C);face.lineTo(D);face.closeSubPath();
        const Colour hi=i==0||i>=4?Colour(0xffe0c8a4):Colour(0xff82694d),lo=i==0||i>=4?Colour(0xff71604b):Colour(0xff2c251d);
        g.setGradientFill(juce::ColourGradient(hi,A.x,A.y,lo,C.x,C.y,false));g.fillPath(face);
    }
    g.setColour(Colour(0xffe2d0b3).withAlpha(.48f));g.strokePath(coffinPath(r),juce::PathStrokeType(.65f));
    g.setColour(Colour(0xff070605).withAlpha(.9f));g.strokePath(coffinPath(inner),juce::PathStrokeType(1.f));
}
inline void paintCoffinBody(Graphics& g,juce::Rectangle<float> r){
    const auto body=coffinPath(r);
    for(int i=7;i>=0;--i){g.setColour(Colour(0xff050403).withAlpha(.045f+(.022f*(7-i))));g.fillPath(coffinPath(r.expanded(i*.45f).translated(1.5f,4.f+i*.5f)));}
    g.setColour(Colour(0xff15110d));g.fillPath(body,juce::AffineTransform::translation(1.5f,4.f));
    coffinRim(g,r,4.2f);
    const auto cavity=r.reduced(6.f,7.f);
    coffinMetal(g,cavity,Colour(0xff362b25),Colour(0xff100e0d),.22f);
    g.setColour(Colour(0xff0a0807));g.strokePath(coffinPath(cavity),juce::PathStrokeType(1.6f));
    // A smaller velvet-dark fitted well, rim highlights and shadow beneath
    // the sculpted engraving. The skeleton uses the established rack art.
    const auto well=cavity.reduced(3.f,4.f);
    g.setGradientFill(juce::ColourGradient(Colour(0xff312925),well.getCentreX(),well.getCentreY(),Colour(0xff100d0c),well.getRight(),well.getBottom(),true));g.fillPath(coffinPath(well));
    g.setColour(Colour(0xff988164).withAlpha(.32f));g.strokePath(coffinPath(well),juce::PathStrokeType(.7f));
}
inline void paintCoffinLid(Graphics& g,juce::Rectangle<float> r){
    coffinRim(g,r,3.7f);
    const auto face=r.reduced(5.2f,6.2f);coffinMetal(g,face,Colour(0xff63594a),Colour(0xff24221e),.82f);
    const auto inset=face.reduced(3.f,4.f);coffinMetal(g,inset,Colour(0xff3f3b34),Colour(0xff211f1b),.55f);
    g.setColour(Colour(0xff110e0b));g.strokePath(coffinPath(inset),juce::PathStrokeType(1.15f));
    g.setColour(Colour(0xffad9a7b).withAlpha(.43f));g.strokePath(coffinPath(inset.reduced(1.3f)),juce::PathStrokeType(.75f));
    const float cx=r.getCentreX(),cy=r.getY()+r.getHeight()*.48f;
    const auto badge=juce::Rectangle<float>(cx-17.f,cy-17.f,34.f,34.f);
    g.setColour(Colour(0xff080706).withAlpha(.8f));g.fillEllipse(badge.expanded(1.f).translated(0,2.f));
    g.setGradientFill(juce::ColourGradient(Colour(0xffddc8a2),badge.getX(),badge.getY(),Colour(0xff403326),badge.getRight(),badge.getBottom(),false));g.fillEllipse(badge);
    g.setColour(Colour(0xff171510));g.fillEllipse(badge.reduced(2.7f));
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff524739),badge.getY()+4,Colour(0xff191713),badge.getBottom()-4));g.fillEllipse(badge.reduced(4.f));
    // Same raised + affordance as the old bay, but seated in a turned bezel.
    g.setColour(Colour(0xff0a0806));g.drawLine(cx-6,cy+1,cx+6,cy+1,2.4f);g.drawLine(cx,cy-5,cx,cy+7,2.4f);
    g.setColour(Colour(0xffd8c5a0));g.drawLine(cx-6,cy,cx+6,cy,1.4f);g.drawLine(cx,cy-6,cx,cy+6,1.4f);
    const auto crest=juce::Rectangle<float>(cx-7.f,r.getY()+18.f,14.f,19.f);paintMonogram(g,crest,Colour(0xffbba988).withAlpha(.70f));
}
inline void paintCoffinHinges(Graphics& g,juce::Rectangle<float> r){
    // Small turned hinge barrels with separate caps, not floating rectangles.
    for(float y:{.34f,.72f}){auto h=juce::Rectangle<float>(r.getX()-3.5f,r.getY()+r.getHeight()*y,7.f,12.f);g.setColour(Colour(0xff080605));g.fillRoundedRectangle(h.expanded(1.f).translated(.6f,1.f),2.f);
        g.setGradientFill(juce::ColourGradient(Colour(0xff3d3023),h.getX(),h.getY(),Colour(0xff8d7452),h.getRight(),h.getY(),false));g.fillRoundedRectangle(h,2.f);
        g.setColour(Colour(0xffd9c09b).withAlpha(.8f));g.fillRect(h.withX(h.getX()+2.f).withWidth(1.2f).reduced(0,1.4f));g.setColour(Colour(0xff261e17));g.drawHorizontalLine(int(h.getCentreY()),h.getX(),h.getRight());}
}
inline void paintProjectedCoffinLid(Graphics& g,juce::Rectangle<float> r,float amount){
    const auto p=coffin::project(amount);const auto local=r.withZeroOrigin();
    const juce::AffineTransform projection(p.cosine,0,r.getX(),-p.skew,1,r.getY());
    // Thickness is projected in the same direction as the hinged plate.
    const auto depth=p.point(0,0,4.4f);const auto transform=projection.translated(depth.x,depth.y);
    g.setColour(Colour(0xff30261c));g.fillPath(coffinPath(local),transform);
    g.setColour(Colour(0xff8b7558));g.strokePath(coffinPath(local),juce::PathStrokeType(1.2f),transform);
    // Cache the machined face at 2x once; each animated frame only projects
    // a small raster and the thickness silhouette, not the metal texture.
    static const auto face=[] {juce::Image image(juce::Image::ARGB,212,350,true,juce::SoftwareImageType());Graphics cg(image);cg.addTransform(juce::AffineTransform::scale(2.f));paintCoffinLid(cg,{0,0,106.f,175.f});return image;}();
    juce::Graphics::ScopedSaveState saved(g);g.addTransform(projection);g.setOpacity(1.f);g.drawImage(face,local);
}
}
