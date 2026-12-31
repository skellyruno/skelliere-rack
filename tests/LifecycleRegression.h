#pragma once
#include "../Source/OriginalPanel.h"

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
    std::printf("Static artwork checks: %d passed, %d failed\n", 5 - failures, failures);
    std::fflush(stdout);
    if (failures != 0) return 1;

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
