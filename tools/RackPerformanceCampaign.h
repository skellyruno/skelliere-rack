#pragma once
// Test-only, opt-in native capture; no change to shipping processor/editor.
#include <iomanip>
#include <cstdlib>
#include <cerrno>

static bool performanceInt(const char* text,int& out) {
    char* end=nullptr;errno=0;const auto v=std::strtol(text,&end,10);
    if(errno||end==text||*end||v<0||v>10000)return false;
    out=int(v);return true;
}
// Metadata inventory: candidacy only, not proof a custom editor binds this knob.
static int performanceInventory() {
    std::puts("type\tknob\teffect\tlabel\tdefault\tcategory\tavailable");
    for(int t=1;t<skl::kNumRackTypes;++t) {
        const auto& info=skl::info(t);
        for(int k=0;k<info.numKnobs;++k)if(info.knobs[k].steps==0)
            std::printf("%d\t%d\t%s\t%s\t%.9g\t%d\t%d\n",t,k,skl::displayName(t),info.knobs[k].label,
                skl::defaultNorm(t,k),int(info.cat),int(skl::catalogVisible(t)));
    }
    return 0;
}
static int captureModulePerformance(const char* input,const char* planPath,const char* directory,
                                    const char* typeText,const char* knobText,const char* scaleText) {
    int type=0,key=0,scale=0;
    if(!performanceInt(typeText,type)||!performanceInt(knobText,key)||!performanceInt(scaleText,scale)
       ||type<=skl::Empty||type>=skl::kNumRackTypes||!skl::importedAvailable(type)
       ||key>=skl::info(type).numKnobs||skl::info(type).knobs[key].steps!=0||scale<1||scale>4)return 2;
    constexpr int frames=120,samplesPerFrame=1600,channels=2;
    std::array<float,frames> plan{};
    std::ifstream commands(planPath);
    for(int i=0;i<frames;++i){
        if(!(commands>>plan[size_t(i)])||!std::isfinite(plan[size_t(i)])||plan[size_t(i)]<.1f||plan[size_t(i)]>.9f
            ||(i&&std::abs(plan[size_t(i)]-plan[size_t(i-1)])>.12001f))return 2;
    }
    std::string extra;if(commands>>extra)return 2;
    auto limits=std::minmax_element(plan.begin(),plan.end());if(*limits.second-*limits.first<.05f)return 2;
    std::ifstream in(input,std::ios::binary|std::ios::ate);
    std::vector<float> signal(size_t(frames*samplesPerFrame*channels));
    const auto bytes=std::streamoff(signal.size()*sizeof(float));
    if(!in||in.tellg()!=bytes)return 2;in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(signal.data()),bytes))return 2;
    double energy=0;for(auto x:signal){if(!std::isfinite(x)||std::abs(x)>1.f)return 2;energy+=double(x)*x;}
    if(energy<1.e-8)return 2;
    juce::ScopedJuceInitialiser_GUI gui;
    auto storage=std::make_unique<SkellierProcessor>();auto& p=*storage;
    p.clearRack();if(!p.addModule(type,0))return 1;p.prepareToPlay(48000.,512);p.editorScale.store(1.f);
    SkellierEditor editor(p);skl::ui::RackUI* ui=nullptr;skl::ui::SlotComponent* slot=nullptr;
    visit(editor,[&](juce::Component& c){if(auto* u=dynamic_cast<skl::ui::RackUI*>(&c))ui=u;
        if(auto* s=dynamic_cast<skl::ui::SlotComponent*>(&c);s&&s->currentType()==type)slot=s;});
    if(!ui||!slot||!ui->onScale)return 1;
    ui->onScale(1.f);ui->setEditMode(false);ui->setLibraryVisible(true);ui->revealSlot(0);slot->setArtworkChoice(1);
    skl::ui::KnobCell* control=nullptr;int matches=0;
    const juce::String label(skl::info(type).knobs[key].label);
    visit(*slot,[&](juce::Component& c){if(auto* cell=dynamic_cast<skl::ui::KnobCell*>(&c);cell&&cell->slider.getTitle().equalsIgnoreCase(label)){
        control=cell;++matches;}});
    auto* parameter=p.apvts.getParameter(SkellierProcessor::knobId(0,key));
    // The generic path refuses special/custom bindings rather than inferring a control.
    if(matches!=1||!control||!parameter||!ui->slotIsFullyVisible(0))return 3;
    const auto roi=slot->getLocalArea(control,control->getLocalBounds());
    if(roi.isEmpty()||!slot->getLocalBounds().contains(roi))return 3;
    const auto output=juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(directory));
    if(output.exists()&&(!output.isDirectory()||output.getNumberOfChildFiles(juce::File::findFilesAndDirectories)!=0))return 2;
    if(output.createDirectory().failed())return 1;
    std::ofstream trace(output.getChildFile("events.csv").getFullPathName().toStdString());
    std::ofstream dry(output.getChildFile("dry.f32").getFullPathName().toStdString(),std::ios::binary);
    std::ofstream wet(output.getChildFile("processed.f32").getFullPathName().toStdString(),std::ios::binary);
    if(!trace||!dry||!wet)return 1;
    trace<<std::setprecision(9)<<"frame,sample,requested,readback,changed_pixels\n";
    juce::AudioBuffer<float> block(2,400);juce::MidiBuffer midi;std::array<float,800> interleaved{};
    juce::Image previous;int changes=0,fw=0,fh=0,cw=0,ch=0;double diff=0;float peak=0;
    for(int frame=0;frame<frames;++frame){
        const float v=plan[size_t(frame)];control->slider.setValue(v,juce::sendNotificationSync);
        if(std::abs(parameter->getValue()-v)>1.e-4f)return 3;
        for(int chunk=0;chunk<4;++chunk){
            const size_t offset=size_t((frame*samplesPerFrame+chunk*400)*channels);
            for(int i=0;i<400;++i)for(int c=0;c<2;++c)block.setSample(c,i,signal[offset+size_t(i*2+c)]);
            dry.write(reinterpret_cast<const char*>(signal.data()+offset),sizeof(interleaved));midi.clear();p.processBlock(block,midi);
            for(int i=0;i<400;++i)for(int c=0;c<2;++c){const size_t k=size_t(i*2+c);const float y=block.getSample(c,i);
                if(!std::isfinite(y))return 1;peak=std::max(peak,std::abs(y));const double d=double(y)-signal[offset+k];diff+=d*d;interleaved[k]=y;}
            wet.write(reinterpret_cast<const char*>(interleaved.data()),sizeof(interleaved));
        }
        ui->clearNotice();ui->refreshLiveState();
        if(slot->currentType()!=type||slot->getLocalArea(control,control->getLocalBounds())!=roi)return 3;
        auto image=slot->createComponentSnapshot(slot->getLocalBounds(),true,float(scale));
        if(!image.isValid())return 1;
        if(!frame){fw=image.getWidth();fh=image.getHeight();}
        if(image.getWidth()!=fw||image.getHeight()!=fh)return 1;
        int changed=0;if(previous.isValid())for(int y=roi.getY()*scale;y<roi.getBottom()*scale;y+=2)
            for(int x=roi.getX()*scale;x<roi.getRight()*scale;x+=2)changed+=image.getPixelAt(x,y)!=previous.getPixelAt(x,y);
        changes+=changed>0;previous=image;
        const auto name="focus-"+juce::String(frame).paddedLeft('0',4)+".png";
        if(!skellcore::ui::headless::writePng(image,output.getChildFile(name)))return 1;
        // True 3840-wide source render, not upscaling; retain the full effect in context.
        if(frame==0||frame==frames-1){auto context=editor.createComponentSnapshot(editor.getLocalBounds(),true,3840.f/editor.getWidth());
            if(!context.isValid()||context.getWidth()!=3840)return 1;
            cw=context.getWidth();ch=context.getHeight();
            if(!skellcore::ui::headless::writePng(context,output.getChildFile(frame==0?"context-first.png":"context-last.png")))return 1;}
        trace<<frame<<','<<frame*samplesPerFrame<<','<<v<<','<<parameter->getValue()<<','<<changed<<'\n';
    }
    trace.close();dry.close();wet.close();
    if(!trace||!dry||!wet||changes<4||diff<1.e-6||output.getChildFile("dry.f32").getSize()!=bytes||output.getChildFile("processed.f32").getSize()!=bytes)return 1;
    std::ofstream meta(output.getChildFile("take.json").getFullPathName().toStdString());
    meta<<std::setprecision(9)<<"{\"version\":1,\"type\":"<<type<<",\"knob\":"<<key<<",\"scale\":"<<scale
        <<",\"fps\":30,\"frames\":120,\"sample_rate\":48000,\"focus\":["<<fw<<','<<fh<<"],\"context\":["<<cw<<','<<ch
        <<"],\"control\":["<<roi.getX()*scale<<','<<roi.getY()*scale<<','<<roi.getWidth()*scale<<','<<roi.getHeight()*scale
        <<"],\"changed_frames\":"<<changes<<",\"peak\":"<<peak<<",\"difference_energy\":"<<diff<<",\"latency\":"<<p.getLatencySamples()<<"}\n";
    meta.close();p.releaseResources();return meta?0:1;
}

