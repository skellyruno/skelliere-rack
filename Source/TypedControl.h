#pragma once
#include "Modules.h"
#include <cerrno>
#include <cstdlib>
#include <cctype>
#include <string>
#include <string_view>
#include <sstream>
#include <iomanip>
#include <locale>
namespace skl {
// Keep the editable number separate from rounded faceplate labels.
inline std::string typedControlText(const Knob& k,float normalized){
    const double real=std::clamp(double(toReal(k,normalized)),double(k.lo),double(k.hi));
    std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(10);
    if(k.unit==Unit::Pct||k.unit==Unit::Pan)out<<real*100.<<"%";
    else {out<<real;switch(k.unit){case Unit::Db:out<<" dB";break;case Unit::Hz:case Unit::LfoHz:out<<" Hz";break;case Unit::Ms:out<<" ms";break;case Unit::Sec:out<<" s";break;case Unit::Ratio:out<<":1";break;default:break;}}
    return out.str();
}
// Parse user-entered real values strictly; never treat an invalid suffix
// as zero or silently clamp an out-of-range entry to a different setting.
inline bool typedControlValue(const Knob& k,std::string text,float& normalized){
    if(k.steps||text.size()>80)return false;
    auto trim=[](std::string s){const auto a=s.find_first_not_of(" \t\r\n"),b=s.find_last_not_of(" \t\r\n");return a==std::string::npos?std::string():s.substr(a,b-a+1);};
    text=trim(text);for(char& c:text)c=char(std::tolower(static_cast<unsigned char>(c)));
    if(k.unit==Unit::Pan&&text=="center"){normalized=toNorm(k,0.f);return true;}
    if(k.unit==Unit::Hz&&std::string_view(k.label)=="HPF"&&text=="off"){normalized=toNorm(k,k.lo);return true;}
    int pan=0;if(k.unit==Unit::Pan&&!text.empty()&&(text[0]=='l'||text[0]=='r')){pan=text[0]=='l'?-1:1;text=trim(text.substr(1));}
    char* end=nullptr;errno=0;double value=std::strtod(text.c_str(),&end);
    if(end==text.c_str()||errno==ERANGE||!std::isfinite(value))return false;
    const auto suffix=trim(std::string(end));
    switch(k.unit){
        case Unit::Hz:case Unit::LfoHz:if(suffix=="khz"||suffix=="k")value*=1000.;else if(!suffix.empty()&&suffix!="hz")return false;break;
        case Unit::Ms:if(suffix=="s")value*=1000.;else if(suffix=="us")value*=.001;else if(!suffix.empty()&&suffix!="ms")return false;break;
        case Unit::Sec:if(suffix=="ms")value*=.001;else if(!suffix.empty()&&suffix!="s")return false;break;
        case Unit::Db:if(!suffix.empty()&&suffix!="db")return false;break;
        case Unit::Pct:if(!suffix.empty()&&suffix!="%")return false;value*=.01;break;
        case Unit::Ratio:if(!suffix.empty()&&suffix!=":1")return false;break;
        case Unit::Pan:if(!suffix.empty()&&suffix!="%")return false;if(pan)value=pan*value*.01;else if(suffix=="%")value*=.01;break;
        default:if(!suffix.empty())return false;break;
    }
    const double tolerance=std::max(1.e-6,1.e-7*std::abs(value));
    if(value<double(k.lo)-tolerance||value>double(k.hi)+tolerance)return false;
    normalized=toNorm(k,float(value));return true;
}
// Readout and typed entry reflect the exact consolidated echo DSP mode.
inline int echoMode(float normalized){return std::clamp(int(std::lround(normalized*4.f)),0,4);}
inline std::string echoTimeText(float n,int mode){
    static constexpr const char* notes[]={"1/16","1/8","1/8 D","1/4","1/4 D","1/2"};
    if(mode>=3)return notes[std::clamp(int(std::lround(n*5.f)),0,5)];
    const auto& k=info(EchoUnified).knobs[0];
    if(mode==2&&toReal(k,n)>120.f)return "120 ms";
    return typedControlText(k,n);
}
inline bool echoTimeValue(std::string text,int mode,float& n){
    if(mode>=3){std::string clean;for(unsigned char c:text)if(!std::isspace(c))clean+=char(std::tolower(c));
        static constexpr const char* notes[]={"1/16","1/8","1/8d","1/4","1/4d","1/2"};
        for(int i=0;i<6;++i){if(clean==notes[i]){n=float(i)/5.f;return true;}}
        return false;}
    const auto& k=info(EchoUnified).knobs[0];float candidate;
    if(!typedControlValue(k,text,candidate)||(mode==2&&toReal(k,candidate)>120.001f))return false;
    n=candidate;return true;
}
}
