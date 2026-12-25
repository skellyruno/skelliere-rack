#pragma once

// Test-only continuous capture, ported from the historical Motion staging
// branch. Drives real parameter attachments and records the real processor.
static int captureInteractionFilm(const char* directory, const char* input = nullptr) {
    // Opt-in private performance source, exactly four seconds of 48 kHz stereo
    // float32. Validate before creating any evidence files. Default QA unchanged.
    std::vector<float> performance;
    if (input) {
        constexpr std::size_t count = 192000 * 2;
        std::ifstream stream(input, std::ios::binary | std::ios::ate);
        if (!stream || stream.tellg() != std::streamoff(count * sizeof(float))) return 2;
        performance.resize(count); stream.seekg(0);
        if (!stream.read(reinterpret_cast<char*>(performance.data()), count * sizeof(float))) return 2;
        double energy = 0;
        for (float v : performance) { if (!std::isfinite(v) || std::abs(v) > 1.f) return 2; energy += double(v)*v; }
        if (energy <= 1.e-8) return 2;
    }
    juce::ScopedJuceInitialiser_GUI gui;
    auto storage=std::make_unique<SkellierProcessor>();auto& p=*storage;
    p.clearRack();
    const int types[]={skl::Comp,skl::Bell,skl::Delay,skl::Flanger};
    for(int i=0;i<4;++i)if(!p.addModule(types[i],i))return 1;
    p.prepareToPlay(48000.,512);
    p.editorScale.store(1.f);
    SkellierEditor editor(p);
    skl::ui::RackUI* ui=nullptr;skl::ui::SlotComponent* comp=nullptr;
    visit(editor,[&](juce::Component& c){
        if(auto* u=dynamic_cast<skl::ui::RackUI*>(&c))ui=u;
        if(auto* s=dynamic_cast<skl::ui::SlotComponent*>(&c);s&&s->currentType()==skl::Comp)comp=s;
    });
    if(!ui||!comp||!ui->onScale)return 1;
    ui->onScale(1.f);ui->setEditMode(false);ui->setLibraryVisible(true);ui->revealSlot(0);
    comp->setArtworkChoice(1);
    skl::ui::KnobCell* knob=nullptr;
    visit(*comp,[&](juce::Component& c){
        if(auto* cell=dynamic_cast<skl::ui::KnobCell*>(&c);cell&&cell->slider.getTitle()=="Thresh")knob=cell;
    });
    auto* parameter=p.apvts.getParameter(SkellierProcessor::knobId(0,0));
    auto* toggle=dynamic_cast<juce::TextButton*>(ui->findChildWithID("rack.library.toggle"));
    if(!knob||!parameter||!toggle||!toggle->onClick||!ui->slotIsFullyVisible(0))return 1;
    const auto output=juce::File::getCurrentWorkingDirectory().getChildFile(juce::String(directory));
    if(output.createDirectory().failed()||output.getNumberOfChildFiles(juce::File::findFilesAndDirectories)!=0){
        std::fprintf(stderr,"Interaction film needs an empty output directory\n");return 1;
    }
    std::ofstream trace(output.getChildFile("events.csv").getFullPathName().toStdString());
    std::ofstream audio(output.getChildFile("processed.f32").getFullPathName().toStdString(),std::ios::binary);
    std::ofstream dry(output.getChildFile("dry.f32").getFullPathName().toStdString(),std::ios::binary);
    if(!trace||!audio||!dry)return 1;
    trace<<"frame,second,normalized_knob,library_visible,changed_pixels\n";
    juce::AudioBuffer<float> block(2,400);juce::MidiBuffer midi;
    std::array<float,800> samples{};
    juce::Image previous;int changedFrames=0;double dryEnergy=0,wetEnergy=0,difference=0;
    for(int frame=0;frame<120;++frame){
        const double pos=juce::jlimit(0.,1.,(frame-10)/60.);
        const double value=.2+.65*pos*pos*(3.-2.*pos);
        knob->slider.setValue(value,juce::sendNotificationSync);
        if(std::abs(parameter->getValue()-value)>1.e-4)return 1;
        if(frame==75||frame==100){
            const bool was=ui->isLibraryVisible();toggle->onClick();
            if(ui->isLibraryVisible()==was||!ui->libraryLayoutIsValid()||!ui->slotIsFullyVisible(0))return 1;
        }
        for(int chunk=0;chunk<4;++chunk){
            for(int i=0;i<400;++i){
                const double t=(frame*1600+chunk*400+i)/48000.;
                const float x=float(.42*(.65+.35*std::sin(2*3.141592653589793*3*t))*std::sin(2*3.141592653589793*220*t));
                for(int ch=0;ch<2;++ch){const float v=input?performance[size_t(2*(frame*1600+chunk*400+i)+ch)]:(ch==0?x:.77f*x);block.setSample(ch,i,v);samples[size_t(2*i+ch)]=v;dryEnergy+=double(v)*v;}
            }
            dry.write(reinterpret_cast<const char*>(samples.data()),sizeof(samples));
            midi.clear();p.processBlock(block,midi);
            for(int i=0;i<400;++i)for(int ch=0;ch<2;++ch){
                const float x=block.getSample(ch,i);if(!std::isfinite(x))return 1;
                const size_t at=size_t(2*i+ch);const double delta=double(x)-samples[at];difference+=delta*delta;wetEnergy+=double(x)*x;samples[at]=x;
            }
            audio.write(reinterpret_cast<const char*>(samples.data()),sizeof(samples));
        }
        ui->clearNotice();ui->refreshLiveState();
        auto img=editor.createComponentSnapshot(editor.getLocalBounds(),true,1.f);
        if(!img.isValid()||img.getWidth()!=1260||img.getHeight()!=842)return 1;
        int changed=0;
        if(previous.isValid())for(int y=0;y<img.getHeight();y+=4)for(int x=0;x<img.getWidth();x+=4)changed+=img.getPixelAt(x,y)!=previous.getPixelAt(x,y);
        changedFrames+=changed>0;previous=img;
        const auto name="frame-"+juce::String(frame).paddedLeft('0',4)+".png";
        if(!skellcore::ui::headless::writePng(img,output.getChildFile(name)))return 1;
        if(input && frame<75){
            // A genuine 2x rendering of the same attached effect; not an upscaled
            // screenshot. Preserve the complete effect while its layout is stable.
            const auto focus=comp->createComponentSnapshot(comp->getLocalBounds(),true,2.f);
            const auto focusName="focus-"+juce::String(frame).paddedLeft('0',4)+".png";
            if(!focus.isValid()||!skellcore::ui::headless::writePng(focus,output.getChildFile(focusName)))return 1;
        }
        trace<<frame<<','<<frame/30.<<','<<parameter->getValue()<<','<<ui->isLibraryVisible()<<','<<changed<<'\n';
    }
    trace.close();audio.close();dry.close();
    if(!trace||!audio||!dry||changedFrames<20||dryEnergy<=0||wetEnergy<=0||difference<=1.e-6)return 1;
    constexpr juce::int64 bytes=192000*2*4;
    if(output.getChildFile("dry.f32").getSize()!=bytes||output.getChildFile("processed.f32").getSize()!=bytes)return 1;
    std::printf("Interaction film: 120 native 1260x842 frames, %d changed, exact 192000 samples/channel, audio difference energy %.9g\n",changedFrames,difference);
    p.releaseResources();return 0;
}
