#include "../Source/KeySuggestion.h"
#include <cassert>
#include <cstdio>
using namespace skl;
int main(){constexpr int chords[2][4][3]={{{0,4,7},{5,9,0},{7,11,2},{0,4,7}},{{0,3,7},{5,8,0},{7,11,2},{0,3,7}}};
for(int sr:{24000,48000,96000})for(int mode=0;mode<2;++mode)for(int root=0;root<12;++root){KeyAnalyzer a(sr);const int n=a.windowSize();std::vector<float> l(n),r(n);for(int c=0;c<4;++c){for(int i=0;i<n;++i){double v=0;for(int note:chords[mode][c])v+=.1*std::sin(2*3.141592653589793*440*std::exp2((48+root+note-69)/12.)*i/sr);l[i]=float(v);r[i]=-l[i];}for(int repeat=0;repeat<3;++repeat)assert(a.add(l.data(),r.data()));}auto out=a.result();if(out.candidates[0].root!=root||out.candidates[0].mode!=mode){std::printf("FAIL %d %d %d => %d %d\n",sr,root,mode,out.candidates[0].root,out.candidates[0].mode);return 1;}}
KeyAnalyzer a(48000);std::vector<float>x(a.windowSize());for(int i=0;i<6;++i)assert(a.add(x.data()));assert(a.result().status==KeySuggestion::Status::insufficientAudio);for(int i=0;i<a.windowSize();++i)x[i]=float(.1*std::sin(2*3.141592653589793*440*i/48000));for(int i=0;i<6;++i)assert(a.add(x.data()));assert(a.result().status==KeySuggestion::Status::insufficientVariety);x[0]=NAN;assert(!a.add(x.data()));assert(KeyAnalyzer(0).windowSize()==0);std::puts("72 three-rate major/minor progressions, opposite stereo polarity, silence, single note, invalid input passed");}
