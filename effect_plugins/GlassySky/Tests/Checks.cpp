#include "../Source/Processor.h"
#include "../Source/Presets.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>

using namespace juce;
using sky::Processor;
static void check(bool valid, String message)
{
    if (!valid) throw std::runtime_error(message.toStdString());
}

static void manifest(Processor& p, File file)
{
    auto doc=JSON::parse(file);
    auto* list=doc["parameters"].getArray();
    check(doc["plugin"].toString()==p.getName() && doc["version"].toString()==JucePlugin_VersionString &&
          list && list->size()==p.getParameters().size(),"Manifest");
    StringArray seen;
    for(int i=0;i<list->size();++i)
    {
        const auto& row=list->getReference(i);
        auto* q=p.state.getParameter(row["id"].toString());
        check(q && p.getParameters()[i]==q && q->getName(64)==row["name"].toString() &&
              !seen.contains(q->getName(64)),"Order or name");
        seen.add(q->getName(64));
        auto near=[](float a,float b){ return std::abs(a-b)<.0002f; };
        check(near(q->convertFrom0to1(q->getDefaultValue()),(float)row["default"]),"Default "+seen[i]);
        auto range=q->getNormalisableRange();
        if (auto* texts=row["choices"].getArray())
        {
            check(q->getNumSteps()==texts->size(),"Choices");
            for(int j=0;j<texts->size();++j)
                check(q->getText(q->convertTo0to1((float)j),64)==(*texts)[j].toString(),"Choice "+seen[i]);
        }
        else if (row["type"].toString()=="bool") check(q->isBoolean(),"Toggle");
        else check(near(range.start,row["min"]) && near(range.end,row["max"]) &&
                   near(range.interval,row["step"]) && near(range.skew,row["skew"]) &&
                   q->getLabel()==row["unit"].toString(),"Range "+seen[i]);
        for(float value:{0.f,.5f,1.f})
        {
            const float snapped=range.snapToLegalValue(range.convertFrom0to1(value));
            check(near(q->convertFrom0to1(q->convertTo0to1(snapped)),snapped),"Mapping "+seen[i]);
        }
    }
    std::cout<<"Manifest OK: "<<seen.size()<<std::endl;
}
static void set(Processor& p,const char* id,float value)
{
    auto* q=p.state.getParameter(id);
    check(q!=nullptr,"Parameter");
    q->setValueNotifyingHost(q->convertTo0to1(value));
}

static void exportSpec(File f)
{
    auto obj=[](){return var(new DynamicObject());};
    auto doc=obj();
    auto* root=doc.getDynamicObject();
    root->setProperty("schemaVersion",1);
    root->setProperty("plugin",JucePlugin_Name);
    root->setProperty("version",JucePlugin_VersionString);
    root->setProperty("kind","effect");
    Array<var> list;
    for(auto& s:sky::specs)
    {
        auto entry=obj();
        auto* e=entry.getDynamicObject();
        e->setProperty("id",s.id); e->setProperty("name",s.name);
        e->setProperty("description",s.info);
        e->setProperty("type",s.toggle?"bool":s.options.isEmpty()?"float":"choice");
        e->setProperty("default",s.toggle?var(s.initial>0):var((double)s.initial));
        if(!s.options.isEmpty()) e->setProperty("choices",s.options);
        else if(!s.toggle)
        {
            e->setProperty("min",(double)s.lo); e->setProperty("max",(double)s.hi);
            e->setProperty("step",std::round(s.step*1000)/1000.);
            e->setProperty("skew",1); e->setProperty("unit",s.unit);
        }
        list.add(entry);
    }
    root->setProperty("parameters",list);
    check(f.replaceWithText(JSON::toString(doc)+"\n"),"Manifest write");
}



static constexpr int rate=48000;
static void writeWave(File f,const AudioBuffer<float>& b)
{
    auto file=f.createOutputStream();
    check(file && file->setPosition(0) && file->truncate().wasOk(),"File");
    std::unique_ptr<OutputStream> stream(std::move(file));
    auto writer=WavAudioFormat().createWriterFor(stream,AudioFormatWriterOptions()
                .withSampleRate(rate).withNumChannels(b.getNumChannels()).withBitsPerSample(24));
    check(writer && writer->writeFromAudioSampleBuffer(b,0,b.getNumSamples()),"WAV");
}

