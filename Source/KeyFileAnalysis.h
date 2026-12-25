#pragma once
#include <JuceHeader.h>
#include "KeySuggestion.h"
namespace skl {
// Sample up to 48 distributed half-second FFT windows. This is a suggestion,
// not a full arrangement or key-change analysis. Reader and buffers are worker-only.
inline KeySuggestion suggestKeyFromFile(const juce::File& file,const std::atomic<bool>& cancelled){
    juce::AudioFormatManager formats;formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if(!reader||reader->numChannels<1||reader->numChannels>2)return {};
    KeyAnalyzer analysis(reader->sampleRate);const int n=analysis.windowSize();
    if(!n||reader->lengthInSamples<n)return {};
    const auto available=reader->lengthInSamples-n;
    const int count=int(std::min<juce::int64>(48,1+available/(n/2)));
    juce::AudioBuffer<float> buffer(int(reader->numChannels),n);
    for(int i=0;i<count;++i){if(cancelled.load(std::memory_order_relaxed))return {};
        const auto start=count==1?0:juce::int64((static_cast<long double>(available)*i)/(count-1));
        if(!reader->read(buffer.getArrayOfWritePointers(),buffer.getNumChannels(),start,n)||!analysis.add(buffer.getReadPointer(0),buffer.getNumChannels()==2?buffer.getReadPointer(1):nullptr))return {};
    }
    return analysis.result();
}
}
