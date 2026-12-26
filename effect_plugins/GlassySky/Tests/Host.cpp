#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>
using namespace juce;
static void check(bool valid, String message)
{
    if (!valid) throw std::runtime_error(message.toStdString());
}
static void compare(VST3PluginFormat& fmt,File amp,File folder,File sheep,File cat)
{
    std::unique_ptr<AudioFormatReader> reader(WavAudioFormat().createReaderFor(
        folder.getChildFile("SyntheticDI.wav").createInputStream().release(),true));
    constexpr int n=48000*6;
    check(reader && reader->sampleRate==48000 && reader->lengthInSamples==n,"DI fixture");
    AudioBuffer<float> dry(2,n),suite(2,5*n);
    check(reader->read(&dry,0,n,0,true,true),"Read dry");
    auto process=[&](File file,AudioBuffer<float>& b,bool chorus)
    {
        OwnedArray<PluginDescription> plugins;
        fmt.findAllTypesForFile(plugins,file.getFullPathName());
        check(plugins.size()==1,"Scan "+file.getFileName());
        String error;
        auto unit=fmt.createInstanceFromDescription(*plugins[0],48000,256,error);
        check(unit!=nullptr,error);
        unit->setPlayConfigDetails(2,2,48000,256);
        if(chorus)
            for(auto* k:unit->getParameters())
                if(k->getName(64)=="Modulation") k->setValueNotifyingHost(.5f);
        unit->prepareToPlay(48000,256);
        MidiBuffer midi;
        for(int i=0;i<n;i+=256)
        {
            AudioBuffer<float> part(b.getArrayOfWritePointers(),2,i,std::min(256,n-i));
            unit->processBlock(part,midi);
        }
        std::cout<<plugins[0]->name<<" ("<<plugins[0]->version<<") peak "<<b.getMagnitude(0,n)<<"  ";
        unit->releaseResources();
    };
    for(int index=0;index<5;++index)
    {
        auto b=dry;
        if(index==3) process(sheep,b,false);
        if(index==4) process(cat,b,false);
        if(index) process(amp,b,index==2);
        auto peak=b.getMagnitude(0,n);
        auto rms=.5f*(b.getRMSLevel(0,0,n)+b.getRMSLevel(1,0,n));
        check(std::isfinite(rms) && rms>.0005f && peak<10,"Audition level");
        float gain=std::min(.085f/rms,.84f/peak);
        std::cout<<"RMS "<<rms<<"  trim "<<Decibels::gainToDecibels(gain)<<" dB"<<std::endl;
        b.applyGainRamp(n-2400,2400,1,0);
        for(int c=0;c<2;++c) suite.copyFrom(c,n*index,b.getReadPointer(c),n,gain);
    }
    auto out=folder.getChildFile("GlassySky-Demo.wav").createOutputStream();
    check(out && out->setPosition(0) && out->truncate().wasOk(),"Output");
    std::unique_ptr<OutputStream> stream(std::move(out));
    auto writer=WavAudioFormat().createWriterFor(stream,AudioFormatWriterOptions()
                .withSampleRate(48000).withNumChannels(2).withBitsPerSample(24));
    check(writer && writer->writeFromAudioSampleBuffer(suite,0,5*n),"Demo WAV");
}
static void migration(VST3PluginFormat& fmt,AudioPluginInstance& current,File previous)
{
    OwnedArray<PluginDescription> plugins;
    fmt.findAllTypesForFile(plugins,previous.getFullPathName());
    check(plugins.size()==1,"Previous bundle");
    String error;
    auto old=fmt.createInstanceFromDescription(*plugins[0],48000,256,error);
    check(old && old->getParameters().size()==current.getParameters().size(),"Previous parameter count");
    for(int i=0;i<old->getParameters().size();++i)
    {
        auto* from=old->getParameters()[i];
        check(from->getName(64)==current.getParameters()[i]->getName(64),"Previous parameter order");
        // A host may cache an unsnapped float even for a two-way switch.
        // Use legal non-default steps before asking the old plugin to save.
        auto steps=from->getNumSteps();
        auto value=steps>=2 && steps<100 ? (from->getDefaultValue()<.5f?1.f:0.f) : ((i*17+4)%37)/36.f;
        if(from->getName(64)!="Bypass") from->setValueNotifyingHost(value);
    }
    MemoryBlock state;
    old->getStateInformation(state);
    current.setStateInformation(state.getData(),(int)state.getSize());
    for(int i=0;i<old->getParameters().size();++i)
        check(std::abs(old->getParameters()[i]->getValue()-current.getParameters()[i]->getValue())<.001f,
              "Previous state "+old->getParameters()[i]->getName(64)+" old="+String(old->getParameters()[i]->getValue())+
              " new="+String(current.getParameters()[i]->getValue()));
    std::cout<<"Imported state from "<<plugins[0]->version<<std::endl;
}
int main(int argc, char** argv) try
{
    ScopedJuceInitialiser_GUI gui;
    check(argc==3 || argc==4 || argc==6, "Expected bundle, manifest and optionally previous bundle or checks folder and pedal bundles");
    auto file = [&](int i){ return File::isAbsolutePath(argv[i])?File(argv[i]):File::getCurrentWorkingDirectory().getChildFile(argv[i]); };
    VST3PluginFormat format;
    OwnedArray<PluginDescription> found;
    format.findAllTypesForFile(found, file(1).getFullPathName());
    check(found.size() == 1 && !found[0]->isInstrument, "Scan failed");
    std::cout << found[0]->name << " / " << found[0]->manufacturerName << std::endl;
    check(found[0]->name == "Amp-Glassy Sky", "Incorrect VST3 name");
    String error;
    auto p = format.createInstanceFromDescription(*found[0],48000,257,error);
    check(p != nullptr,error);
    StringArray names;
    for (auto* q : p->getParameters()) names.add(q->getName(128));
    std::cout << names.joinIntoString(", ") << std::endl;
    auto doc = JSON::parse(file(2));
    auto* list = doc["parameters"].getArray();
    check(list && list->size() == names.size(), "Host parameter count");
    for (int i=0; i<names.size(); ++i)
    {
        check(names[i] == list->getReference(i)["name"].toString(), "Order " + names[i]);
        auto* q = p->getParameters()[i];
        check(q->isAutomatable(),names[i]);
        const float goal = q->getDefaultValue() > .5f ? 0.f : 1.f;
        q->setValueNotifyingHost(goal);
        MemoryBlock state;
        p->getStateInformation(state);
        q->setValueNotifyingHost(1-goal);
        p->setStateInformation(state.getData(), (int) state.getSize());
        check(std::abs(q->getValue() - goal) < .001f,"Recall " + names[i]);
        q->setValueNotifyingHost(q->getDefaultValue());
    }
    for (int channels : {1,2})
    for (int rate : {44100,48000,96000,192000})
    {
        p->setPlayConfigDetails(channels,channels,rate,257);
        check(p->getTotalNumInputChannels()==channels && p->getTotalNumOutputChannels()==channels,"Layout");
        p->prepareToPlay(rate,257);
        AudioBuffer<float> b(channels,257);
        MidiBuffer midi;
        float peak = 0;
        const int latency = p->getLatencySamples();
        for (int k = 0; k < 128; ++k)
        {
            b.clear();
            for (int i = 0; i < 257; ++i)
                b.setSample(0,i,.13f * std::sin(MathConstants<double>::twoPi * 73 * (k*257+i) / rate));
            p->getParameters()[names.indexOf("Volume")]->setValueNotifyingHost(k / 127.f);
            p->getParameters()[names.indexOf("Oversampling")]->setValueNotifyingHost((k/32)/3.f);
            p->getParameters()[names.indexOf("Spring Reverb")]->setValueNotifyingHost(k/127.f);
            p->processBlock(b,midi);
            check(p->getLatencySamples() == latency && latency > 0, "Latency changed");
            for (int c = 0; c < channels; ++c)
            for (int i = 0; i < 257; ++i)
            {
                const float v = b.getSample(c,i);
                check(std::isfinite(v) && std::abs(v) < 1, "Invalid output");
                peak = std::max(peak,std::abs(v));
            }
        }
        check(peak > .02f,"Silent output");
        std::cout << rate << " Hz, " << channels << " ch, latency " << latency << ", peak " << peak << std::endl;
        p->releaseResources();
    }
    if(argc==4) migration(format,*p,file(3));
    p.reset();
    if(argc==6) compare(format,file(1),file(3),file(4),file(5));
    return 0;
}
catch (const std::exception& e) { std::cerr << e.what() << std::endl; return 1; }