static AudioBuffer<float> phrase()
{
    AudioBuffer<float> b(2,rate*6);
    b.clear();
    Random rng(13455);
    // Open voicings and a rising tremolo line. A separate pick position,
    // tuning drift and attack time for each side simulate two takes.
    auto note=[&](int c,double t,int midi,double len,float amplitude)
    {
        int start=roundToInt(rate*(t+rng.nextDouble()*.008));
        int n=std::min(roundToInt(len*rate),b.getNumSamples()-start);
        double f=440*std::pow(2.,(midi-69+(c?.03:-.03))/12.);
        double pos=.09+.055*rng.nextDouble();
        auto* x=b.getWritePointer(c,start);
        for(int h=1;h<=55 && h*f<13000;++h)
        {
            double w=MathConstants<double>::twoPi*f*h*std::sqrt(1+h*h*.000003)/rate;
            double a=amplitude*std::sin(h*pos*3.14159)*std::sin(h*.42)/std::pow(h,1.19);
            double decay=std::exp(-(1.08+.23*h)/rate);
            double y1=0,y2=-std::sin(w),factor=2*std::cos(w);
            for(int i=0;i<n;++i)
            {
                double y=factor*y1-y2;
                y2=y1; y1=y;
                x[i]+=(float)(a*y*std::min({1.,i/100.,(n-i)/1300.}));
                a*=decay;
            }
        }
    };
    for(int c=0;c<2;++c)
    {
        int chords[][6]{{38,45,50,54,57,64},{35,42,50,54,57,62},{31,38,47,50,57,62},{33,40,47,52,57,61}};
        for(int beat=0;beat<4;++beat)
            for(int string=0;string<6;++string)
                note(c,.045+beat*1.375+string*(beat==0?.105:.013),chords[beat][string],1.42,.13f);
        for(int j=0;j<16;++j) note(c,2.81+j*.15,j<4?66:j<8?69:j<12?64:61,.165,.115f);
    }
    b.applyGain(.24f/b.getMagnitude(0,b.getNumSamples()));
    return b;
}



static void preview(Processor& p,File out)
{
    std::unique_ptr<AudioProcessorEditor> ui(p.createEditor());
    auto snapshot=[&](String name){
        FileOutputStream f(out.getChildFile(name+".png"));
        f.setPosition(0); f.truncate();
        check(PNGImageFormat().writeImageToStream(ui->createComponentSnapshot(ui->getLocalBounds()),f),"PNG");
    };
    snapshot("GlassySky");
    bool opened=false;
    for(auto* child:ui->getChildren())
        for(auto* control:child->getChildren())
            if(auto* button=dynamic_cast<TextButton*>(control); button && button->getButtonText()=="CAB + MICS")
            {
                button->onClick();
                opened=true;
            }
    check(opened,"Cabinet controls");
    snapshot("Cabinet");
    ui.reset();
    set(p,"treble",7.2f);
    ui.reset(p.createEditor());
    bool ok=false;
    for(auto* child:ui->getChildren())
        for(auto* control:child->getChildren())
            if(auto* s=dynamic_cast<Slider*>(control); s && s->getName()=="Treble")
                ok=std::abs(s->getValue()-7.2)<.001;
    check(ok,"Editor after automation");
    set(p,"treble",5);
    ui.reset();
    auto saved=p.params.read();
    set(p,"input",-7); set(p,"output",4); set(p,"oversampling",2);
    set(p,"cabinet",2); set(p,"sensitivity",1); set(p,"micB",1);
    auto protectedSettings=p.params.read();
    for(int j=0;j<(int)std::size(sky::patches);++j)
    {
        sky::applyPatch(p.params,j);
        auto v=p.params.read();
        check(sky::matchPatch(v)==j,"Preset recall");
        for(auto k:{sky::input,sky::output,sky::oversampling,sky::cabinet,sky::sensitivity,sky::micB})
            check(v[k]==protectedSettings[k],"Preset changed routing");
    }
    for(int i=0;i<sky::count;++i) p.params.set((sky::Key)i,saved[i]);
    std::cout<<"Editor and eight patches OK"<<std::endl;
}
static float difference(const AudioBuffer<float>& a,const AudioBuffer<float>& b,int channel)
{
    float peak=0;
    for(int i=0;i<a.getNumSamples();++i)
        peak=std::max(peak,std::abs(a.getSample(channel,i)-b.getSample(channel,i)));
    return peak;
}

