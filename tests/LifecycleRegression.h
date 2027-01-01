#pragma once
#include "../Source/OriginalPanel.h"
#include "../Source/IdentityPanels.h"

static int lifecycleRegression()
{
    juce::ScopedJuceInitialiser_GUI gui;
    using namespace skl::ui;
    const auto softwareType = juce::SoftwareImageType().getTypeID();
    int failures = 0;
    auto check = [&](const char* name, const juce::Image& image) {
        if (!image.isValid() || image.getPixelData()->createType()->getTypeID() != softwareType) {
            std::fprintf(stderr, "Unsafe static artwork backing: %s\n", name);
            ++failures;
        }
    };
    check("cap", necroCap());
    check("mount", capMount());
    check("tape", referenceTapeArtwork());
    check("demon", demonReliefAtlas());
    check("metal", brushedImage());
    check("peened", peenedMetal());
    check("machined", machinedCap(juce::Colour(0xff808080)));
    check("litCap", litNecroCap());
    check("engraving", necroEngraving(false));
    check("oxide", impactOxideSurface());
    check("orb", tuneOrbMaterial());
    for (int i = 0; i < 9; ++i)
        if (tuneSkeletonFrames()[i].isValid()) check("skeleton", tuneSkeletonFrames()[i]);
    for (int i = 0; i < 2; ++i)
        if (tuneGripImages()[i].isValid()) check("grip", tuneGripImages()[i]);
    std::printf("Static artwork checks: %d checked, %d failed\n", 10 + 9 + 2, failures);
    std::fflush(stdout);
    if (failures != 0) return 1;

    // Regression: VST3 wrapper parent must become non-accessible before addToDesktop.
    {
        auto p = std::make_unique<SkellierProcessor>();
        p->prepareToPlay(48000, 256);
        juce::Component fakeWrapper;
        if (!fakeWrapper.isAccessible()) return 10;
        std::unique_ptr<juce::AudioProcessorEditor> ed(p->createEditorIfNeeded());
        if (!ed || ed->isAccessible()) return 11;
        fakeWrapper.addAndMakeVisible(ed.get());
        if (fakeWrapper.isAccessible() || ed->isAccessible()) return 12;
        fakeWrapper.removeChildComponent(ed.get());
        p->editorBeingDeleted(ed.get());
        ed.reset();
        p->releaseResources();
        std::puts("UIA wrapper suppression regression: passed");
    }

    // Regression: NaN/Inf input must not permanently lock legacy Compressor or replay on Bypass All.
    {
        auto p = std::make_unique<SkellierProcessor>();
        p->clearRack();
        if (!p->addModule(skl::Comp, 0) || !p->addModule(skl::Tune, 1)) return 13;
        p->prepareToPlay(48000, 256);
        juce::AudioBuffer<float> buf(2, 256);
        juce::MidiBuffer midi;
        buf.clear();
        buf.setSample(0, 0, std::numeric_limits<float>::quiet_NaN());
        buf.setSample(1, 0, std::numeric_limits<float>::infinity());
        p->processBlock(buf, midi);
        p->apvts.getParameter("bypass")->setValueNotifyingHost(1.f);
        for (int blk = 0; blk < 4; ++blk) {
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 256; ++i)
                    buf.setSample(c, i, 0.1f * std::sin(0.05f * float(i)));
            p->processBlock(buf, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 256; ++i)
                    if (!std::isfinite(buf.getSample(c, i))) return 14;
        }
        p->apvts.getParameter("bypass")->setValueNotifyingHost(0.f);
        buf.clear();
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 256; ++i)
                buf.setSample(c, i, 0.2f * std::sin(0.05f * float(i)));
        p->processBlock(buf, midi);
        float peak = buf.getMagnitude(0, 256);
        if (!std::isfinite(peak) || peak < 1e-4f) return 15;
        p->releaseResources();
        std::puts("NaN/Inf legacy Compressor + Bypass All regression: passed");
    }

    // Regression: loadRackPreset rejects non-numeric i="abc" / type="abc".
    {
        auto p = std::make_unique<SkellierProcessor>();
        auto bad = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("skelliere_bad_preset.skellrack");
        juce::String xml = "<RACK>";
        for (int s = 0; s < skl::kNumSlots; ++s) {
            xml += "<SLOT i=\"" + (s == 0 ? juce::String("abc") : juce::String(s))
                + "\" type=\"" + (s == 1 ? juce::String("xyz") : juce::String(0))
                + "\" k0=\"0.5\" k1=\"0.5\" k2=\"0.5\" k3=\"0.5\" k4=\"0.5\" k5=\"0.5\"/>";
        }
        xml += "</RACK>";
        bad.replaceWithText(xml);
        const bool rejected = !p->loadRackPreset(bad);
        bad.deleteFile();
        if (!rejected) return 16;
        std::puts("Preset non-numeric attribute rejection: passed");
    }

    constexpr double rates[] = {44100, 48000, 96000, 192000};
    constexpr int sizes[] = {31, 127, 512, 2048};
    juce::MemoryBlock saved;
    int editors = 0;
    for (int cycle = 0; cycle < 100; ++cycle) {
        auto processor = std::make_unique<SkellierProcessor>();
        if (saved.isEmpty()) {
            if (!processor->addModule(skl::SkellMixHead, 0)
                || !processor->addModule(skl::SkellDemon, 1)
                || !processor->addModule(skl::Tune, 2)) return 2;
            processor->getStateInformation(saved);
        } else {
            processor->setStateInformation(saved.getData(), int(saved.getSize()));
        }
        if (processor->slotType(0) != skl::SkellMixHead
            || processor->slotType(1) != skl::SkellDemon
            || processor->slotType(2) != skl::Tune) return 5;
        const int frames = sizes[(cycle / 4) % 4];
        processor->prepareToPlay(rates[cycle % 4], frames);
        for (int pass = 0; pass < 2; ++pass) {
            std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditorIfNeeded());
            if (!editor) return 3;
            juce::AudioBuffer<float> buffer(2, frames);
            juce::MidiBuffer midi;
            for (int channel = 0; channel < 2; ++channel)
                for (int sample = 0; sample < frames; ++sample)
                    buffer.setSample(channel, sample, 0.1f * std::sin(0.03f * sample));
            processor->processBlock(buffer, midi);
            for (int channel = 0; channel < 2; ++channel)
                for (int sample = 0; sample < frames; ++sample)
                    if (!std::isfinite(buffer.getSample(channel, sample))) return 4;
            processor->editorBeingDeleted(editor.get());
            editor.reset();
            ++editors;
        }
        processor->releaseResources();
        processor.reset();
        if (cycle % 10 == 9) {
            std::printf("Destroyed processors: %d, editors: %d\n", cycle + 1, editors);
            std::fflush(stdout);
        }
    }
    return 0;
}

