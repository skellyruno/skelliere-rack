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
// A small cast-metal skeleton relief, proportioned to the tapered cavity.
// Unlike a line icon, each major bone has a shaded body and recessed joins.
inline void paintCoffinRelief(Graphics& g,juce::Rectangle<float> r){
    juce::Graphics::ScopedSaveState saved(g);
    const float scale=std::min(r.getWidth()/60.f,r.getHeight()/138.f);
    if(scale<=0.f)return;
    g.addTransform(juce::AffineTransform::scale(scale).translated(r.getCentreX()-30.f*scale,r.getCentreY()-69.f*scale));
    const Colour dark(0xff594b3c),mid(0xffb0a084),light(0xffe4d1ad),cavity(0xff201a15);
    auto cast=[&](const juce::Path& p,juce::Rectangle<float> bounds){
        g.setColour(Colour(0xff080605).withAlpha(.78f));g.fillPath(p,juce::AffineTransform::translation(.9f,1.3f));
        juce::ColourGradient metal(light,bounds.getX(),bounds.getY(),dark,bounds.getRight(),bounds.getBottom(),false);metal.addColour(.46,mid);g.setGradientFill(metal);g.fillPath(p);
        g.setColour(light.withAlpha(.40f));g.strokePath(p,juce::PathStrokeType(.48f));
    };
    auto bone=[&](float x,float y,float xx,float yy,float width){
        juce::Path p;p.startNewSubPath(x,y);p.lineTo(xx,yy);
        g.setColour(dark);g.strokePath(p,juce::PathStrokeType(width,juce::PathStrokeType::curved,juce::PathStrokeType::rounded),juce::AffineTransform::translation(.75f,.85f));
        g.setColour(mid);g.strokePath(p,juce::PathStrokeType(width,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
        g.setColour(light.withAlpha(.78f));g.strokePath(p,juce::PathStrokeType(std::max(.55f,width*.34f),juce::PathStrokeType::curved,juce::PathStrokeType::rounded),juce::AffineTransform::translation(-.46f,-.35f));
    };
    auto joint=[&](float x,float y,float radius){auto q=juce::Rectangle<float>(x-radius,y-radius,radius*2,radius*2);g.setGradientFill(juce::ColourGradient(light,x-radius*.4f,y-radius*.6f,dark,x+radius,y+radius,true));g.fillEllipse(q);};
    // Spine and narrow clavicles; retain independent rib cavities.
    for(int j=0;j<11;++j){const float y=31.f+j*4.f;auto q=juce::Rectangle<float>(27.6f,y,4.8f,3.1f);g.setGradientFill(juce::ColourGradient::vertical(light,y,dark,y+3.1f));g.fillRoundedRectangle(q,.9f);}
    for(float d:{-1.f,1.f}){
        bone(30+d*2,35,30+d*15,38,2.3f);joint(30+d*16,39,2.8f);
        for(int j=0;j<7;++j){const float y=39.f+4.f*j,span=12.4f-std::max(0,j-2)*1.1f;juce::Path rib;rib.startNewSubPath(30+d*1.4f,y);rib.cubicTo(30+d*span*.9f,y-4.f,30+d*span,y+4.f,30+d*2.8f,y+6.f);
            g.setColour(dark);g.strokePath(rib,juce::PathStrokeType(2.5f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded),juce::AffineTransform::translation(.7f,.7f));g.setColour(mid);g.strokePath(rib,juce::PathStrokeType(2.3f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));g.setColour(light.withAlpha(.70f));g.strokePath(rib,juce::PathStrokeType(.8f),juce::AffineTransform::translation(-.35f,-.35f));}
    }
    bone(30,39,30,63,2.1f);
    // Sculpted iliac wings and dark obturator foramina.
    juce::Path pelvis;pelvis.startNewSubPath(30,78);pelvis.cubicTo(21,69,16,72,19,82);pelvis.cubicTo(21,89,27,90,30,85);pelvis.cubicTo(33,90,39,89,41,82);pelvis.cubicTo(44,72,39,69,30,78);pelvis.closeSubPath();cast(pelvis,{18,70,24,20});
    g.setColour(cavity);g.fillEllipse(23,80,4.7f,5.8f);g.fillEllipse(32.3f,80,4.7f,5.8f);
    for(float d:{-1.f,1.f}){
        const float hip=30+d*7,knee=30+d*5,ankle=30+d*4;
        joint(hip,88,3.0f);bone(hip,88,knee,108,4.0f);joint(knee,108,2.8f);
        bone(knee-1.0f,110,ankle-1.0f,130,2.5f);bone(knee+1.8f,110,ankle+1.5f,130,1.35f);joint(ankle,130,1.7f);bone(ankle,131,ankle+d*5,134,2.3f);
        // Forearms crossed over the lower sternum, with two long bones and
        // small finger grooves. Arms stay inside the coffin shoulder.
        const float shoulder=30+d*16,elbow=30+d*18,wrist=30-d*3;
        bone(shoulder,40,elbow,62,3.6f);joint(elbow,62,2.4f);
        bone(elbow,62,wrist,69,2.4f);bone(elbow+d*.9f,64,wrist,71,1.2f);joint(wrist,70,1.8f);
        for(int j=0;j<3;++j)bone(wrist,69+j*.9f,wrist-d*4.1f,69+j*1.1f,.9f);
    }
    // Solid cranial vault, cheekbones, separate mandible and engraved teeth.
    juce::Path skull;skull.startNewSubPath(21,23);skull.cubicTo(16,19,16,7,22,4);skull.cubicTo(26,1,34,1,38,4);skull.cubicTo(44,7,44,19,39,23);skull.lineTo(36,25);skull.lineTo(35,28);skull.lineTo(25,28);skull.lineTo(24,25);skull.closeSubPath();cast(skull,{16,1,28,28});
    juce::Path jaw;jaw.startNewSubPath(23,23);jaw.lineTo(25,29);jaw.quadraticTo(30,33,35,29);jaw.lineTo(37,23);jaw.lineTo(34.5f,25.5f);jaw.lineTo(25.5f,25.5f);jaw.closeSubPath();cast(jaw,{23,23,14,10});
    for(float d:{-1.f,1.f}){const float x=30+d*5.5f;g.setColour(cavity);g.fillEllipse(x-3.6f,12.6f,7.2f,6.7f);g.setColour(light.withAlpha(.56f));g.drawEllipse(x-3.9f,12.2f,7.8f,7.5f,.6f);}
    juce::Path nose;nose.addTriangle(30,17.7f,27.7f,22.1f,32.3f,22.1f);g.setColour(cavity);g.fillPath(nose);g.drawLine(25.8f,25.5f,34.2f,25.5f,.8f);
    for(int j=0;j<5;++j)g.drawVerticalLine(26+j*2,24.2f,28.4f);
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
    // Leaf plates are part of the moving lid, so the lower hinge cannot
    // float beside the taper. The pin itself remains stationary.
    for(float f:coffin::hingeHeights){const float edge=coffin::leftEdge(f)*r.getWidth();const float y=r.getY()+r.getHeight()*f;
        auto leaf=juce::Rectangle<float>(r.getX(),y-3.7f,edge+9.f,7.4f);
        g.setGradientFill(juce::ColourGradient::vertical(Colour(0xffaa9270),leaf.getY(),Colour(0xff594637),leaf.getBottom()));g.fillRoundedRectangle(leaf,1.5f);g.setColour(Colour(0xffd6bb91).withAlpha(.68f));g.drawRoundedRectangle(leaf,1.5f,.6f);paintScrew(g,leaf.getRight()-3.5f,leaf.getCentreY(),2.2f,.9f);
    }
}
inline void paintCoffinHinges(Graphics& g,juce::Rectangle<float> r){
    // Small turned hinge barrels with separate caps, not floating rectangles.
    for(float y:coffin::hingeHeights){const float cy=r.getY()+r.getHeight()*y;auto h=juce::Rectangle<float>(r.getX()-3.5f,cy-6.f,7.f,12.f);g.setColour(Colour(0xff080605));g.fillRoundedRectangle(h.expanded(1.f).translated(.6f,1.f),2.f);
        g.setGradientFill(juce::ColourGradient(Colour(0xff3d3023),h.getX(),h.getY(),Colour(0xff8d7452),h.getRight(),h.getY(),false));g.fillRoundedRectangle(h,2.f);
        g.setColour(Colour(0xffd9c09b).withAlpha(.8f));g.fillRect(h.withX(h.getX()+2.f).withWidth(1.2f).reduced(0,1.4f));g.setColour(Colour(0xff261e17));g.drawHorizontalLine(int(h.getCentreY()),h.getX(),h.getRight());}
}
inline void paintCoffinMounts(Graphics& g,juce::Rectangle<float> r){
    for(float f:coffin::hingeHeights){const float edge=coffin::leftEdge(f)*r.getWidth(),cy=r.getY()+r.getHeight()*f;
        auto bracket=juce::Rectangle<float>(r.getX()-2.f,cy-5.f,edge+8.f,10.f);
        g.setColour(Colour(0xff100c08).withAlpha(.85f));g.fillRoundedRectangle(bracket.translated(.8f,1.5f),2.f);
        g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff9a8263),bracket.getY(),Colour(0xff45372a),bracket.getBottom()));g.fillRoundedRectangle(bracket,1.5f);
        g.setColour(Colour(0xffbfa582).withAlpha(.64f));g.drawRoundedRectangle(bracket,1.5f,.7f);paintScrew(g,bracket.getRight()-3.1f,cy,2.f,.6f);
    }
}
inline void paintProjectedCoffinLid(Graphics& g,juce::Rectangle<float> r,float amount){
    const auto p=coffin::project(amount);const auto local=r.withZeroOrigin();
    const juce::AffineTransform projection(p.cosine,0,r.getX(),-p.skew,1,r.getY());
    // Thickness is projected in the same direction as the hinged plate.
    const auto depth=p.point(0,0,4.4f);const auto transform=projection.translated(depth.x,depth.y);
    g.setColour(Colour(0xff30261c));g.fillPath(coffinPath(local),transform);
    // Join the projected front and rear contours with actual side faces.
    // The narrower open silhouette now reads as solid metal rather than
    // two offset outlines, and remains legible before the fully open stop.
    for(size_t i=0;i<coffin::outline.size();++i){const auto a=coffin::outline[i],b=coffin::outline[(i+1)%coffin::outline.size()];
        auto pt=[&](coffin::Point v,float z){auto q=p.point(v.x*r.getWidth(),v.y*r.getHeight(),z);return juce::Point<float>(r.getX()+q.x,r.getY()+q.y);};
        const auto A=pt(a,0),B=pt(b,0),C=pt(b,4.4f),D=pt(a,4.4f);juce::Path side;side.startNewSubPath(A);side.lineTo(B);side.lineTo(C);side.lineTo(D);side.closeSubPath();
        g.setGradientFill(juce::ColourGradient(Colour(0xffa89272),A.x,A.y,Colour(0xff3a3024),D.x,D.y,false));g.fillPath(side);
    }
    g.setColour(Colour(0xffa18b6a).withAlpha(.8f));g.strokePath(coffinPath(local),juce::PathStrokeType(.65f),transform);
    // Cache the machined face at 2x once; each animated frame only projects
    // a small raster and the thickness silhouette, not the metal texture.
    static const auto face=[] {juce::Image image(juce::Image::ARGB,212,350,true,juce::SoftwareImageType());Graphics cg(image);cg.addTransform(juce::AffineTransform::scale(2.f));paintCoffinLid(cg,{0,0,106.f,175.f});return image;}();
    juce::Graphics::ScopedSaveState saved(g);g.addTransform(projection);g.setOpacity(1.f);g.setImageResamplingQuality(Graphics::highResamplingQuality);g.drawImage(face,local);
}
}