static void processing()
{
    sky::Engine a,b;
    a.prepare(rate,127,2);
    b.prepare(rate,511,2);
    auto v=sky::defaults();
    check(v[sky::oversampling]==0 && v[sky::modulation]==0 && v[sky::spring]==0 && v[sky::cabinet]==0,"Factory startup");
    int latency=a.latencySamples();
    std::cout<<"Fixed delay "<<latency<<" samples"<<std::endl;
    AudioBuffer<float> impulse(2,4097);
    impulse.clear(); impulse.setSample(0,0,.2f);
    for(int mode=0;mode<4;++mode)
    {
        v[sky::oversampling]=(float)mode;
        v[sky::cabinet]=2;
        a.reset();
        auto x=impulse; a.process(x,v);
        check(x.getMagnitude(1,0,4097)==0,"Channel leakage");
        int where=0;
        for(int i=1;i<4097;++i) if(std::abs(x.getSample(0,i))>std::abs(x.getSample(0,where))) where=i;
        check(std::abs(where-latency)<=1,"Incorrect phase alignment "+String(where));
        std::cout<<"OS "<<(1<<mode)<<"x, direct peak "<<x.getMagnitude(0,4097)<<" at "<<where<<std::endl;
        v[sky::bypass]=1;
        a.reset(); x=impulse; a.process(x,v);
        check(x.getSample(0,latency)==.2f && x.getMagnitude(0,latency)==0,"Bypass");
        v[sky::bypass]=0;
    }
    auto dry=phrase(); v=sky::defaults();
    a.reset(); b.reset();
    auto original=dry,other=dry;
    a.process(original,v); b.process(other,v);
    check(difference(original,other,0)<1.e-6f,"Block independence");
    v[sky::modulation]=1;
    auto ch=dry;
    a.reset(); a.process(ch,v);
    check(difference(ch,original,0)<1.e-6f && difference(ch,original,1)>.01f,"Stereo chorus");
    auto unchanged=dry; b.reset(); b.process(unchanged,sky::defaults());
    check(difference(unchanged,original,1)==0,"Independent engine");
    v[sky::speed]=9; v[sky::depth]=9;
    auto fixed=dry; a.reset(); a.process(fixed,v);
    check(difference(ch,fixed,1)==0,"Chorus must ignore vibrato controls");
    v[sky::modulation]=2;
    auto vib=dry; a.reset(); a.process(vib,v);
    check(difference(vib,original,0)>.01f && difference(vib,ch,1)>.01f,"Vibrato");
    v[sky::modulation]=0;
    v[sky::spring]=8;
    a.reset(); auto hit=impulse; a.process(hit,v);
    AudioBuffer<float> tail(2,rate*4); tail.clear(); a.process(tail,v);
    check(tail.getMagnitude(0,rate)>.00001f && tail.getMagnitude(rate*3,rate)<.00001f,"Reverb decay");
    a.reset(); tail.clear(); a.process(tail,v);
    check(tail.getMagnitude(0,rate*4)==0,"Reset spring");
    Random random(88);
    for(int n=0;n<260;++n)
    {
        for(int k=0;k<sky::count;++k)
        {
            auto& s=sky::specs[k];
            v[k]=s.lo+std::round(random.nextFloat()*(s.hi-s.lo)/s.step)*s.step;
        }
        AudioBuffer<float> x(2,1+random.nextInt(1497));
        for(int i=0;i<x.getNumSamples();++i)
            for(int c=0;c<2;++c) x.setSample(c,i,random.nextFloat()*4-2);
        a.process(x,v);
        for(int i=0;i<x.getNumSamples();++i)
            for(int c=0;c<2;++c) check(std::isfinite(x.getSample(c,i)),"Finite under automation");
    }
    std::cout<<"Bypass, stereo, modulation, spring, automation and block sizes OK"<<std::endl;
}
static void cleanLevel()
{
    sky::Engine amp;
    amp.prepare(rate,64,2);
    AudioBuffer<float> b(2,rate);
    for(int i=0;i<rate;++i)
    {
        auto x=.25f*std::sin(MathConstants<float>::twoPi*(i%480)/480*11);
        b.setSample(0,i,x);
        b.setSample(1,i,x*.25f);
    }
    amp.process(b,sky::defaults());
    auto gain=b.getRMSLevel(0,rate/2,rate/2)*std::sqrt(2.f)*4;
    float residual=0;
    for(int i=rate/2;i<rate;++i)
        residual=std::max(residual,std::abs(b.getSample(0,i)-4*b.getSample(1,i)));
    std::cout<<"Default, 1100 Hz, -12 dBFS: gain "<<Decibels::gainToDecibels(gain)
             <<" dB, scaled channel difference "<<residual<<std::endl;
    check(residual<1.e-5f && gain>.5f && gain<1.5f,"Linear clean range");
}
static void transitions()
{
    sky::Stage stage;
    stage.prepare(rate,64,2,false);
    stage.reset(0);
    AudioBuffer<float> b(2,64);
    float worst=0;
    for(int mode:{0,3,1,2,0})
        for(int block=0;block<24;++block)
        {
            for(int c=0;c<2;++c) std::fill_n(b.getWritePointer(c),64,.25f);
            stage.process(sky::Block(b),mode);
            if(mode==0 && block<2) continue;
            for(int i=0;i<64;++i) worst=std::max(worst,std::abs(b.getSample(0,i)*4-1));
        }
    std::cout<<"Stage switching peak error "<<worst*100<<" %"<<std::endl;
    check(worst<.002f,"Cold rate switch");
    sky::MicPair mics;
    auto micValues=sky::defaults();
    mics.prepare(rate);
    mics.select(micValues,true);
    micValues[sky::micA]=3;
    mics.select(micValues,false);
    for(int i=0;i<720;++i)
    {
        mics.advance();
        auto& m=mics.current[0];
        check(m.body<=.00001f && m.air>=.089f && m.air<=.161f,"Mic crossed an unrelated response");
    }
    check(std::abs(mics.current[0].air-.16f)<.00001f,"Mic transition end");
    sky::Engine e;
    auto v=sky::defaults();
    e.prepare(rate,64,2);
    for(int f:{82,180,440,1100,2500,3100,5000,8000})
    {
        AudioBuffer<float> wave(2,rate/2);
        for(int i=0;i<rate/2;++i)
            wave.setSample(0,i,.2f*std::sin(MathConstants<double>::twoPi*f*i/rate));
        wave.clear(1,0,rate/2);
        e.reset();
        e.process(wave,v);
        float gain=wave.getRMSLevel(0,rate/4,rate/4)*std::sqrt(2.f)*5;
        std::cout<<f<<" Hz  "<<Decibels::gainToDecibels(gain)<<" dB"<<std::endl;
    }
    for(int scenario=0;scenario<3;++scenario)
    {
        v[sky::cabinet]=scenario==1?2.f:0.f;
        v[sky::spring]=scenario==2?4.f:0.f;
        e.reset();
        double best=1e10;
        for(int pass=0;pass<3;++pass)
        {
            auto start=Time::getMillisecondCounterHiRes();
            for(int j=0;j<3000;++j)
            {
                for(int c=0;c<2;++c) std::fill_n(b.getWritePointer(c),64,j%2?.1f:-.1f);
                e.process(b,v);
            }
            best=std::min(best,Time::getMillisecondCounterHiRes()-start);
        }
        std::cout<<"4 seconds stereo, "<<(scenario==0?"default":scenario==1?"direct":"spring")<<" "<<best<<" ms"<<std::endl;
    }
}
static void recall(File dir)
{
    Processor p,q;
    p.prepareToPlay(rate,128);
    q.prepareToPlay(rate,128);
    MemoryBlock empty;
    q.getStateInformation(empty);
    MidiBuffer midi;
    AudioBuffer<float> ir(2,512);
    ir.clear(); ir.setSample(0,80,.65f); ir.setSample(1,130,.33f);
    auto file=dir.getChildFile("fixture.wav");
    writeWave(file,ir);
    check(p.loadIR(file) && !p.loadIR(dir.getChildFile("Cabinet.png")),"WAV validation");
    set(p,"middle",7.5f);
    MemoryBlock saved;
    p.getStateInformation(saved);
    check(q.display.filename().isEmpty() && q.params.read()[sky::middle]==5,"Instance isolation");
    q.setStateInformation(saved.getData(),(int)saved.getSize());
    check(q.display.filename()=="fixture.wav" && q.params.read()==p.params.read(),"IR recall");
    q.prepareToPlay(rate,128);
    auto render=[&](Processor& proc)
    {
        proc.reset();
        AudioBuffer<float> x(2,4096); x.clear();
        x.setSample(0,0,.2f); x.setSample(1,0,.2f);
        proc.processBlock(x,midi); return x;
    };
    auto x=render(p),y=render(q);
    auto n=p.getLatencySamples();
    check(x.getMagnitude(0,0,n+70)<.00001f && x.getMagnitude(0,n+80,12)>.01f &&
          x.getMagnitude(1,0,n+120)<.00001f && x.getMagnitude(1,n+130,12)>.01f,"Stereo IR");
    check(difference(x,y,0)<.00001f && difference(x,y,1)<.00001f,"IR audio restore");
    p.setStateInformation(empty.getData(),(int)empty.getSize());
    p.reset();
    check(p.display.filename().isEmpty() && q.display.filename()=="fixture.wav","Reset isolation");
    auto z=render(q);
    check(difference(y,z,1)<.00001f && render(p).getMagnitude(0,n,60)>.001f,"Independent reset");
    std::cout<<"Embedded stereo IR recall and two processors OK"<<std::endl;
}

int main(int argc,char** argv) try
{
    ScopedJuceInitialiser_GUI gui;
    check(argc>=3,"Expected manifest and output directory");
    auto file=[&](int i){return File::getCurrentWorkingDirectory().getChildFile(argv[i]);};
    auto out=file(2);
    check(out.createDirectory().wasOk(),"Output");
    Processor p;
    if(argc>3 && String(argv[3])=="--export") exportSpec(file(1));
    manifest(p,file(1));
    preview(p,out);
    writeWave(out.getChildFile("SyntheticDI.wav"),phrase());
    processing();
    cleanLevel();
    transitions();
    recall(out);
    return 0;
}
catch(const std::exception& e) { std::cerr<<e.what()<<std::endl; return 1; }
