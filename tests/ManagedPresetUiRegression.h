#pragma once
#include "../SkellCore/tests/PresetWorkflowRegression.h"
// Run the real message loop, not a direct call to preset serialization. The
// temporary names are unique so this cannot overwrite the owner's presets.
inline bool waitForPresetIndex(SkellierProcessor& p){
    for(int i=0;i<2500&&p.presetIndex.busy();++i)juce::Thread::sleep(2);
    p.refreshPresetIndex();
    for(int i=0;i<2500&&p.presetIndex.busy();++i)juce::Thread::sleep(2);
    p.presetIndex.poll();return !p.presetIndex.busy()&&!p.presetIndex.failed();
}
inline int managedPresetUiRegression(const char* capturePath){
    juce::ScopedJuceInitialiser_GUI gui;
    const auto sharedTargets=skellcore::presets::tests::testTargets();
    if(sharedTargets.failed()){std::printf("Shared preset workflow: %s\n",sharedTargets.getErrorMessage().toRawUTF8());return 1;}
    std::puts("Shared preset workflow: named targets, duplicate handling, banks and export collisions passed");
    auto storage=std::make_unique<SkellierProcessor>();auto& p=*storage;
    p.applyFactory(7);p.editorScale.store(1.f);SkellierEditor editor(p);
    editor.addToDesktop(0);editor.setVisible(true);
    juce::ComboBox* selector=nullptr;skl::ui::SlotComponent* slot=nullptr;
    visit(editor,[&](juce::Component& c){
        if(auto* box=dynamic_cast<juce::ComboBox*>(&c))if(box->getProperties().contains("rackPresetMenu"))selector=box;
        if(auto* sc=dynamic_cast<skl::ui::SlotComponent*>(&c))if(!slot&&sc->currentType()==skl::NoiseGateUnified)slot=sc;
    });
    if(!selector||!slot)return 1;
    const auto root=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Skell Audio").getChildFile("Skelliere Rack");
    const auto racks=root.getChildFile("Rack Presets"),effects=root.getChildFile("Effect Presets");
    if(racks.createDirectory().failed()||effects.createDirectory().failed())return 1;
    const juce::String name="Quick4-"+juce::Uuid().toString();
    const auto first=racks.getChildFile(name+".skellrack"),effect=effects.getChildFile(name+".skelleffect");
    struct Cleanup{juce::File rack,fx;juce::String name;~Cleanup(){for(const auto& dir:{rack,fx})for(const auto& file:dir.findChildFiles(juce::File::findFiles,false,name+"*"))file.deleteFile();}} cleanup{racks,effects,name};
    juce::String original;int phase=0,result=1,ticks=0;
    const auto initialEditorScale=p.editorScale.load();
    auto alert=[&](){juce::AlertWindow* found=nullptr;visit(editor,[&](juce::Component& c){if(auto* w=dynamic_cast<juce::AlertWindow*>(&c))if(w->isVisible())found=w;});return found;};
    auto finish=[&](bool ok,const char* text){result=ok?0:1;std::printf("Named preset UI: %s\n",text);juce::MessageManager::getInstance()->stopDispatchLoop();};
    auto submit=[&](const juce::String& text,const juce::String& button){auto* w=alert();if(!w||!w->getTextEditor("name"))return false;w->getTextEditor("name")->setText(text);w->triggerButtonClick(button);return true;};
    struct Driver final:juce::Timer{std::function<void()> tick;void timerCallback()override{tick();}} driver;
    driver.tick=[&]{
        if(++ticks>600){std::printf("Phase %d\n",phase);finish(false,"timeout");return;}
        if(phase==0){selector->setSelectedId(1003,juce::sendNotificationSync);auto* w=alert();
            if(!w||!editor.getLocalBounds().contains(editor.getLocalArea(w,w->getLocalBounds()))){finish(false,"rack dialog not inside editor");return;}
            auto image=editor.createComponentSnapshot(editor.getLocalBounds(),true,1.f);juce::File capture(juce::String::fromUTF8(capturePath));capture.deleteFile();juce::FileOutputStream stream(capture);juce::PNGImageFormat png;
            if(!image.isValid()||!stream.openedOk()||!png.writeImageToStream(image,stream)){finish(false,"dialog capture failed");return;}
            if(!submit(name,"Save")){finish(false,"rack name field missing");return;}++phase;
        }else if(phase==1){
            if(!first.existsAsFile()||alert()||selector->getText()!=name)return;original=first.loadFileAsString();
            if(original!=p.rackPresetSignature()||selector->getText()!=name){finish(false,"save content or selected label mismatch");return;}
            p.apvts.getParameter(p.knobId(0,0))->setValueNotifyingHost(.13f);
            selector->setSelectedId(1003,juce::sendNotificationSync);if(!submit(name,"Save")){finish(false,"duplicate dialog missing");return;}++phase;
        }else if(phase==2){
            const auto files=racks.findChildFiles(juce::File::findFiles,false,name+"*.skellrack");if(files.size()<2||alert()||p.presetWriter.busy())return;
            if(files.size()!=2||first.loadFileAsString()!=original){finish(false,"existing preset overwritten");return;}
            bool found=false;for(const auto& f:files)if(f!=first)found=f.loadFileAsString()==p.rackPresetSignature();if(!found){finish(false,"duplicate content mismatch");return;}
            slot->saveNamedEffectPreset();if(!submit(name,"Save")){finish(false,"effect dialog missing");return;}++phase;
        }else if(phase==3){
            if(!effect.existsAsFile()||alert()||slot->pendingEffectWrite)return;
            const auto xml=juce::XmlDocument::parse(effect);if(!xml||xml->getIntAttribute("type")!=skl::NoiseGateUnified){finish(false,"effect file type mismatch");return;}
            slot->saveNamedEffectPreset();if(!submit(name+"-cancel","Cancel")){finish(false,"cancel dialog missing");return;}++phase;
        }else if(phase==4){
            if(alert())return;
            if(effects.getChildFile(name+"-cancel.skelleffect").exists()){finish(false,"cancel wrote a file");return;}
            slot->saveNamedEffectPreset();auto* w=alert();if(!w){finish(false,"stale dialog missing");return;}
            p.replaceModule(skl::NoiseGateUnified,0); // same type, different revision
            if(!submit(name+"-stale","Save")){finish(false,"stale dialog submit failed");return;}++phase;
        }else if(phase==5){
            if(alert())return;
            if(effects.getChildFile(name+"-stale.skelleffect").exists()){finish(false,"stale save wrote file");return;}
            selector->setSelectedId(1003,juce::sendNotificationSync);auto* w=alert();
            if(!w||w->getTextEditor("bank")){finish(false,"name-only dialog expected");return;}
            if(!submit(name+"-bank","Save")){finish(false,"name-only submit");return;}++phase;
        }else if(phase==6){
            if(alert())return;
            auto bank=racks.getChildFile(name);auto file=bank.getChildFile(name+"-bank.skellrack");
            const auto flat=racks.getChildFile(name+"-bank.skellrack");
            if(!flat.existsAsFile()||selector->getText()!=name+"-bank")return;
            // Emulate an existing legacy bank: the menu must discover it by name.
            if(bank.createDirectory().failed()||!flat.moveFileTo(file)||!waitForPresetIndex(p)){finish(false,"legacy bank fixture failed");return;}
            bool ok=file.existsAsFile()&&file.loadFileAsString()==p.rackPresetSignature();
            selector->showPopup();bool found=false;for(int i=0;i<selector->getNumItems();++i)found|=selector->getItemText(i)==name+"-bank";
            selector->hidePopup();
            if(!ok||!found){finish(false,"bank discovery failed");return;}
            const auto data=file.loadFileAsString();
            if(!file.replaceWithText("<NOT_A_RACK/>")){finish(false,"cache mutation fixture failed");return;}
            if(!waitForPresetIndex(p)){finish(false,"index scan timeout");return;}
            selector->showPopup();found=false;for(int i=0;i<selector->getNumItems();++i)found|=selector->getItemText(i)==name+"-bank";
            selector->hidePopup();if(found){finish(false,"stale preset index after external edit");return;}
            if(!file.replaceWithText(data)){finish(false,"cache restore fixture failed");return;}
            if(!waitForPresetIndex(p)){finish(false,"index scan timeout");return;}
            selector->showPopup();found=false;for(int i=0;i<selector->getNumItems();++i)found|=selector->getItemText(i)==name+"-bank";
            selector->hidePopup();file.deleteFile();bank.deleteFile();
            if(!found){finish(false,"preset restoration failed");return;}
            // An export uses the shared embedded chooser. Cancel it through its
            // real button; the rack and saved-preset contents must stay intact.
            selector->setSelectedId(1001,juce::sendNotificationSync);++phase;
        }else if(phase==7){
            juce::FileChooserDialogBox* browser=nullptr;
            visit(editor,[&](juce::Component& c){if(auto* b=dynamic_cast<juce::FileChooserDialogBox*>(&c))if(b->isVisible())browser=b;});
            if(!browser)return;
            if(!editor.getLocalBounds().contains(editor.getLocalArea(browser,browser->getLocalBounds()))){finish(false,"export chooser outside editor");return;}
            juce::TextButton* cancel=nullptr;visit(*browser,[&](juce::Component& c){if(auto* b=dynamic_cast<juce::TextButton*>(&c))if(b->getButtonText()=="Cancel")cancel=b;});
            if(!cancel){finish(false,"export cancel button missing");return;}
            auto image=editor.createComponentSnapshot(editor.getLocalBounds(),true,1.f);
            auto path=juce::File(juce::String::fromUTF8(capturePath)).getSiblingFile("export_dialog.png");path.deleteFile();juce::FileOutputStream stream(path);juce::PNGImageFormat png;
            if(!image.isValid()||!stream.openedOk()||!png.writeImageToStream(image,stream)){finish(false,"export dialog capture failed");return;}
            if(!cancel->onClick){finish(false,"export cancel callback missing");return;}
            cancel->onClick();++phase;
        }else if(phase==8){
            bool browser=false;visit(editor,[&](juce::Component& c){if(dynamic_cast<juce::FileChooserDialogBox*>(&c))browser=true;});if(browser)return;
            finish(first.loadFileAsString()==original&&p.editorScale.load()==initialEditorScale,"named save, bank, external edit, duplicate, stale revision and embedded export/cancel passed");
        }
    };
    driver.startTimer(50);juce::MessageManager::getInstance()->runDispatchLoop();driver.stopTimer();editor.removeFromDesktop();return result;
}