// Multiple attached continuous controls, test-only. Legacy capture contract unchanged.
static int captureMultiPerformance(const char* input,const char* planPath,const char* directory,
                                    const char* typeText,const char* keysText,const char* scaleText) {
    int type=0,scale=0;
    if(!performanceInt(typeText,type)||!performanceInt(scaleText,scale)||type<=skl::Empty||type>=skl::kNumRackTypes||!skl::importedAvailable(type)||scale<1||scale>2)return 2;
    auto keys=juce::StringArray::fromTokens(juce::String(keysText),",", "");
    const int count=keys.size();if(count<2||count>3)return 2;
    std::array<int,3> ids{};
    for(int j=0;j<count;++j){if(!performanceInt(keys[j].toRawUTF8(),ids[size_t(j)])||ids[size_t(j)]>=skl::info(type).numKnobs||skl::info(type).knobs[ids[size_t(j)]].steps!=0)return 2;
        for(int k=0;k<j;++k)if(ids[size_t(j)]==ids[size_t(k)])return 2;}
    constexpr int frames=120,samplesPerFrame=1600,channels=2;
    std::array<std::array<float,3>,frames> plan{};std::ifstream commands(planPath);
    for(int i=0;i<frames;++i)for(int j=0;j<count;++j){auto& v=plan[size_t(i)][size_t(j)];
        if(!(commands>>v)||!std::isfinite(v)||v<.1f||v>.9f||(i&&std::abs(v-plan[size_t(i-1)][size_t(j)])>.06001f))return 2;}
    std::string extra;if(commands>>extra)return 2;
    for(int j=0;j<count;++j){float lo=1.f,hi=0.f;for(const auto& row:plan){lo=std::min(lo,row[size_t(j)]);hi=std::max(hi,row[size_t(j)]);}if(hi-lo<.05f)return 2;}
    std::ifstream in(input,std::ios::binary|std::ios::ate);
    std::vector<float> signal(size_t(frames*samplesPerFrame*channels));
    const auto bytes=std::streamoff(signal.size()*sizeof(float));
    if(!in||in.tellg()!=bytes)return 2;in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(signal.data()),bytes))return 2;
    double energy=0;for(auto x:signal){if(!std::isfinite(x)||std::abs(x)>1.f)return 2;energy+=double(x)*x;}
    if(energy<1.e-8)return 2;
    juce::ScopedJuceInitialiser_GUI gui;
    auto storage=std::make_unique<SkellierProcessor>();auto& p=*storage;
    p.clearRack();if(!p.addModule(type,0))return 1;p.prepareToPlay(48000.,512);p.editorScale.store(1.f);
    SkellierEditor editor(p);skl::ui::RackUI* ui=nullptr;skl::ui::SlotComponent* slot=nullptr;
    visit(editor,[&](juce::Component& c){if(auto* u=dynamic_cast<skl::ui::RackUI*>(&c))ui=u;
        if(auto* s=dynamic_cast<skl::ui::SlotComponent*>(&c);s&&s->currentType()==type)slot=s;});
    if(!ui||!slot||!ui->onScale)return 1;
    ui->onScale(1.f);ui->setEditMode(false);ui->setLibraryVisible(true);ui->revealSlot(0);slot->setArtworkChoice(1);
    std::array<skl::ui::KnobCell*,3> controls{};std::array<juce::RangedAudioParameter*,3> parameters{};
    std::array<juce::Rectangle<int>,3> rois{};
    for(int j=0;j<count;++j){const auto z=size_t(j);const int key=ids[z];int matches=0;
        const juce::String label(skl::info(type).knobs[key].label);
        visit(*slot,[&](juce::Component& c){if(auto* cell=dynamic_cast<skl::ui::KnobCell*>(&c);cell&&cell->slider.getTitle().equalsIgnoreCase(label)){controls[z]=cell;++matches;}});
        parameters[z]=p.apvts.getParameter(SkellierProcessor::knobId(0,key));
        if(matches!=1||!controls[z]||!parameters[z]||!ui->slotIsFullyVisible(0))return 3;
        rois[z]=slot->getLocalArea(controls[z],controls[z]->getLocalBounds());
        if(rois[z].isEmpty()||!slot->getLocalBounds().contains(rois[z]))return 3;
    }
    const auto output=juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(directory));
    if(output.exists()&&(!output.isDirectory()||output.getNumberOfChildFiles(juce::File::findFilesAndDirectories)!=0))return 2;
    if(output.createDirectory().failed())return 1;
    std::ofstream trace(output.getChildFile("events.csv").getFullPathName().toStdString());
    std::ofstream dry(output.getChildFile("dry.f32").getFullPathName().toStdString(),std::ios::binary);
    std::ofstream wet(output.getChildFile("processed.f32").getFullPathName().toStdString(),std::ios::binary);
    if(!trace||!dry||!wet)return 1;
    trace<<std::setprecision(9)<<"frame,sample,key,requested,readback,changed_pixels\n";
    juce::AudioBuffer<float> block(2,400);juce::MidiBuffer midi;std::array<float,800> interleaved{};
    juce::Image previous;std::array<int,3> changes{};int fw=0,fh=0,cw=0,ch=0;double diff=0;float peak=0;
    for(int frame=0;frame<frames;++frame){
        for(int j=0;j<count;++j){auto z=size_t(j);const float v=plan[size_t(frame)][z];controls[z]->slider.setValue(v,juce::sendNotificationSync);}
        for(int j=0;j<count;++j)if(std::abs(parameters[size_t(j)]->getValue()-plan[size_t(frame)][size_t(j)])>1.e-4f)return 3;
        for(int chunk=0;chunk<4;++chunk){
            const size_t offset=size_t((frame*samplesPerFrame+chunk*400)*channels);
            for(int i=0;i<400;++i)for(int c=0;c<2;++c)block.setSample(c,i,signal[offset+size_t(i*2+c)]);
            dry.write(reinterpret_cast<const char*>(signal.data()+offset),sizeof(interleaved));midi.clear();p.processBlock(block,midi);
            for(int i=0;i<400;++i)for(int c=0;c<2;++c){const size_t k=size_t(i*2+c);const float y=block.getSample(c,i);
                if(!std::isfinite(y))return 1;peak=std::max(peak,std::abs(y));const double d=double(y)-signal[offset+k];diff+=d*d;interleaved[k]=y;}
            wet.write(reinterpret_cast<const char*>(interleaved.data()),sizeof(interleaved));
        }
        ui->clearNotice();ui->refreshLiveState();
        if(slot->currentType()!=type)return 3;
        for(int j=0;j<count;++j)if(slot->getLocalArea(controls[size_t(j)],controls[size_t(j)]->getLocalBounds())!=rois[size_t(j)])return 3;
        auto image=slot->createComponentSnapshot(slot->getLocalBounds(),true,float(scale));
        if(!image.isValid())return 1;
        if(!frame){fw=image.getWidth();fh=image.getHeight();}
        if(image.getWidth()!=fw||image.getHeight()!=fh)return 1;
        for(int j=0;j<count;++j){const auto z=size_t(j);const auto roi=rois[z];int changed=0;
            if(previous.isValid())for(int y=roi.getY()*scale;y<roi.getBottom()*scale;y+=2)
                for(int x=roi.getX()*scale;x<roi.getRight()*scale;x+=2)changed+=image.getPixelAt(x,y)!=previous.getPixelAt(x,y);
            changes[z]+=changed>0;trace<<frame<<','<<frame*samplesPerFrame<<','<<ids[z]<<','<<plan[size_t(frame)][z]<<','<<parameters[z]->getValue()<<','<<changed<<'\n';
        }previous=image;
        const auto name="focus-"+juce::String(frame).paddedLeft('0',4)+".png";
        if(!skellcore::ui::headless::writePng(image,output.getChildFile(name)))return 1;
        // True 3840-wide source render, not upscaling; retain the full effect in context.
        if(frame==0||frame==frames-1){auto context=editor.createComponentSnapshot(editor.getLocalBounds(),true,3840.f/editor.getWidth());
            if(!context.isValid()||context.getWidth()!=3840)return 1;
            cw=context.getWidth();ch=context.getHeight();
            if(!skellcore::ui::headless::writePng(context,output.getChildFile(frame==0?"context-first.png":"context-last.png")))return 1;}
    }
    trace.close();dry.close();wet.close();
    if(!trace||!dry||!wet||diff<1.e-6||output.getChildFile("dry.f32").getSize()!=bytes||output.getChildFile("processed.f32").getSize()!=bytes)return 1;
    for(int j=0;j<count;++j)if(changes[size_t(j)]<4)return 1;
    std::ofstream meta(output.getChildFile("take.json").getFullPathName().toStdString());
    meta<<std::setprecision(9)<<"{\"version\":2,\"type\":"<<type<<",\"scale\":"<<scale
        <<",\"fps\":30,\"frames\":120,\"sample_rate\":48000,\"focus\":["<<fw<<','<<fh<<"],\"context\":["<<cw<<','<<ch<<"],\"controls\":[";
    for(int j=0;j<count;++j){const auto z=size_t(j);const auto r=rois[z];if(j)meta<<',';
        meta<<"{\"key\":"<<ids[z]<<",\"box\":["<<r.getX()*scale<<','<<r.getY()*scale<<','<<r.getWidth()*scale<<','<<r.getHeight()*scale<<"],\"changed_frames\":"<<changes[z]<<'}';}
    meta<<"],\"peak\":"<<peak<<",\"difference_energy\":"<<diff<<",\"latency\":"<<p.getLatencySamples()<<"}\n";
    meta.close();p.releaseResources();return meta?0:1;
}