static int latencyAudit()
{
    juce::ScopedJuceInitialiser_GUI gui;
#if defined(SKELLIERE_SNAP_TRIAL)
    std::printf("Engine: %s (SKELLIERE_SNAP_TRIAL=%d)\n", SKELLIERE_SNAP_TRIAL == 0 ? "CLASSIC" : "CRYSTAL", int(SKELLIERE_SNAP_TRIAL));
#else
    std::printf("Engine: SKELLYTUNE (LEGACY — NOT CRYSTAL)\n");
#endif
    constexpr double rates[] = {44100.0, 48000.0, 96000.0, 192000.0};
    auto measureImpulse = [](SkellierProcessor& p, double sr, int block, int ch, int offset = 256) {
        p.prepareToPlay(sr, block);
        const int reported = p.getLatencySamples();
        const int rack = p.rackLatency();
        const int total = offset + std::max(reported, 20000);
        juce::AudioBuffer<float> buf(ch, total);
        buf.clear();
        for (int c = 0; c < ch; ++c) buf.setSample(c, offset, 0.5f);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += block) {
            const int n = std::min(block, total - pos);
            juce::AudioBuffer<float> chunk(buf.getArrayOfWritePointers(), ch, pos, n);
            p.processBlock(chunk, midi);
        }
        int peakIdx[2] = {-1, -1};
        float peakVal[2] = {0.f, 0.f};
        bool finite = true;
        for (int c = 0; c < ch; ++c) {
            for (int i = 0; i < total; ++i) {
                const float v = buf.getSample(c, i);
                if (!std::isfinite(v)) { finite = false; break; }
                if (std::fabs(v) > peakVal[c]) { peakVal[c] = std::fabs(v); peakIdx[c] = i; }
            }
        }
        p.releaseResources();
        return std::tuple<int,int,int,int,float,bool>(reported, rack, peakIdx[0] - offset, ch > 1 ? peakIdx[1] - offset : peakIdx[0] - offset, peakVal[0], finite);
    };

    const struct { const char* name; int type; bool bypassAll; bool slotOff; float mix; } cases[] = {
        {"Tune(mix=0)", skl::Tune, false, false, 0.0f},
        {"Tune(slotOff)", skl::Tune, false, true, 1.0f},
        {"Tune(bypassAll)", skl::Tune, true, false, 1.0f},
        {"SkellDemon(mix=0)", skl::SkellDemon, false, false, 0.0f},
        {"SkellDemon(bypassAll)", skl::SkellDemon, true, false, 1.0f},
        {"SkellMixHead(mix=0)", skl::SkellMixHead, false, false, 0.0f},
        {"ClipUnified(mix=0)", skl::ClipUnified, false, false, 0.0f},
        {"LookaheadLimit(mix=0)", skl::LookaheadLimit, false, false, 0.0f},
    };

    int failures = 0;
    for (double sr : rates) {
        for (const auto& tc : cases) {
            auto p = std::make_unique<SkellierProcessor>();
            p->clearRack();
            if (!p->addModule(tc.type, 0)) return 2;
            p->apvts.getParameter(SkellierProcessor::cryptMixId(0))->setValueNotifyingHost(tc.mix);
            p->apvts.getParameter(SkellierProcessor::onId(0))->setValueNotifyingHost(tc.slotOff ? 0.f : 1.f);
            p->apvts.getParameter("bypass")->setValueNotifyingHost(tc.bypassAll ? 1.f : 0.f);
            auto [rep, rack, dL, dR, pk, fin] = measureImpulse(*p, sr, 257, 2);
            const bool ok = fin && rep == rack && dL == rep && dR == rep && pk > 0.1f;
            std::printf("%6.0f Hz | %-22s | rep=%4d rack=%4d dryL=%4d dryR=%4d peak=%.4f fin=%d %s\n",
                sr, tc.name, rep, rack, dL, dR, pk, int(fin), ok ? "PASS" : "FAIL");
            if (!ok) ++failures;
        }
        // Combined multi-module + duplicate Tune + state recall
        auto p = std::make_unique<SkellierProcessor>();
        p->clearRack();
        if (!p->addModule(skl::Tune, 0) || !p->addModule(skl::Tune, 1)
            || !p->addModule(skl::SkellMixHead, 2) || !p->addModule(skl::SkellDemon, 3)
            || !p->addModule(skl::ClipUnified, 4) || !p->addModule(skl::LookaheadLimit, 5)) return 3;
        for (int s = 0; s < 6; ++s) p->apvts.getParameter(SkellierProcessor::cryptMixId(s))->setValueNotifyingHost(0.f);
        auto [repA, rackA, dLA, dRA, pkA, finA] = measureImpulse(*p, sr, 127, 2);
        juce::MemoryBlock state;
        p->getStateInformation(state);
        auto p2 = std::make_unique<SkellierProcessor>();
        p2->setStateInformation(state.getData(), int(state.getSize()));
        auto [repB, rackB, dLB, dRB, pkB, finB] = measureImpulse(*p2, sr, 127, 2);
        p2->apvts.getParameter("bypass")->setValueNotifyingHost(1.f);
        auto [repC, rackC, dLC, dRC, pkC, finC] = measureImpulse(*p2, sr, 127, 2);
        const bool ok = finA && finB && finC && repA == rackA && dLA == repA && dRA == repA
            && repB == repA && dLB == repA && dRB == repA
            && repC == repA && dLC == repA && dRC == repA;
        std::printf("%6.0f Hz | %-22s | active=%d(%d/%d) recall=%d(%d/%d) bypass=%d(%d/%d) %s\n",
            sr, "Combo+2xTune+Recall", repA, dLA, dRA, repB, dLB, dRB, repC, dLC, dRC, ok ? "PASS" : "FAIL");
        if (!ok) ++failures;

        // Wet Crystal tracking test (455 Hz detuned -> check output finite, non-silent, pitch shifted)
        auto pw = std::make_unique<SkellierProcessor>();
        pw->clearRack();
        if (!pw->addModule(skl::Tune, 0)) return 4;
        pw->apvts.getParameter(SkellierProcessor::knobId(0, 0))->setValueNotifyingHost(1.f); // fastest retune (reverse=true: 1.0 = 0 ms)
        pw->apvts.getParameter(SkellierProcessor::knobId(0, 1))->setValueNotifyingHost(1.f); // full amount
        pw->apvts.getParameter(SkellierProcessor::knobId(0, 2))->setValueNotifyingHost(1.f); // full mix
        pw->apvts.getParameter(SkellierProcessor::knobId(0, 3))->setValueNotifyingHost(0.f); // C
        pw->apvts.getParameter(SkellierProcessor::knobId(0, 4))->setValueNotifyingHost(0.f); // Chromatic
        pw->prepareToPlay(sr, 256);
        const int nSamp = int(sr * 0.4);
        juce::AudioBuffer<float> wb(2, nSamp);
        for (int i = 0; i < nSamp; ++i) {
            const float x = 0.25f * std::sin(float(2.0 * 3.14159265358979323846 * 455.0 * i / sr));
            wb.setSample(0, i, x); wb.setSample(1, i, x);
        }
        juce::MidiBuffer wmidi;
        for (int pos = 0; pos < nSamp; pos += 256) {
            const int n = std::min(256, nSamp - pos);
            juce::AudioBuffer<float> chunk(wb.getArrayOfWritePointers(), 2, pos, n);
            pw->processBlock(chunk, wmidi);
        }
        bool wfin = true; int zc = 0; const int tailStart = nSamp / 2;
        for (int i = tailStart; i < nSamp; ++i) {
            const float v = wb.getSample(0, i);
            if (!std::isfinite(v)) { wfin = false; break; }
            if (i > tailStart && wb.getSample(0, i - 1) <= 0.f && v > 0.f) ++zc;
        }
        const double estHz = double(zc) / (double(nSamp - tailStart) / sr);
        const double rms = wb.getRMSLevel(0, tailStart, nSamp - tailStart);
        // Nearest chromatic note to 455 Hz (A4=440) is A#4 = 466.16 Hz; expect shift up toward 466.16 Hz.
        const bool wok = wfin && rms > 0.05 && estHz > 458.0 && estHz < 474.0;
        std::printf("%6.0f Hz | %-22s | in=455.0 Hz out=%.2f Hz rms=%.4f rep=%d fin=%d %s\n",
            sr, "Tune(wet tracking)", estHz, rms, pw->getLatencySamples(), int(wfin), wok ? "PASS" : "FAIL");
        pw->releaseResources();
        if (!wok) ++failures;
    }
    std::printf("Latency audit total failures: %d\n", failures);
    std::fflush(stdout);
    return failures == 0 ? 0 : 1;
}
