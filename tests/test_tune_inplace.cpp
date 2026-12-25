#include <SkellCore/backends/SkellyTuneBackend.h>
#include <cstdio>
#include <cstdlib>
#include <vector>
static void require(bool b,const char* s){if(!b){std::fprintf(stderr,"FAIL: %s\n",s);std::exit(1);}}
int main(){int cases=0;for(int sr:{44100,48000,96000,192000})for(int ch:{1,2}){
 skellcore::backends::SkellyTuneBackend a,b;a.prepare(sr,ch);b.prepare(sr,ch);require(a.latencySamples()==b.latencySamples(),"latency mismatch");
 std::vector<float> source[2],inplace[2],separate[2];int length=sr*2;for(int c=0;c<ch;++c){source[c].resize(length);for(int i=0;i<length;++i){double t=double(i)/sr;source[c][i]=(i<sr/8||(i>sr&&i<sr+sr/10))?0.f:float((c?.8:-1.)*(.2*std::sin(2*skelly::kPi*(i<sr?220:110)*t)+.03*std::sin(2*skelly::kPi*2100*t)));}inplace[c]=source[c];separate[c].resize(length);}
 for(int pos=0,block=0;pos<length;++block){const int n=std::min(length-pos,block%3==0?31:block%3==1?128:257);if(block%37==0){auto p=a.parameters();p.speedMs=block%74==0?1:35;p.mix=block%111==0?0:1;p.amount=.85f;a.setParameters(p);b.setParameters(p);}if(block==73){a.reset();b.reset();}float* dstA[]={inplace[0].data()+pos,ch==2?inplace[1].data()+pos:nullptr};const float* srcA[]={dstA[0],dstA[1]};const float* srcB[]={source[0].data()+pos,ch==2?source[1].data()+pos:nullptr};float* dstB[]={separate[0].data()+pos,ch==2?separate[1].data()+pos:nullptr};a.processBlock(srcA,dstA,n,ch);b.processBlock(srcB,dstB,n,ch);pos+=n;}
 for(int c=0;c<ch;++c){require(inplace[c]==separate[c],"in-place processing not bit-identical");for(float v:inplace[c])require(std::isfinite(v),"nonfinite output");}++cases;
 }std::printf("%d exact in-place/out-of-place rate/channel tests with resets and automation\n",cases);}
