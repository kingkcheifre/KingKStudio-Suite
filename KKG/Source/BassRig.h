#pragma once
// KingKBass only. All factory responses are synthesized here, without recordings.
struct BassRig {
    using Buffer=juce::AudioBuffer<float>;
    using Conv=juce::dsp::Convolution;
    static constexpr const char* amps[]={"Royal SV / Tube","Precision / Solid State","Siege / Metal"};
    static constexpr const char* boxes[]={"Sealed 8x10","Ported 4x10","Punch 2x12","Deep 1x15"};
    struct Sound {
        const char* name;
        int amp,cab;
        float gain,di,hz,bass,mid,high,presence,comp,drive,output;
    };
    static constexpr Sound sounds[]={
        {"Clean DI",1,1, .10f,1,110,.50f,.50f,.50f,.50f,0,0,1},
        {"Classic Tube",0,0, .48f,.19f,115,.57f,.60f,.46f,.41f,.34f,.08f,.81f},
        {"Modern Metalcore",2,0, .63f,.29f,175,.54f,.58f,.61f,.63f,.52f,.31f,.78f},
        {"Aggressive Deathcore",2,1, .86f,.22f,210,.57f,.50f,.66f,.68f,.65f,.52f,.71f},
        {"Hardcore Grind",0,2, .76f,.15f,145,.49f,.69f,.55f,.56f,.48f,.43f,.72f},
        {"Nu Metal",2,3, .55f,.34f,125,.62f,.36f,.56f,.54f,.49f,.24f,.83f},
        {"Progressive Metal",1,1, .50f,.27f,195,.52f,.56f,.63f,.61f,.42f,.26f,.85f},
        {"Warm Clean Bass",0,3, .19f,.41f,95,.55f,.52f,.38f,.35f,.28f,0,.93f}
    };
    std::atomic<bool> modern{true};
    std::atomic<bool> metalProduction{false};
    std::atomic<int> cabinet{1};
    int lastBox=-1, delay=192, diPos=0,wetPos=0;
    int namPos[2]{};
    std::vector<float> namLine[2];
    double sr=48000;
    juce::dsp::ProcessSpec spec{48000,512,2};
    juce::dsp::ConvolutionMessageQueue queue;
    std::unique_ptr<Conv> engines[5];
    Buffer dry,diLine,wetLine;
    struct Channel {float clean=0,body=0,high=0,edge=0,sag=0,polish=0;
                    float previousDrive=0,dc=0,attack=0;};
    Channel channels[2]{};
    float envelope=0, reduction=1;
    // Even, windowed impulse: enclosure rolloff, speaker resonances, cone breakup
    // and short baffle reflections. Identical group delay in every factory cab.
    Buffer impulse(int box) const {
        struct Cabinet {double bottom,thump,body,scoop,bite,top,reflection;};
        constexpr Cabinet data[]={
          {38,.21,.24,.08,.27,4750,.00038},{44,.34,.05,.17,.43,6450,.00023},
          {42,.18,.32,.03,.19,4210,.00051},{31,.40,.12,.20,.08,3250,.00068}};
        auto v=data[box];
        Buffer h(1,2*delay+1);
        for(int i=0;i<=delay;++i){
            double t=i/sr;
            auto lp=[&](double f){return i?std::sin(juce::MathConstants<double>::twoPi*f*t)/(juce::MathConstants<double>::pi*i):2*f/sr;};
            auto band=[&](double f,double w){return 2*std::cos(6.283185307*f*t)*lp(w);};
            double y=.50*lp(v.top)+.32*lp(v.top*.74)+.18*lp(v.top*1.18)-lp(v.bottom)
                    +v.thump*band(98,65)+v.body*band(255,112)-v.scoop*band(650,245)
                    +v.bite*band(1950+170*box,640)-.27*band(v.top*.87,410);
            double window=.42+.5*std::cos(juce::MathConstants<double>::pi*i/delay)+.08*std::cos(6.283185307*i/delay);
            h.setSample(0,delay+i,float(y*window));h.setSample(0,delay-i,float(y*window));
        }
        int bounce=juce::roundToInt(v.reflection*sr);
        h.addSample(0,delay+bounce,.044f);h.addSample(0,delay-bounce,.044f);
        return h;
    }
    std::unique_ptr<Conv> build(Buffer&& h,double rate){
        auto result=std::make_unique<Conv>(queue);
        result->loadImpulseResponse(std::move(h),rate,Conv::Stereo::yes,Conv::Trim::no,Conv::Normalise::no);
        result->prepare(spec);
        return result;
    }
    void prepare(double rate,int block,int outputs){
        sr=rate;delay=juce::jmax(1,juce::roundToInt(sr*.004));spec={sr,juce::uint32(block),juce::uint32(outputs)};
        dry.setSize(2,block);diLine.setSize(2,delay);wetLine.setSize(2,delay);
        diLine.clear();wetLine.clear();diPos=wetPos=0;lastBox=-1;
        for(auto& c:channels)c={};
        envelope=0;reduction=1;
        for(int i=0;i<4;++i)engines[i]=build(impulse(i),sr);
        engines[4].reset();
    }
    // Decode off the render thread. Align both channels together so stereo
    // timing survives. Limit to a cabinet-length response, not a room reverb.
    std::unique_ptr<Conv> custom(const juce::File& file){
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> r(wav.createReaderFor(file.createInputStream().release(),true));
        if(!r||r->sampleRate<8000||r->sampleRate>384000||!r->numChannels||r->lengthInSamples<=0)return {};
        int size=int(std::min(r->lengthInSamples,juce::int64(r->sampleRate*.5)));
        Buffer raw(int(std::min(2u,r->numChannels)),size);
        if(!r->read(&raw,0,size,0,true,true))return {};
        int peak=0;float mag=0;
        for(int c=0;c<raw.getNumChannels();++c)for(int i=0;i<size;++i){
            float x=raw.getSample(c,i);if(!std::isfinite(x))return {};
            if(std::abs(x)>std::abs(mag)){mag=x;peak=i;}
        }
        if(std::abs(mag)<1.e-7f)return {};
        int pad=juce::roundToInt(delay*r->sampleRate/sr),begin=std::max(0,peak-pad);
        Buffer h(raw.getNumChannels(),size-peak+pad);h.clear();
        for(int c=0;c<h.getNumChannels();++c)
            h.copyFrom(c,pad-peak+begin,raw,c,begin,size-begin);
        if(mag<0)h.applyGain(-1.f);
        auto result=std::make_unique<Conv>(queue);
        result->loadImpulseResponse(std::move(h),r->sampleRate,Conv::Stereo::yes,Conv::Trim::no,Conv::Normalise::yes);
        result->prepare(spec);return result;
    }
    void align(Buffer& b,Buffer& ring,int& pos){
        for(int i=0;i<b.getNumSamples();++i){
            for(int c=0;c<b.getNumChannels();++c)std::swap(b.getWritePointer(c)[i],ring.getWritePointer(c)[pos]);
            if(++pos==delay)pos=0;
        }
    }
    void capture(Buffer& b){
        Buffer view(dry.getArrayOfWritePointers(),b.getNumChannels(),b.getNumSamples());
        for(int c=0;c<b.getNumChannels();++c)view.copyFrom(c,0,b,c,0,b.getNumSamples());
        align(view,diLine,diPos);
    }
    void speaker(Buffer& b,Buffer& scratch,float mix,bool customLoaded){
        int id=customLoaded&&engines[4]?4:cabinet.load();
        if(mix<=0||!engines[id]){
            align(b,wetLine,wetPos);lastBox=-1;return;
        }
        auto& conv=*engines[id];if(lastBox!=id)conv.reset();lastBox=id;
        for(int c=0;c<b.getNumChannels();++c)scratch.copyFrom(c,0,b,c,0,b.getNumSamples());
        auto block=juce::dsp::AudioBlock<float>(scratch).getSubsetChannelBlock(0,b.getNumChannels()).getSubBlock(0,b.getNumSamples());
        juce::dsp::ProcessContextReplacing<float> ctx(block);
        conv.process(ctx);
        align(b,wetLine,wetPos);
        for(int c=0;c<b.getNumChannels();++c){
            b.applyGain(c,0,b.getNumSamples(),1-mix);b.addFrom(c,0,scratch,c,0,b.getNumSamples(),mix);
        }
    }
    float pole(float hz)const{return float(-std::expm1(-6.283185307*hz/sr));}
    void compress(Buffer& b,float amount,float release,float level){
        float attack=pole(23),rel=pole(3.6f-3.2f*release),th=.36f-.31f*amount;
        for(int i=0;i<b.getNumSamples();++i){
            float x=0;
            for(int c=0;c<b.getNumChannels();++c)x=std::max(x,std::abs(b.getSample(c,i)));
            envelope+=(x>envelope?attack:rel)*(x-envelope);
            float target=envelope>th?std::pow(th/envelope,amount*.86f):1.f;
            reduction+=(target<reduction?attack:rel)*(target-reduction);
            for(int c=0;c<b.getNumChannels();++c)b.getWritePointer(c)[i]*=reduction*(1+.42f*amount)*level;
        }
    }
    void amp(Buffer& b,int model,float gain,float split,float bass,float mid,float treble,float presence,float sag){
        const bool tube=model==0,metal=model==2;
        float cross=pole(split),lower=pole(tube?195:metal?135:165),upper=pole(tube?960:metal?1450:1180);
        float top=pole(3250),smooth=pole(tube?4800:metal?7200:12000),response=pole(6);
        auto eq=[](float v){return std::exp2(3.f*(v-.5f));};
        float lo=eq(bass)*(tube?1.10f:1.f),body=eq(mid)*(metal?.87f:1.f),hi=eq(treble),edge=eq(presence);
        float drive=1+(tube?8:metal?28:2)*gain*gain;
        const float attackPole=pole(180),dcPole=pole(18);
        for(int c=0;c<b.getNumChannels();++c){
            auto& s=channels[c];auto* p=b.getWritePointer(c);
            for(int i=0;i<b.getNumSamples();++i){
                float x=p[i];s.clean+=cross*(x-s.clean);
                float high=x-s.clean;
                s.sag+=response*(std::abs(x)-s.sag);
                float a=high*drive;
                if(metalProduction.load()){
                    // Drive only the complementary upper band. A short
                    // envelope emphasizes the pick transient before the
                    // asymmetric preamp stages, with midpoint evaluation
                    // to reduce high-frequency folding.
                    s.attack+=attackPole*(std::abs(high)-s.attack);
                    float pick=1.f+std::min(.45f,4.f*std::max(0.f,std::abs(high)-s.attack));
                    float input=a*pick/(1.f+2.f*sag*s.sag*s.sag);
                    auto stage=[](float z){
                        float first=std::tanh(z+.22f)-.21651806f;
                        return std::tanh(1.35f*first);
                    };
                    float y=.5f*(stage(.5f*(s.previousDrive+input))+stage(input));
                    s.previousDrive=input;s.dc+=dcPole*(y-s.dc);
                    high=(y-s.dc)/(1.f+.30f*(drive-1));
                }else if(tube){
                    a*=1.f/(1+3*sag*s.sag);
                    high=(std::tanh(a+.13f)-.12927258f)/(1+.38f*(drive-1));
                }else if(metal){
                    high=std::tanh(1.45f*std::tanh(a))/(1+.24f*(drive-1));
                }else high=a/(1+.6f*std::abs(a))/(1+.58f*(drive-1));
                x=s.clean+high;
                s.body+=lower*(x-s.body);s.high+=upper*(x-s.high);s.edge+=top*(x-s.edge);
                float y=lo*s.body+body*(s.high-s.body)+hi*(s.edge-s.high)+edge*(x-s.edge);
                s.polish+=smooth*(y-s.polish);p[i]=s.polish;
            }
        }
    }
};
