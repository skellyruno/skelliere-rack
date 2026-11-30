// Offline audition, never used by the plugin. Compare archival formant/OS concepts
// with the exact live engines; don't promote based on a single fixture.
#include "../../research/FormantDoublerGradient.h"
#include "../../research/FormantDoublerEnvelope.h"
#include "../../research/ExciterShapedFir.h"
#include <fstream>
#include <cstdio>
#include <chrono>
using namespace skl;
using namespace skl::research;
static double db(double x){return 20*std::log10(std::max(1e-15,x));}
struct Bin{double a=0,b=0;void add(float x,double p){a+=x*std::cos(p);b+=x*std::sin(p);}double level(int n){return db(2*std::hypot(a,b)/n);}};
int main(int argc,char** argv){
 for(int sr:{44100,48000,96000,192000})for(int f:{2200,4200,6200,7800,10200,12500})for(float drive:{6.f,18.f}){
  ExciterCandidate base;base.prepare(sr);base.set(1000,drive,.6f,12000);
  ExciterShapedFir<97> compact;compact.prepare(sr);compact.set(1000,drive,.6f,12000);
  ExciterShapedFir<257> full;full.prepare(sr);full.set(1000,drive,.6f,12000);
  Bin fund[3],harm[3];const int third=std::abs((3*f+sr/2)%sr-sr/2),n=sr/10;
  for(int i=0;i<2*n;++i){const float v=.4f*std::sin(2*kPi*f*i/sr);const float y[]={base.process(0,v),compact.process(0,v),full.process(0,v)};if(i>=n)for(int k=0;k<3;++k){if(!std::isfinite(y[k]))return 3;fund[k].add(y[k],2*kPi*f*i/sr);harm[k].add(y[k],2*kPi*third*i/sr);}}
  printf("tone,%d,%d,%.0f,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",sr,f,drive,3*f>sr/2,fund[0].level(n),fund[1].level(n),fund[2].level(n),harm[0].level(n),harm[1].level(n),harm[2].level(n));
 }
 for(int k=1;k<argc;++k){std::ifstream in(argv[k],std::ios::binary|std::ios::ate);if(!in)return 2;std::vector<float>x(size_t(in.tellg())/4);in.seekg(0);in.read(reinterpret_cast<char*>(x.data()),x.size()*4);
  PitchDoublerCandidate base;base.prepare(48000);base.setVoices({PitchDoublerCandidate::Voice{18,35,-1,1},PitchDoublerCandidate::Voice{18,-35,1,1}},1);
  FormantDoublerGradient gradient;gradient.prepare(48000);FormantDoublerEnvelope envelope;envelope.prepare(48000);
  ExciterCandidate exc;exc.prepare(48000);exc.set(3500,9,.35f,12000);ExciterShapedFir<97> comp;comp.prepare(48000);comp.set(3500,9,.35f,12000);ExciterShapedFir<257> full;full.prepare(48000);full.set(3500,9,.35f,12000);
  std::ofstream out(std::string(argv[k])+".candidates",std::ios::binary);
  for(float v:x){auto a=base.process(v,v),b=gradient.process(v,v),c=envelope.process(v,v);float z[]={a[0],a[1],b[0],b[1],c[0],c[1],a[0]+.35f*(b[0]-a[0]),a[1]+.35f*(b[1]-a[1]),exc.process(0,v),comp.process(0,v),full.process(0,v)};for(float p:z)if(!std::isfinite(p))return 4;out.write(reinterpret_cast<char*>(z),sizeof(z));}
  printf("fixture,%d,%zu\n",k,x.size());
 }
}
