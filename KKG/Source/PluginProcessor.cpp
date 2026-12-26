#include <JuceHeader.h>
#include <BinaryData.h>
#include "CabinetLibrary.h"
#include "Equipment.h"
#include "Tuner.h"
#include <NAM/get_dsp.h>
#include <NAM/slimmable.h>
#include <array>
#include <cmath>
#include <cstring>
#if defined(__AVX2__) || defined(_M_AVX2)
#include <immintrin.h>
#define KKG_VECTOR_RATE_BRIDGE 1
#endif
#ifdef KINGK_BASS
static constexpr bool bassRig=true;
#else
static constexpr bool bassRig=false;
#endif
static constexpr auto rigBadge=bassRig?"KKB":"KKG";
// Polyphase windowed sinc with a causal 24-frame history on either side.
// Clock positions are computed from absolute sample counts, never rounded per DAW block.
struct RateBridge
{
    struct Filter
    {
        static constexpr int taps = 48, phases = 256;
        std::vector<float> table, ring;
        long long end = 0, read = 0;
        double step = 1;
        void reset(double from, double to, int block)
        {
            step = from / to;
            end = read = 0;
            const int length = block + taps + 16;
#ifdef KKG_VECTOR_RATE_BRIDGE
            ring.assign(2 * length, 0);
#else
            ring.assign(length, 0);
#endif
            table.resize(taps * phases);
            double cutoff = .94 * std::min(1., to / from);
            for (int j = 0; j < phases; j++)
            {
                double total = 0;
                for (int i = 0; i < taps; i++)
                {
                    double t = i - 24. + j / double(phases);
                    double a = juce::MathConstants<double>::pi * t;
                    double w = .42 + .5 * std::cos(a / 24) + .08 * std::cos(a / 12);
                    float h = float(w * (a == 0 ? cutoff : std::sin(cutoff * a) / a));
                    table[j * taps + i] = h;
                    total += h;
                }
                for (int i = 0; i < taps; i++)
                    table[j * taps + i] /= float(total);
#ifdef KKG_VECTOR_RATE_BRIDGE
                std::reverse(table.begin() + j * taps, table.begin() + (j + 1) * taps);
#endif
            }
        }
        void push(const float *p, int n)
        {
#ifdef KKG_VECTOR_RATE_BRIDGE
            const size_t length = ring.size() / 2;
            size_t at = size_t(end % length);
            end += n;
            for (int i = 0; i < n; ++i) {
                ring[at] = ring[at + length] = p[i];
                if (++at == length) at = 0;
            }
#else
            for (int i = 0; i < n; i++)
                ring[size_t(end++) % ring.size()] = p[i];
#endif
        }
        float pop()
        {
            double t = double(read++) * step;
            auto idx = (long long)t;
            int phase = juce::jlimit(0, phases - 1, int((t - idx) * phases));
            auto *h = table.data() + phase * taps;
#ifdef KKG_VECTOR_RATE_BRIDGE
            const size_t length = ring.size() / 2;
            const float* x = ring.data() + size_t(idx % length) + length - (taps - 1);
            auto a = _mm256_mul_ps(_mm256_loadu_ps(x), _mm256_loadu_ps(h));
            auto b = _mm256_mul_ps(_mm256_loadu_ps(x+8), _mm256_loadu_ps(h+8));
            auto c = _mm256_mul_ps(_mm256_loadu_ps(x+16), _mm256_loadu_ps(h+16));
            a = _mm256_fmadd_ps(_mm256_loadu_ps(x+24), _mm256_loadu_ps(h+24), a);
            b = _mm256_fmadd_ps(_mm256_loadu_ps(x+32), _mm256_loadu_ps(h+32), b);
            c = _mm256_fmadd_ps(_mm256_loadu_ps(x+40), _mm256_loadu_ps(h+40), c);
            auto sum = _mm256_add_ps(_mm256_add_ps(a,b),c);
            auto lo = _mm_add_ps(_mm256_castps256_ps128(sum),_mm256_extractf128_ps(sum,1));
            lo = _mm_add_ps(lo,_mm_movehl_ps(lo,lo));
            lo = _mm_add_ss(lo,_mm_shuffle_ps(lo,lo,1));
            return _mm_cvtss_f32(lo);
#else
            int at = int(idx % ring.size());
            float y = 0;
            for (int i = 0; i < taps; i++)
            {
                y += ring[at] * h[i];
                if (--at < 0)
                    at = int(ring.size()) - 1;
            }
            return y;
#endif
        }
    };
    Filter input, output;
    std::vector<float> in, out, prior;
    void prepare(double host, double native, int n)
    {
        int capacity = int(std::ceil(n * native / host)) + 8;
        in.resize(capacity);
        out.resize(capacity);
        prior.resize(capacity);
        input.reset(host, native, n);
        output.reset(native, host, capacity);
    }
    int convert(const float *x, int n)
    {
        if (input.step == 1)
        {
            std::copy_n(x, n, in.data());
            return n;
        }
        input.push(x, n);
        int count = 0;
        while (input.read * input.step < input.end)
            in[count++] = input.pop();
        return count;
    }
    void restore(float *x, int n, int frames)
    {
        if (input.step == 1)
        {
            std::copy_n(out.data(), n, x);
            return;
        }
        output.push(out.data(), frames);
        for (int i = 0; i < n; i++)
            x[i] = output.pop();
    }
};

struct LiveLoop
{
    juce::AudioBuffer<float> track, history;
    enum Command
    {
        none,
        record,
        play,
        dub,
        stop,
        undo,
        clear
    };
    std::atomic<int> command{none}, mode{stop};
    std::atomic<bool> reverse{false}, half{false}, sync{false};
    int length = 0, position = 0, written = 0, limit = 0;
    bool tick = false;
    void prepare(double rate)
    {
        limit = int(juce::jmin(rate * 30, 2880000.0));
        track.setSize(2, limit);
        history.setSize(2, limit);
        length = position = written = 0;
        mode = stop;
        command = none;
    }
    void run(juce::AudioBuffer<float> &buffer, int beat)
    {
        int action = command.exchange(none);
        if (action == clear)
        {
            mode = stop;
            length = position = written = 0;
            return;
        }
        if (action == record)
        {
            length = position = written = 0;
            mode = record;
        }
        if (action == stop)
        {
            mode = stop;
            position = 0;
        }
        if (action == play || action == dub)
        {
            if (mode == record && sync && beat > 0 && length >= beat)
                length -= length % beat;
            if (length > 0)
            {
                if (mode == record)
                    position = 0;
                mode = action;
                if (action == dub)
                {
                    position = 0;
                    written = 0;
                }
            }
        }
        if (action == undo && written > 0)
        {
            mode = undo;
            position = 0;
        }
        if (mode == stop)
            return;
        for (int i = 0; i < buffer.getNumSamples(); i++)
        {
            int m = mode.load();
            for (int c = 0; c < buffer.getNumChannels(); c++)
            {
                auto &x = buffer.getWritePointer(c)[i];
                auto &sample = track.getWritePointer(c)[position];
                if (m == record)
                    sample = x;
                else
                {
                    if (m == undo && position < written)
                        sample = history.getSample(c, position);
                    if (m == dub)
                    {
                        history.setSample(c, position, sample);
                        sample += x;
                        x = sample;
                    }
                    else
                        x += sample;
                }
            }
            if (m == record)
            {
                if (++length == limit)
                {
                    mode = play;
                    position = 0;
                }
                else
                    ++position;
            }
            else if (m == dub || m == undo)
            {
                if (m == dub)
                    written = position + 1;
                if (++position >= length)
                {
                    if (m == undo)
                        written = 0;
                    position = 0;
                    mode = play;
                }
            }
            else if (!half || (tick = !tick))
                position = (position + (reverse ? length - 1 : 1)) % length;
        }
    }
};
#include "CrownTone.h"
#ifdef KINGK_BASS
#include "BassRig.h"
#endif
class Processor final : public juce::AudioProcessor, private juce::AsyncUpdater
{
  public:
    CrownTone tone;
#ifdef KINGK_BASS
    BassRig bassUnit;
    bool hasCabIR()const{return irLoaded.load();}
    void activateBassEngine(){
        if(bassUnit.modern)return;
        bassUnit.modern=true;
        state.state.setProperty("bassRevision",1,nullptr);
        setLatencySamples(latency.getNumSamples()+pitchLatency.load()+cabLatency());
    }
    void selectBox(int box){
        clearCabinet();
        bassUnit.cabinet=juce::jlimit(0,3,box);
        state.state.setProperty("bassBox",bassUnit.cabinet.load(),nullptr);
        state.state.removeProperty("micPoint",nullptr);
    }
    void bassPreset(int index){
        auto& v=BassRig::sounds[index];
        bool switching=!bassUnit.modern;
        bassUnit.modern=true;
        state.state.setProperty("bassRevision",1,nullptr);
        bassUnit.metalProduction=index>=2&&index<=6;
        state.state.setProperty("bassMetalProduction",bassUnit.metalProduction.load(),nullptr);
        state.state.setProperty("bassPreset",index,nullptr);
        factory(v.amp);
        selectBox(v.cab);
        setParam("Gain",v.gain);setParam("BassDI",v.di);setParam("BassCrossover",(v.hz-60)/260);
        setParam("Bass",v.bass);setParam("Mid",v.mid);setParam("Treble",v.high);
        setParam("Presence",v.presence);setParam("Comp",v.comp);setParam("Drive",v.drive);
        setParam("Output",v.output);setParam("Cabinet",1);setParam("EQ",.5f);
        setParam("AmpOn",index?1:0);setParam("CabOn",index?1:0);
        setParam("EQOn",index?1:0);setParam("Delay",0);setParam("Reverb",0);
        setParam("LowCut",.012f);setParam("HighCut",.96f);
        setParam("Body",0);setParam("Suppress",0);setParam("Match",0);
        route("Comp,Drive,Amp,Cab,EQ");
        if(switching)setLatencySamples(latency.getNumSamples()+pitchLatency.load()+cabLatency());
    }
#endif
    int cabLatency()const{
#ifdef KINGK_BASS
        if(bassUnit.modern)return bassUnit.delay;
#endif
        return 0;
    }
    std::atomic<int> pitchLatency{0};
    void handleAsyncUpdate() override {
        setLatencySamples(latency.getNumSamples()+pitchLatency.load()+cabLatency());
        int index=pendingRig.exchange(-1);
        if(index>=0)recallRig(index);
    }
    ~Processor() override {cancelPendingUpdate();}
    int latencyIndex = 0;
    juce::AudioBuffer<float> latency;
    unsigned long long neuralBlocks = 0;
    LiveLoop loop;
    juce::AudioProcessorValueTreeState state;
    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{"amp", 1}, "Amplifier",
            bassRig ? juce::StringArray{"Royal SV / Tube","Precision / Solid State","Siege / Metal","Legacy 4",
                              "Legacy 5","Legacy 6","Legacy 7","Legacy 8","Legacy 9","Legacy 10","Legacy 11","Legacy 12"}
                    : juce::StringArray{"Warden 6505", "Dual Wrecktifier", "Fang 5150 III", "Fried-Man EB-100", "Kingsman CJM800",
                              "Tangerine Rockverb", "Petrol VH4", "SLO Jam-100", "Bender Twin Reverb", "Dolan JC-120",
                              "Pegam SVT", juce::String::fromUTF8("V\xc3\xb8x Crown 30")},
            0));
        for (auto name : {"Gain", "Bass", "Mid", "Treble", "Presence", "Boost", "Gate", "Cabinet", "Output"})
            l.add(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{name, 1}, name, 0.f, 1.f,
                juce::String(name) == "Output"                                  ? 0.65f
                : juce::String(name) == "Boost" || juce::String(name) == "Gate" ? 0.f
                                                                                : 0.5f));
        for (auto n :
             {"Drive", "Dist", "Fuzz", "Comp", "Chorus", "Flanger", "Phaser", "Tremolo", "Delay", "Reverb", "LoFi"})
            l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{n, 1}, n, 0.f, 1.f, 0.f));
        for (auto n : {"Drive", "Dist", "Fuzz", "Comp", "Chorus", "Flanger", "Phaser", "Tremolo", "Delay", "Reverb",
                       "LoFi", "Gate", "Boost"})
            l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{juce::String(n) + "On", 1},
                                                             juce::String(n) + " enabled", true));
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"BassDI", 1}, "Bass DI blend", 0.f, 1.f,
                                                          0.f));
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"BassCrossover", 1}, "Bass crossover", 0.f,
                                                          1.f, .35f));
        for (auto n : {"AmpOn", "CabOn", "TrebleBoostOn", "EQOn", "WahOn", "LimiterOn", "OctaveOn"})
            l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{n, 1}, n, true));
        for (auto n :
             {"Input", "TrebleBoost", "EQ", "Wah", "Limiter", "Octave", "LowCut", "HighCut", "Frequency", "Sag"})
            l.add(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{n, 1}, n, 0.f, 1.f,
                juce::String(n) == "Input" || juce::String(n) == "Frequency" ? .5f
                : juce::String(n) == "HighCut"                               ? 1.f
                                                                             : 0.f));
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"Parallel", 1}, "Parallel rig mix", 0.f,
                                                          1.f, 0.f));
        for (int i = 2; i < count; i++)
            if (i != 16)
                for (auto suffix : {detail[i - 2], "Level"})
                {
                    auto name = juce::String(ids[i]) + suffix;
                    l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{name, 1}, name, 0.f, 1.f, .5f));
                }
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"CrownOffsetB",1},"Parallel B delay ms",0.f,5.f,0.f));
        l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"CrownInvertB",1},"Parallel B polarity",false));
        l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"Transpose",1},"Poly transpose",-12,12,0));
        auto param=[&](const char* name,float lo,float hi,float v){l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{name,1},name,lo,hi,v));};
        param("DelayA",0,5,0);param("Match",0,1,0);
        for(auto key:{"SubMatch","LowMatch","MidMatch","HighMatch","AirMatch"})param(key,-9,9,0);
        param("StudioShift",0,1,0);param("Body",-1,1,0);
        param("Suppress",0,1,0);param("FocusHz",60,12000,4200);param("SensitivityDB",-65,0,-25);param("ResponseMs",1,120,12);
        param("GateDetect",0,1,0);param("GateHoldMs",0,200,30);param("GateAttackMs",.1f,30,1);param("GateReleaseMs",5,800,120);param("GateFloor",0,1,0);
        param("MatchLowHz",20,14000,20);param("MatchHighHz",80,20000,20000);
        param("MatchLimit",0,9,9);param("MatchSmooth",0,1,0);param("RawPair",0,1,0);
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"RigRecall",1},"Rig snapshot",
          juce::StringArray{"Idle","Rig 1","Rig 2","Rig 3","Rig 4","Rig 5"},0));
        return l;
    }
    Processor()
        : AudioProcessor(BusesProperties()
                             .withInput("Input", juce::AudioChannelSet::stereo(), true)
                             .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
          state(*this, nullptr, rigBadge, layout())
    {
        for (int i = 0; i < count; i++)
        {
            enabled[i] = state.getRawParameterValue(juce::String(ids[i]) + "On");
            amount[i] = state.getRawParameterValue(ids[i]);
            if (i >= 2 && i != 16)
            {
                shape[i] = state.getRawParameterValue(juce::String(ids[i]) + detail[i - 2]);
                level[i] = state.getRawParameterValue(juce::String(ids[i]) + "Level");
            }
        }
#ifdef KINGK_BASS
        bassPreset(7);
#else
        factory(0);
#endif
    }
    inline static constexpr const char *ids[] = {
        "Amp",    "Cab",     "Gate",  "Boost",  "Drive", "Dist",        "Fuzz", "Comp", "Chorus",  "Flanger",
        "Phaser", "Tremolo", "Delay", "Reverb", "LoFi",  "TrebleBoost", "EQ",   "Wah",  "Limiter", "Octave"};
    inline static constexpr const char *detail[] = {"Release", "Tone", "Tone",      "Tone",  "Tone",   "Release",
                                                    "Rate",    "Rate", "Rate",      "Rate",  "Time",   "Size",
                                                    "Bits",    "Tone", "Bandwidth", "Sweep", "Makeup", "Tone"};
    static constexpr int count = 20;
    std::atomic<float> *shape[count]{}, *level[count]{};
    float toneMem[count][2]{};

    std::atomic<float> *enabled[count]{}, *amount[count]{};
    using Route = std::array<int, count>;
    Route chain{};
    Route snapshot()
    {
        const juce::ScopedLock lock(getCallbackLock());
        return chain;
    }
    void route(juce::String order)
    {
        Route next;
        next.fill(-1);
        int k = 0;
        for (auto token : juce::StringArray::fromTokens(order, ",", ""))
            for (int i = 0; i < count; i++)
                if (token == ids[i] && std::find(next.begin(), next.end(), i) == next.end())
                    next[k++] = i;
        {
            const juce::ScopedLock lock(getCallbackLock());
            chain = next;
        }
        state.state.setProperty("route", order, nullptr);
    }
    void move(int id, int to)
    {
        juce::StringArray list;
        for (int i : snapshot())
            if (i >= 0)
                list.add(ids[i]);
        int old = list.indexOf(ids[id]);
        if (old >= 0)
        {
            list.remove(old);
            if (old < to)
                --to;
        }
        if (to >= 0)
        {
            list.insert(juce::jmin(to, list.size()), ids[id]);
            if (old < 0)
            {
                setParam((juce::String(ids[id]) + "On").toRawUTF8(), 1);
                if (id > 1 && amount[id]->load() == 0)
                    setParam(ids[id], .4f);
            }
        }
        route(list.joinIntoString(","));
    }
    std::atomic<bool> clipped{false};
    std::atomic<int> captureSlot{-1};
    void clearNAM()
    {
        {
            const juce::ScopedLock lock(getCallbackLock());
            captureSlot = -1;
        }
        state.state.removeProperty("namPath", nullptr);
    }

    const juce::String getName() const override
    {
        return JucePlugin_Name;
    }
    bool acceptsMidi() const override
    {
        return !bassRig;
    }
    bool producesMidi() const override
    {
        return false;
    }
    bool isMidiEffect() const override
    {
        return false;
    }
    double getTailLengthSeconds() const override
    {
        return 3.0;
    }
    int getNumPrograms() override
    {
        return 1;
    }
    int getCurrentProgram() override
    {
        return 0;
    }
    void setCurrentProgram(int) override
    {
    }
    const juce::String getProgramName(int) override
    {
        return {};
    }
    void changeProgramName(int, const juce::String &) override
    {
    }
    std::unique_ptr<Processor> parallel;
    juce::AudioBuffer<float> parallelBuffer;
    void setParallel(int slot, juce::String custom = {})
    {
        std::unique_ptr<Processor> candidate;
        if (juce::isPositiveAndBelow(slot, 12))
        {
            candidate = std::make_unique<Processor>();
#ifdef KINGK_BASS
            candidate->bassUnit.modern=bassUnit.modern.load();
#endif
            candidate->factory(slot);
            candidate->route("Amp,Cab");
            candidate->setParam("Output", 1);
            if (juce::File::isAbsolutePath(custom))
                candidate->loadIR(juce::File(custom));
            candidate->prepareToPlay(rate, namBlock);
        }
        {
            const juce::ScopedLock guard(getCallbackLock());
            parallel.swap(candidate);
        }
        state.state.setProperty("second", slot, nullptr);
        state.state.setProperty("secondIR", custom, nullptr);
    }
    void prepareToPlay(double sr, int maxBlock) override
    {
        tone.prepare(sr);writeA=0;for(auto& row:alignA)std::fill_n(row,2048,0.f);
        pitchLatency=val("Transpose")!=0?CrownTone::centre(sr,val("StudioShift")>.5f):0;
        for(auto& row:alignB)std::fill_n(row,2048,0.f);alignWrite=0;
        parallelBuffer.setSize(2, juce::jmax(1, maxBlock));
        if (parallel)
            parallel->prepareToPlay(sr, maxBlock);
        rate = sr;
#ifdef KINGK_BASS
        bassUnit.prepare(sr,juce::jmax(1,maxBlock),getTotalNumOutputChannels());
#endif
        auto chosenIR=state.state.getProperty("irPath").toString();
        if(juce::File::isAbsolutePath(chosenIR)){
            auto sheet=state.state.getProperty("micSheet").toString();
            auto point=state.state.getProperty("micPoint").toString();
            if(juce::File::isAbsolutePath(sheet)&&point.isNotEmpty())
              for(auto& entry:Cabinets::MicPoint::read(juce::File(sheet),sr))
                if(entry.title()==point){chosenIR=entry.wav.getFullPathName();break;}
            loadIR(Cabinets::preferred(juce::File(chosenIR),sr));
            if(point.isNotEmpty())state.state.setProperty("micPoint",point,nullptr);
        }
        loop.prepare(sr);
        namBlock = juce::jmax(1, maxBlock);
        prepareBank();
        oversampling.initProcessing(size_t(maxBlock));
        oversampling.reset();
        updateLatency();
        convolution.prepare({sr, juce::uint32(maxBlock), juce::uint32(getTotalNumOutputChannels())});
        delay.setSize(8, int(sr * 2) + 2);
        delay.clear();
        for (auto &v : cursor)
            v = 0;
        for (auto &v : phase)
            v = 0;
        for (auto &v : mem)
            v = {};
        for (auto &row : toneMem)
            row[0] = row[1] = 0;
        scratch.setSize(2, namBlock);
        rev.reset();
        juce::Reverb::Parameters rp;
        rp.wetLevel = 1;
        rp.dryLevel = 0;
        rev.setParameters(rp);
        rev.setSampleRate(sr);
        for (auto &v : low)
            v = 0;
        for (auto &v : mid)
            v = 0;
        for (auto &v : cab)
            v = 0;
        for (auto &v : env)
            v = 0;
        for (auto &v : dc)
            v = 0;
        for (auto &v : postLow)
            v = 0;
        for (auto &v : postMid)
            v = 0;
        for (auto &v : bassClean)
            v = 0;
    }
    void releaseResources() override
    {
    }
    using StereoModel = std::array<std::unique_ptr<nam::DSP>, 2>;
    std::array<StereoModel, 3> bank;
    std::array<RateBridge, 2> bridge;
    bool historyShared[3]{};
    int stages = 0, active = -1, previous = -1, fade = 0;
    std::atomic<int> stageView{-1};
    double nativeRate = 48000;
    int conversionDelay = 0;
    juce::AudioBuffer<float> lowDelay;
    int lowAt[2]{};
    void prepareBank()
    {
        int capacity = int(std::ceil(namBlock * nativeRate / rate)) + 8;
        for (auto &path : bridge)
            path.prepare(rate, nativeRate, namBlock);
        for (auto &pair : bank)
            for (auto &m : pair)
                if (m)
                    m->Reset(nativeRate, capacity);
        for (int i=0;i<3;++i)
            historyShared[i]=bank[i][0]&&bank[i][1]&&bank[i][0]->SupportsHistoryCopy()
                &&bank[i][1]->SupportsHistoryCopy();
        conversionDelay = nativeRate == rate ? 0 : juce::roundToInt(24 * (1 + rate / nativeRate));
#ifdef KINGK_BASS
        for(auto& line:bassUnit.namLine)line.assign(juce::jmax(1,conversionDelay),0.f);
        bassUnit.namPos[0]=bassUnit.namPos[1]=0;
#endif
        lowDelay.setSize(2, juce::jmax(1, conversionDelay));
        lowDelay.clear();
        lowAt[0] = lowAt[1] = 0;
        active = previous = -1;
        stageView = -1;
        fade = 0;
    }
    juce::String loadNAM(const juce::File &f, juce::StringArray group = {})
    {
        try
        {
            std::array<StereoModel, 3> next;
            if (group.isEmpty())
                group.add(f.getFileName());
            double sr = 0;
            for (int i = 0; i < group.size(); i++)
            {
                auto file = f.getSiblingFile(group[i]);
                if (!file.existsAsFile())
                    return "Missing capture " + group[i];
                for (auto &m : next[i])
                {
                    nam::DspLoadOptions opts;
                    opts.prewarm = false;
                    m = nam::get_dsp(std::filesystem::path(file.getFullPathName().toWideCharPointer()), opts);
                    if (!m || m->NumInputChannels() != 1 || m->NumOutputChannels() != 1)
                        return "Mono amp captures only";
                    if (auto *sized = dynamic_cast<nam::SlimmableModel *>(m.get()))
                        sized->SetSlimmableSize(0.0);
                    auto expected = m->GetExpectedSampleRate();
                    if (expected <= 0)
                        expected = 48000;
                    if (expected < 8000 || expected > 192000 || (sr && sr != expected))
                        return "Inconsistent model rate";
                    sr = expected;
                    m->Reset(sr, int(std::ceil(namBlock * sr / rate)) + 8);
                }
            }
            {
                const juce::ScopedLock lock(getCallbackLock());
                pairGain = 1;
                bank.swap(next);
                nativeRate = sr;
                stages = group.size();
                captureSlot = int(val("amp"));
                prepareBank();
                updateLatency();
            }
            state.state.removeProperty("calibration", nullptr);
            state.state.setProperty("namPath", f.getFullPathName(), nullptr);
            return "NAM: " + f.getFileNameWithoutExtension();
        }
        catch (const std::exception &err)
        {
            return juce::String(err.what());
        }
    }
    static juce::StringArray stagesFor(int a)
    {
        switch (a)
        {
        case 0:
            return {"6505 1992 Rhy Pr-5 B-4 M-4 T-8 Po-3 R-8 P-8.nam", "6505 1992 Ld Pr-2 B-6 M-6 T-6 Po-3 R-6 P-6.nam",
                    "DI 6505 1992 Ld Pr-4 B-6 M-6 T-6 Po-1 R-6 P-8 SRL.nam"};
        case 1:
            return {"Recto Clean - G5 Tube Spongy - DI - 93329.nam", "Recto Vintage - G6 Tube Spongy - DI - 93329.nam",
                    "Recto Modern - G8 Tube Spongy - DI - 93329.nam"};
        case 2:
            return {"5150 Stealth III 50 6L6- Green.nam", "5150 Stealth III 50 6L6- Blue.nam",
                    "5150 Stealth III 50 6L6- Red.nam"};
        case 3:
            return {"BE100-Mids 4(Amp DI).nam", "BE100-Sat on-Mids 4(Amp DI).nam", "HBE100-Mids 4(Amp DI).nam"};
        case 4:
            return {"jcm800-high-g2.0-11.4dBu.nam", "jcm800-high-g5.5-11.4dBu.nam", "jcm800-high-g9.0-11.4dBu.nam"};
        case 5:
            return {"Orange Rockerverb Dirty Ch Pop Rock Les Paul.nam",
                    "Orange Rockerverb Dirty Ch More Gain Pop Rock Les Paul.nam"};
        case 6:
            return {"Diezel CH 2 Crunch 1.nam", "Diezel CH 4 Rhythm 2.nam"};
        case 7:
            return {"[AMP] SLO100-NRM-CLN Journeyvan - DI.nam", "[AMP] SLO100-NRM-CRN Thing of Joy #01 - DI.nam",
                    "[AMP] SLO100-OVD The King - DI.nam"};
        case 8:
            return {"Twin-DI002-V5 T6 M8 B5.nam", "Twin-DI012-V8 T6 M3 B5.nam"};
        case 9:
            return {"JC120_DIR_02_Clean Bright.nam", "JC120_DIR_08_Edge Dynamic.nam", "JC120_DIR_12_Crunch Pushed.nam"};
        case 10:
            return {"SVT CLEAN.nam", "SVT PUSHED.nam", "SVT DIRTY.nam"};
        case 11:
            return {"AC30-6 TB Brl 2 DI.nam", "AC30-6 TB Brl 3 DI.nam", "AC30-6 TB Brl 4 DI.nam"};
        default:
            return {};
        }
    }
    void updateLatency()
    {
        int os = int(std::ceil(oversampling.getLatencyInSamples()));
        setLatencySamples(os + conversionDelay + pitchLatency.load()+cabLatency());
        latency.setSize(2, os + conversionDelay);
        latency.clear();
        latencyIndex = 0;
    }

    bool isBusesLayoutSupported(const BusesLayout &l) const override
    {
        auto o = l.getMainOutputChannelSet();
        return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) &&
               l.getMainInputChannelSet() == o;
    }
    float val(const char *n)
    {
        return state.getRawParameterValue(n)->load();
    }
    std::atomic<float> inputPeak{0},capturedPeak{0};
    std::atomic<int> calibrationLeft{0};
    juce::MemoryBlock snapshots[5];
    std::atomic<int> pendingRig{-1},learning{-1},snapshotCC[5]{{-1},{-1},{-1},{-1},{-1}},revision{0};
    std::atomic<int> lastRecall{0};
    int blendRemaining=0,blendFrames=0;
    float previousOut[2]{},originOut[2]{};

    void storeRig(int index){
        if(!juce::isPositiveAndBelow(index,5))return;
        if(auto xml=state.copyState().createXml()){
            juce::MemoryBlock local;copyXmlToBinary(*xml,local);
            snapshots[index]=std::move(local);
        }
    }
    void recallRig(int index){
        if(!juce::isPositiveAndBelow(index,5)||!snapshots[index].getSize())return;
        auto value=val("RigRecall");

        auto block=snapshots[index];
        restoreRig(block.getData(),int(block.getSize()),true);
        if(value!=val("RigRecall"))setParam("RigRecall",value);
        const juce::ScopedLock lock(getCallbackLock());
        blendFrames=blendRemaining=juce::jmax(1,juce::roundToInt(rate*.004));
        for(int i=0;i<2;++i)originOut[i]=previousOut[i];
        ++revision;
    }
    void rigInput(const juce::MidiBuffer& events){
        int requested=-1;
        int pick=juce::roundToInt(val("RigRecall"));
        if(pick!=lastRecall.exchange(pick)&&pick)requested=pick-1;
        for(auto meta:events){
            if(meta.numBytes!=3)continue;
            auto m=meta.getMessage();
            if(!m.isController()||m.getControllerNumber()>=120||m.getControllerValue()<64)continue;
            int cc=(m.getChannel()-1)*128+m.getControllerNumber();
            int learn=learning.exchange(-1);
            for(int j=0;j<5;++j){
                if(learn>=0){if(j==learn)snapshotCC[j]=cc;else if(snapshotCC[j]==cc)snapshotCC[j]=-1;}
                else if(snapshotCC[j]==cc)requested=j;
            }
        }
        if(requested>=0){pendingRig=requested;triggerAsyncUpdate();}
    }
    float alignB[2][2048]{},alignA[2][2048]{};int writeA=0;
    int alignWrite=0;
    KkgTuner tuner;
    std::atomic<bool> inputClip{false};
    std::atomic<float> peakL{0}, peakR{0};
    float fx(const char *n)
    {
        return state.getRawParameterValue(juce::String(n) + "On")->load() > 0.5f ? val(n) : 0.f;
    }
    void setParam(const char *n, float v)
    {
        auto *p = state.getParameter(n);
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(v));
        p->endChangeGesture();
    }
#ifdef KKG_CHECKS
    inline static juce::File testLibrary;
#endif
    static juce::File privateRoot()
    {
        auto installed = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getChildFile("KingKStudio/" JucePlugin_Name);
        return installed;
    }
    static juce::File content()
    {
#ifdef KKG_CHECKS
        auto local = juce::File::getCurrentWorkingDirectory().getParentDirectory().getChildFile("content");
        if (testLibrary.isDirectory())
            return local;
#endif
        if (privateRoot().getChildFile("cabinets").isDirectory())
            return privateRoot();
        return juce::File::getSpecialLocation(juce::File::globalApplicationsDirectory)
            .getChildFile("KingKStudio/" JucePlugin_Name);
    }
    std::atomic<float> pairGain{1};
    void balance(int rig)
    {
        static const float trims[] = {5.13246f, 2.02800f, 1.43266f, 1.49294f, 1.11965f, 0.46527f, 1.90808f, 0.42184f,
                                      1.83211f, 8.50696f, 5.16338f, 1.90048f, 1.20271f, 5.98152f, 2.13338f, 1.04922f,
                                      2.07753f, 0.88500f, 2.75435f, 1.09893f, 7.11465f, 1.78829f, 5.77438f, 2.76155f,
                                      0.79180f, 4.81277f, 1.37441f, 5.45933f, 1.12590f};
        if (!juce::isPositiveAndBelow(rig, 29))
            return;
        pairGain = trims[rig];
        state.state.setProperty("calibration", rig, nullptr);
    }
    juce::String lastLoad;
    void loadPair(int a)
    {
        static const char *files[] = {"DI 6505 1992 Ld Pr-4 B-6 M-6 T-6 Po-1 R-6 P-8 SRL.nam",
                                      "Recto Modern - G8 Tube Spongy - DI - 93329.nam",
                                      "5150 Stealth III 50 6L6- Red.nam",
                                      "BE100-Mids 4(Amp DI).nam",
                                      "jcm800-high-g5.5-11.4dBu.nam",
                                      "Orange Rockerverb Dirty Ch More Gain Pop Rock Les Paul.nam",
                                      "Diezel CH 4 Rhythm 2.nam",
                                      "[AMP] SLO100-OVD The King - DI.nam",
                                      "Twin-DI002-V5 T6 M8 B5.nam",
                                      "JC120_DIR_02_Clean Bright.nam",
                                      "SVT PUSHED.nam",
                                      "AC30-6 TB Brl 3 DI.nam"};
        const char *ir[] = {"1_Cookie_Monster",     "4_Kaiju_Tamer",   "5_Iceburn_Suicide",  "6_Vertical_Lip_Stabber",
                            "2_Darth_Genocider",    "3_Kitten_Slayer", "7_Manslaughter_Joe", "8_Big_Bubba",
                            "9_Devils_Cunnilingus", "11_Wumbo",        "12_World_Collider",  "15_Impaler_Jim"};
        auto root = content();
        auto library = privateRoot().getChildFile("personal");
#ifdef KKG_CHECKS
        if (testLibrary.isDirectory())
            library = testLibrary;
#endif
        auto file = library.getChildFile(juce::String(a)).getChildFile(files[a]);
        if (file.existsAsFile())
            lastLoad = loadNAM(file, stagesFor(a));
        auto cabFile = root.getChildFile("cabinets/Jesters_Brutal_Pack_1.0/Impulses/48kHz")
                           .getChildFile(juce::String(ir[a]) + ".wav");
        for(auto f:Cabinets::list(rate))if(Cabinets::label(f)==Cabinets::key(ir[a])){cabFile=f;break;}
        if (cabFile.existsAsFile())
            loadIR(cabFile);
        if (captureSlot == a)
            balance(a);
    }
    void factory(int a)
    {
        if (parallel)
            setParallel(-1);
        setParam("Parallel", 0);
        clearNAM();
        irLoaded = false;
        state.state.removeProperty("irPath", nullptr);
        setParam("amp", float(a));
        setParam("BassDI", a == 10 ? .42f : 0);
        setParam("BassCrossover", .35f);
        setParam("Input", .5f);
        setParam("Sag", a == 9 ? 0 : .26f);
        setParam("LowCut", .22f);
        setParam("HighCut", .9f);
        setParam("Frequency", .53f);
        for (int i = 0; i < count; i++)
        {
            setParam((juce::String(ids[i]) + "On").toRawUTF8(), 1);
            if (i > 1)
                setParam(ids[i], 0);
            if (i >= 2 && i != 16)
            {
                setParam((juce::String(ids[i]) + detail[i - 2]).toRawUTF8(), .5f);
                setParam((juce::String(ids[i]) + "Level").toRawUTF8(), .5f);
            }
        }
#ifdef KINGK_BASS
        if(bassUnit.modern){
            selectBox(a==1?1:0);
            setParam("Gain",.4f);setParam("BassDI",.2f);setParam("BassCrossover",.35f);
            setParam("Bass",.52f);setParam("Mid",.5f);setParam("Treble",.5f);
            setParam("Presence",.5f);setParam("Cabinet",1);setParam("LowCut",.015f);
            setParam("EQ",.5f);setParam("Comp",.25f);
            route("Comp,Drive,Amp,Cab,EQ");return;
        }
#endif
        const char *orders[] = {
            "Gate,Drive,Amp,Cab,EQ", "Gate,Drive,Amp,EQ,Cab", "Gate,Drive,EQ,Amp,Cab", "Boost,Amp,Cab,Delay,Reverb",
            "Drive,Amp,Cab,Reverb",  "Fuzz,Amp,Cab,Reverb",   "Gate,Comp,Amp,Cab,EQ",  "Boost,Amp,Cab,Delay,Reverb",
            "Comp,Amp,Cab,Reverb",   "Amp,Cab,Chorus,Reverb", "Comp,Amp,Cab,EQ",       "TrebleBoost,Amp,Cab,Reverb"};
        route(orders[a]);
        setParam("EQ", a == 1 ? .32f : .59f);
        if (a == 11)
            setParam("TrebleBoost", .32f);
        const float gains[] = {.53f, .57f, .50f, .43f, .39f, .46f, .51f, .55f, .22f, .18f, .31f, .39f};
        setParam("Gain", gains[a]);
        setParam("Bass", a == 10 ? .66f : .48f);
        setParam("Mid", a == 1 ? .38f : .60f);
        setParam("Treble", a == 5 ? .43f : .58f);
        setParam("Presence", .48f);
        setParam("Cabinet", 1.f);
        for (auto n : {"Drive", "Dist", "Fuzz", "Comp", "Chorus", "Flanger", "Phaser", "Tremolo", "Delay", "Reverb",
                       "LoFi", "Gate", "Boost"})
        {
            setParam(n, 0);
            setParam((juce::String(n) + "On").toRawUTF8(), 1);
        }
        if (a == 6)
        {
            setParam("Comp", .35f);
            setParam("Gate", .2f);
        }
        if (a <= 2)
        {
            setParam("Gate", .25f);
            setParam("Drive", .18f);
        }
        if (a == 3 || a == 7)
        {
            setParam("Boost", .12f);
            setParam("Delay", .18f);
        }
        if (a == 4)
            setParam("Drive", .13f);
        if (a == 5)
            setParam("Fuzz", .15f);
        if (a == 8 || a == 10)
            setParam("Comp", .3f);
        if (a == 9)
            setParam("Chorus", .32f);
        if (a >= 3 && a != 6 && a != 10)
            setParam("Reverb", .18f);
        if (!bassRig) { loadPair(a); return; }
        // Keep the fundamental clean while pushing only the upper band.
        struct Voice { float gain,di,cross,mid,air,comp,drive; };
        static constexpr Voice bank[]={
          {.17f,.55f,.20f,.49f,.57f,.19f,0}, {.36f,.48f,.26f,.57f,.31f,.28f,0},
          {.41f,.47f,.34f,.62f,.55f,.34f,.07f}, {.72f,.49f,.42f,.64f,.68f,.37f,.23f},
          {.32f,.43f,.21f,.60f,.35f,.23f,.04f}, {.46f,.55f,.44f,.53f,.42f,.2f,0},
          {.28f,.51f,.20f,.34f,.74f,.4f,0}, {.61f,.46f,.38f,.69f,.55f,.26f,.16f},
          {.22f,.52f,.19f,.50f,.49f,.24f,0}, {.24f,.47f,.26f,.44f,.57f,.28f,0},
          {.53f,.39f,.31f,.59f,.46f,.32f,.08f}, {.39f,.42f,.32f,.56f,.66f,.23f,.05f}};
        auto v=bank[a];
        route(a==5?"Comp,Fuzz,Amp,Cab,EQ":a==9?"Comp,Amp,Cab,Chorus,EQ":"Comp,Drive,Amp,Cab,EQ");
        setParam("Gain",v.gain); setParam("BassDI",v.di); setParam("BassCrossover",v.cross);
        setParam("Bass",.51f); setParam("Mid",v.mid); setParam("Treble",v.air);
        setParam("LowCut",.035f); setParam("Comp",v.comp); setParam("Drive",v.drive);
        setParam("EQ",.5f); setParam("Reverb",0);
    }

    std::array<float, 2> mem[16]{};
    int cursor[4]{};
    float phase[4]{};
    juce::AudioBuffer<float> scratch;
    void processBlock(juce::AudioBuffer<float> &b, juce::MidiBuffer &events) override
    {
        if(!bassRig)rigInput(events);
        juce::ScopedNoDenormals guard;
        int n = b.getNumSamples(), ch = b.getNumChannels();
        if (!n || !ch)
            return;
        if (n > namBlock)
        {
            juce::MidiBuffer empty;
            for (int i = 0; i < n; i += namBlock)
            {
                juce::AudioBuffer<float> part(b.getArrayOfWritePointers(), ch, i, juce::jmin(n - i, namBlock));
                processBlock(part, empty);
            }
            return;
        }
        tuner.push(b.getReadPointer(0), n, rate);
        b.applyGain(std::pow(10.f, (val("Input") - .5f) * 2.4f));
        float inLevel = b.getMagnitude(0, n);
        if (inLevel >= 1.f)
            inputClip = true;
        float decay = std::exp(-float(n) * 3.8f / float(rate));
        inputPeak = std::max(inLevel, inputPeak.load() * decay);
        if(calibrationLeft.load()>0){
          capturedPeak=std::max(inLevel,capturedPeak.load());
          calibrationLeft.fetch_sub(n);
        }
        int semis=juce::roundToInt(val("Transpose"));bool studio=val("StudioShift")>.5f;
        int offset=semis?CrownTone::centre(rate,studio):0;
        if(pitchLatency.exchange(offset)!=offset)triggerAsyncUpdate();
        tone.shift(b,rate,semis,studio);
        float mixB = parallel ? val("Parallel") : 0;
        if (mixB > 0)
        {
            for (int c = 0; c < ch; c++)
                parallelBuffer.copyFrom(c, 0, b, c, 0, n);
            juce::AudioBuffer<float> view(parallelBuffer.getArrayOfWritePointers(), ch, n);
            juce::MidiBuffer empty;
            parallel->processBlock(view, empty);
            float delayB=val("RawPair")>=.5f?0.f:juce::jlimit(0.f,2046.f,val("CrownOffsetB")*.001f*float(rate));
            float invB=val("RawPair")<.5f&&val("CrownInvertB")>.5f?-1.f:1.f;
            for(int i=0;i<n;i++){
              int read=(alignWrite-int(delayB))&2047;
              for(int c=0;c<ch;c++){
                auto* line=alignB[c];line[alignWrite]=view.getSample(c,i);
                view.setSample(c,i,invB*(line[read]+(line[(read-1)&2047]-line[read])*(delayB-int(delayB))));
              }
              alignWrite=(alignWrite+1)&2047;
            }
        }
#ifdef KINGK_BASS
        bool cabinetRun=false;
        float di=bassUnit.modern?val("BassDI"):0;
        float splitHz=60+260*val("BassCrossover");
        if(bassUnit.modern)bassUnit.capture(b);
#endif
        bool delayed = false;
        auto preBlocks = neuralBlocks;
        for (int id : chain)
        {
            if (id < 0)
                break;
            if (enabled[id]->load() < .5f)
                continue;
            float v = id < 2 ? 1 : amount[id]->load();
            if (id > 1 && v == 0 && id != 16)
                continue;
            if (id == 0)
            {
#ifdef KINGK_BASS
                if(bassUnit.modern&&captureSlot!=int(val("amp"))){
                    bassUnit.amp(b,int(val("amp"))%3,val("Gain"),splitHz,val("Bass"),val("Mid"),val("Treble"),val("Presence"),val("Sag"));
                    continue;
                }
#endif
                delayed = ampBlock(b);
                continue;
            }
            if (id == 1)
            {
                float wet = val("Cabinet");
#ifdef KINGK_BASS
                if(bassUnit.modern){
                    bassUnit.speaker(b,scratch,di<1?wet:0,irLoaded.load());
                    cabinetRun=true;continue;
                }
#endif
                if (wet <= 0)
                    continue;
                if (irLoaded)
                {
                    for (int off = 0; off < n; off += namBlock)
                    {
                        int size = juce::jmin(namBlock, n - off);
                        for (int c = 0; c < ch; c++)
                            scratch.copyFrom(c, 0, b, c, off, size);
                        auto block =
                            juce::dsp::AudioBlock<float>(scratch).getSubsetChannelBlock(0, ch).getSubBlock(0, size);
                        juce::dsp::ProcessContextReplacing<float> ctx(block);
                        convolution.process(ctx);
                        for (int c = 0; c < ch; c++)
                        {
                            b.applyGain(c, off, size, 1 - wet);
                            b.addFrom(c, off, scratch, c, 0, size, wet);
                        }
                    }
                }
                else
                {
                    const float cut[] = {4700, 3800, 5400, 4450, 5100, 3200, 4250, 4850, 6300, 7700, 3000, 5900};
                    constexpr float bassCut[]={5200,2450,3950,4650,2200,3100,6300,3800,4850,5100,3000,4400};
                    int model=juce::jlimit(0,11,int(val("amp")));
                    float k = 1 - std::exp(-6.283185f * (bassRig?bassCut:cut)[model] / float(rate));
                    constexpr float boxHz[]={92,65,100,115,62,86,108,102,88,90,95,82};
                    float port=1-std::exp(-6.283185f*boxHz[model]/float(rate));
                    for (int c = 0; c < ch; c++)
                        for (int i = 0; i < n; i++)
                        {
                            auto &x = b.getWritePointer(c)[i];
                            cab[c] += k * (x - cab[c]);
                            mem[0][c] += k * (cab[c] - mem[0][c]);
                            float cone=mem[0][c];
                            if(bassRig){
                                mem[14][c]+=port*(cone-mem[14][c]);
                                mem[15][c]+=port*(mem[14][c]-mem[15][c]);
                                cone+=.48f*(mem[14][c]-mem[15][c]);
                            }
                            x += wet * (cone - x);
                        }
                }
                continue;
            }
            float colour = id == 16 ? .5f : shape[id]->load();
            float outputGain = id == 16 ? 1.f : juce::Decibels::decibelsToGain(36.f * (level[id]->load() - .5f));
#ifdef KINGK_BASS
            if(id==7&&bassUnit.modern){bassUnit.compress(b,v,colour,outputGain);continue;}
#endif
            if (id == 13)
            {
                auto rp = rev.getParameters();
                rp.roomSize = colour;
                rp.wetLevel = v * .44f;
                rp.dryLevel = 1;
                rev.setParameters(rp);
                if (ch == 2)
                    rev.processStereo(b.getWritePointer(0), b.getWritePointer(1), n);
                else
                    rev.processMono(b.getWritePointer(0), n);
                b.applyGain(outputGain);
                continue;
            }
            auto coeff = [&](float f) { return 1 - std::exp(-6.283185f * f / float(rate)); };
            float hp = coeff(20 * std::pow(1000.f, val("LowCut"))), lp = coeff(20 * std::pow(1000.f, val("HighCut"))),
                  f = 20 * std::pow(1000.f, val("Frequency"));
            float lower = coeff(.68f * f), upper = coeff(1.47f * f), tilt = coeff(bassRig?185:710),
                  release = std::exp(-1.f / ((.005f + .07f * colour) * float(rate)));
#ifdef KINGK_BASS
            if(bassUnit.modern)tilt=coeff(splitHz);
#endif
            float eqGain = std::pow(10.f, (v - .5f) * 1.8f);
            float toneK = coeff(1250), bits = std::pow(2.f, 2 + 6 * colour);
            float detect=id==2?val("GateDetect"):0;
            auto smoothGate=[this](float ms){return float(-std::expm1(-1000./(rate*ms)));};
            float attackG=detect?smoothGate(val("GateAttackMs")):0,releaseG=detect?smoothGate(val("GateReleaseMs")):0;
            float floorG=detect?val("GateFloor"):0;
            int holdG=detect?int(rate*val("GateHoldMs")*.001):0;
            float freqG=float(-std::expm1(-6.283185*320/rate));
            float speed = (id == 11 ? 4.f : 1.2f) * std::pow(2.f, 4 * colour - 2);
            int slot = id == 8 ? 0 : id == 9 ? 1 : id == 12 ? 2 : 3, len = delay.getNumSamples();
            for (int i = 0; i < n; i++)
            {
                float lfo = 0;
                if ((id >= 8 && id <= 12) || id == 19)
                {
                    lfo = std::sin(phase[slot]);
                    phase[slot] += float(6.2831853 * speed / rate);
                    if (phase[slot] > 6.2831853f)
                        phase[slot] -= 6.2831853f;
                }
                for (int c = 0; c < ch; c++)
                {
                    auto &x = b.getWritePointer(c)[i];
                    switch (id)
                    {
                    case 2:
                        if(detect>0){
                            tone.low[c]+=freqG*(x-tone.low[c]);
                            if(std::abs(x-tone.low[c]*detect)>.04f*v)tone.hold[c]=holdG+1;
                            bool open=tone.hold[c]>0;if(open)--tone.hold[c];
                            tone.gate[c]+=((open?1.f:floorG)-tone.gate[c])*(open?attackG:releaseG);
                            x*=tone.gate[c];break;
                        }
                        env[c] = std::max(std::abs(x), env[c] * release);
                        x *= juce::jmin(1.f, env[c] / (.04f * v));
                        break;
                    case 3:
                        x *= 1 + 5 * v;
                        break;
                    case 4:
                        mem[1][c] += tilt * (x - mem[1][c]);
                        x += v * (std::tanh((x - (bassRig?1.f:.74f) * mem[1][c]) * (3 + 14 * v)) - x + (bassRig?mem[1][c]:0.f));
                        break;
                    case 5:
                        if(bassRig){
                            auto& lowBand=mem[12][c];lowBand+=tilt*(x-lowBand);
                            float high=x-lowBand;
                            x+=v*(juce::jlimit(-.55f,.55f,high*(1+16*v))-high);break;
                        }
                        x += v * (juce::jlimit(-.55f, .55f, x * (1 + 16 * v)) - x);
                        break;
                    case 6:
                        if(bassRig){
                            auto& lowBand=mem[13][c];lowBand+=tilt*(x-lowBand);
                            float high=x-lowBand;
                            x+=v*(std::tanh(high*(4+40*v))-high);break;
                        }
                        x += v * (std::tanh(x * (4 + 40 * v)) - x);
                        break;
                    case 7:
                        mem[2][c] = std::max(std::abs(x), release * mem[2][c]);
                        x *= (1 + v) / (1 + v * 8 * mem[2][c]);
                        break;
                    case 8:
                    case 9:
                    case 12:
                    case 19: {
                        int j = 2 * slot + c;
                        auto tap = [&](int d) { return delay.getSample(j, (cursor[slot] + len - d) % len); };
                        float t = slot == 0   ? .018f + .004f * lfo
                                  : slot == 1 ? .003f + .002f * lfo
                                              : .02f + .6f * colour;
                        float e = tap(int(t * rate));
                        if (id == 19)
                        {
                            int w = int(rate * .04), d = (cursor[slot] / 2) % w;
                            float fade = .5f - .5f * std::cos(6.2831853f * d / w);
                            e = fade * tap(d + 1) + (1 - fade) * tap((d + w / 2) % w + 1);
                        }
                        delay.setSample(j, cursor[slot], x + (id == 12 ? e * v * .45f : 0));
                        x += v * .65f * e;
                        break;
                    }
                    case 10: {
                        float k = .5f + .36f * lfo;
                        float ap = -k * x + phaseMem[c];
                        phaseMem[c] = x + k * ap;
                        x += .5f * v * (ap - x);
                        break;
                    }
                    case 11:
                        x *= 1 - v * .5f * (1 + lfo);
                        break;
                    case 14:
                        loMem[c] += .12f * (x - loMem[c]);
                        x += v * (std::round(loMem[c] * bits) / bits - x);
                        break;
                    case 15:
                        mem[3][c] += tilt * (x - mem[3][c]);
                        x += v * 6 * (x - mem[3][c]);
                        break;
                    case 16:
                        mem[4][c] += hp * (x - mem[4][c]);
                        x -= mem[4][c];
                        mem[5][c] += lp * (x - mem[5][c]);
                        x = mem[5][c];
                        mem[6][c] += lower * (x - mem[6][c]);
                        mem[7][c] += upper * (x - mem[7][c]);
                        x += (eqGain - 1) * (mem[7][c] - mem[6][c]) * 2;
                        break;
                    case 17: {
                        auto &e = mem[8][c];
                        e = std::max(std::abs(x), e * release);
                        float k = juce::jmin(.65f, float((200 + 8000 * colour * std::min(1.f, e * 4)) * 6.28 / rate));
                        mem[9][c] += k * mem[10][c];
                        mem[10][c] += k * (x - mem[9][c] - .38f * mem[10][c]);
                        x += v * (mem[10][c] - x);
                        break;
                    }
                    case 18:
                        x = juce::jlimit(-1.f + .75f * v, 1.f - .75f * v, x * (.5f + colour));
                        break;
                    }
                    if ((id >= 3 && id <= 6) || id == 15 || id == 19)
                    {
                        float &lowTone = toneMem[id][c];
                        lowTone += toneK * (x - lowTone);
                        x += (colour - .5f) * 1.75f * (x - 2 * lowTone);
                    }
                    x *= outputGain;
                }
                if (id == 8 || id == 9 || id == 12 || id == 19)
                    cursor[slot] = (cursor[slot] + 1) % len;
            }
        }
        if (captureSlot == int(val("amp")) && enabled[0]->load() > .5f &&
            std::find(chain.begin(), chain.end(), 0) != chain.end())
        {
            float scale = pairGain.load();
            b.applyGain(scale);
            for (int c = 0; c < ch; c++)
                for (int i = 0; i < n; i++)
                {
                    auto &x = b.getWritePointer(c)[i];
                    if (std::abs(x) > .85f)
                        x = std::copysign(.85f + .14f * std::tanh((std::abs(x) - .85f) / .14f), x);
                }
        }
#ifdef KINGK_BASS
        if(bassUnit.modern){
            if(!cabinetRun)bassUnit.speaker(b,scratch,0,false);
            if(di>0){
                // The native bass heads have zero pipeline delay. External NAM
                // conversion is compensated separately from the cabinet.
                int offsetDI=neuralBlocks!=preBlocks?conversionDelay:0;
                for(int c=0;c<ch;++c){
                    auto* clean=bassUnit.dry.getWritePointer(c);
                    if(offsetDI>0)for(int i=0;i<n;++i){
                        auto& pos=bassUnit.namPos[c];pos%=offsetDI;
                        std::swap(clean[i],bassUnit.namLine[c][pos]);pos=(pos+1)%offsetDI;
                    }
                    b.applyGain(c,0,n,1-di);b.addFrom(c,0,bassUnit.dry,c,0,n,di);
                }
            }
        }
#endif
        int compensation = latency.getNumSamples() - (delayed ? int(std::ceil(oversampling.getLatencyInSamples()))
                                                      : neuralBlocks != preBlocks ? conversionDelay
                                                                                  : 0);
        if (compensation > 0)
        {
            latencyIndex %= compensation;
            for (int i = 0; i < n; i++)
            {
                for (int c = 0; c < ch; c++)
                    std::swap(b.getWritePointer(c)[i], latency.getWritePointer(c)[latencyIndex]);
                latencyIndex = (latencyIndex + 1) % compensation;
            }
        }
        if (mixB > 0)
        {
            float timeA=val("RawPair")>=.5f?0.f:juce::jlimit(0.f,2046.f,val("DelayA")*.001f*float(rate));
            for(int i=0;i<n;i++){
              int read=(writeA-int(timeA))&2047;
              for(int c=0;c<ch;c++){
                auto* line=alignA[c];line[writeA]=b.getSample(c,i);
                b.setSample(c,i,line[read]+(line[(read-1)&2047]-line[read])*(timeA-int(timeA)));
              }
              writeA=(writeA+1)&2047;
            }
            b.applyGain(1 - mixB);
            for (int c = 0; c < ch; c++)
                b.addFrom(c, 0, parallelBuffer, c, 0, n, mixB);
        }
        int beat = 0;
        if (loop.sync)
            if (auto *host = getPlayHead())
                if (auto info = host->getPosition())
                    if (auto bpm = info->getBpm())
                        if (*bpm > 0)
                            beat = int(std::round(rate * 60 / *bpm));
        tone.finish(b,rate,val("Body"),val("Suppress"),val("FocusHz"),juce::Decibels::decibelsToGain(val("SensitivityDB")),val("ResponseMs"));
        float curve[]={val("SubMatch"),val("LowMatch"),val("MidMatch"),val("HighMatch"),val("AirMatch")};
        tone.match(b,rate,val("Match"),curve,val("MatchLowHz"),val("MatchHighHz"),val("MatchLimit"),val("MatchSmooth"));
        loop.run(b, beat);
        b.applyGain(val("Output"));
        for(int c=0;c<juce::jmin(2,ch);++c){
            auto* samples=b.getWritePointer(c);
            for(int i=0;i<juce::jmin(n,blendRemaining);++i){
                float t=(blendRemaining-i)/float(blendFrames);
                samples[i]+=t*t*(3-2*t)*(originOut[c]-samples[i]);
            }
            previousOut[c]=samples[n-1];
        }
        blendRemaining=juce::jmax(0,blendRemaining-n);
        peakL = std::max(b.getMagnitude(0, 0, n), peakL.load() * decay);
        peakR = std::max(b.getMagnitude(ch - 1, 0, n), peakR.load() * decay);
        if (peakL >= 1 || peakR >= 1)
            clipped = true;
    }
    bool ampBlock(juce::AudioBuffer<float> &b)
    {
        const float drives[] = {18, 15, 20, 11, 7, 9, 16, 14, 1.3f, 1.f, 3.f, 4.8f};
        const float bassVoicing[] = {.82f, 1.12f, .76f, .95f, .88f, 1.15f, .93f, .91f, 1.08f, .92f, 1.25f, .71f};
        const float midVoicing[] = {1.12f, .72f, 1.05f, 1.28f, 1.35f, 1.16f, .95f, 1.19f, .78f, .91f, 1.05f, 1.28f};
        const float trebleVoicing[] = {1.12f, .95f, 1.25f, .88f, 1.08f, .72f, .96f, 1.06f, 1.16f, 1.12f, .68f, 1.34f};
        const float asymmetry[] = {.12f, .22f, .08f, .18f, .24f, .30f, .10f, .16f, .04f, 0.f, .14f, .29f};
        const float stageMix[] = {.65f, .78f, .72f, .42f, .32f, .45f, .68f, .56f, .05f, 0.f, .20f, .38f};
        const int a = juce::jlimit(0, 11, int(val("amp")));
        constexpr float bassDrive[]={1,1.8f,2.6f,6,2,3,1.3f,5,1,1.1f,3,2.3f};
        const float drive = bassRig ? 1.f+bassDrive[a]*val("Gain")*val("Gain")*4 : drives[a] * (0.025f + (a < 8 ? 12.f : 2.f) * std::pow(val("Gain"), 1.5f));

        float gain = val("Gain"), blend = val("BassDI"), sag = val("Sag");
#ifdef KINGK_BASS
        if(bassUnit.modern)blend=0;
#endif
        float bass = std::pow(10.f, (val("Bass") - .5f) * 1.6f), middle = std::pow(10.f, (val("Mid") - .5f) * 1.6f),
              treble = std::pow(10.f, (val("Treble") - .5f) * 1.6f);
        auto k = [&](float f) { return 1 - std::exp(-6.2831853f * f / float(rate)); };
        float lo = k(180), mi = k(1400), cross = k(60 + 240 * val("BassCrossover")), presence = val("Presence") * 2 - 1;
#ifdef KINGK_BASS
        if(bassUnit.modern)cross=k(60+260*val("BassCrossover"));
#endif
        bool neural = captureSlot == a && bank[0][0] && bank[0][1];
        if (neural)
        {
            ++neuralBlocks;

            for (int c = 0; c < b.getNumChannels(); c++)
                for (int i = 0; i < b.getNumSamples(); i++)
                {
                    float x = b.getSample(c, i);
                    bassClean[c] += cross * (x - bassClean[c]);
                    scratch.setSample(c, i, bassClean[c]);
                    if (bassRig || a == 10)
                        b.setSample(c, i, x - bassClean[c]);
                }
            int target = stages <= 1   ? 0
                         : stages == 2 ? (gain < .45f ? 0 : 1)
                                       : (gain < .25f   ? 0
                                          : gain < .46f ? 1
                                                        : 2);
            if (active < 0)
                active = target;
            if (active != target && fade == 0)
            {
                previous = active;
                active = target;
                fade = 480;
            }
            stageView = active;
            float driveDB = (gain - .5f) * (stages > 1 ? 23.f : 42.f);
            b.applyGain(juce::Decibels::decibelsToGain(driveDB));
            int frames = bridge[0].convert(b.getReadPointer(0), b.getNumSamples());
            bool stereo=b.getNumChannels()>1;
            if (stereo) {
                int rightFrames=bridge[1].convert(b.getReadPointer(1),b.getNumSamples());
                jassert(frames==rightFrames);
                // A shared history is valid only while every input to this
                // stage has matched. Transfer it before the first divergence.
                bool equal=frames==rightFrames && std::memcmp(bridge[0].in.data(),
                    bridge[1].in.data(),size_t(frames)*sizeof(float))==0;
                auto separate=[&](int index) {
                    if(historyShared[index]&&!equal) {
                        bool copied=bank[index][1]->CopyHistoryFrom(*bank[index][0]);
                        jassert(copied);
                        historyShared[index]=false;
                    }
                };
                separate(active);
                if(fade>0)separate(previous);
            }
                static constexpr float gainMatch[12][3] = {
                    {1.000f, 1.000f, 1.000f}, {12.000f, 2.400f, 1.000f}, {4.000f, 0.990f, 1.000f},
                    {0.970f, 1.000f, 0.720f}, {1.000f, 1.000f, 1.000f},  {1.000f, 1.000f, 1.000f},
                    {1.450f, 1.000f, 1.000f}, {6.000f, 1.850f, 1.000f},  {1.000f, 0.800f, 1.000f},
                    {1.000f, 0.570f, 0.320f}, {1.000f, 1.000f, 0.810f},  {1.650f, 1.000f, 0.700f}};
                auto process = [&](int index, bool prior) {
                    for(int c=0;c<(stereo?2:1);++c) {
                        auto& path=bridge[c];
                        float* y=prior?path.prior.data():path.out.data();
                        if(frames<=0)continue;
                        if(c==1&&historyShared[index]) {
                            auto* source=prior?bridge[0].prior.data():bridge[0].out.data();
                            std::copy_n(source,frames,y);
                        } else {
                            auto* input=path.in.data();
                            auto* ptr=y;
                            bank[index][c]->process(&input,&ptr,frames);
                            if(stages>1)juce::FloatVectorOperations::multiply(y,gainMatch[a][index],frames);
                        }
                    }
                };
                process(active,false);
                if(fade>0)process(previous,true);
            for (int c = 0; c < b.getNumChannels(); ++c) {
                auto* x=b.getWritePointer(c);
                auto& path=bridge[c];
                if (fade > 0) {
                    for (int i = 0; i < std::min(fade, frames); i++)
                        path.out[i] += (path.prior[i] - path.out[i]) * float(fade - i) / 480;
                }
                path.restore(x, b.getNumSamples(), frames);
                if (bassRig || a == 10)
                    for (int i = 0; i < b.getNumSamples(); i++)
                    {
                        auto bassSample = scratch.getSample(c, i);
                        if (conversionDelay)
                        {
                            std::swap(bassSample, lowDelay.getWritePointer(c)[lowAt[c]]);
                            lowAt[c] = (lowAt[c] + 1) % conversionDelay;
                        }
                        x[i] = x[i] * (1 - .6f * blend) + bassSample * (1 + blend * 3);
                    }
            }
            fade = std::max(0, fade - frames);
        }
        else
        {
            juce::dsp::AudioBlock<float> base(b);
            auto up = oversampling.processSamplesUp(base);
            for (size_t c = 0; c < size_t(b.getNumChannels()); ++c)
            {
                auto *p = up.getChannelPointer(c);
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                {
                    float x = p[i];
                    bassClean[c] += .5f * cross * (x - bassClean[c]);
                    if (bassRig || a == 10)
                        x -= bassClean[c];
                    low[c] += .5f * lo * (x - low[c]);
                    mid[c] += .5f * mi * (x - mid[c]);
                    x = low[c] * (bassRig || a == 10 ? .85f : .25f) * bassVoicing[a] + (mid[c] - low[c]) * midVoicing[a] +
                        (x - mid[c]) * trebleVoicing[a];
                    float bias = asymmetry[a], first = std::tanh(x * drive + bias) - std::tanh(bias);
                    float second = std::tanh(first * (1.4f + gain) + bias) - std::tanh(bias);
                    x = first + (second - first) * stageMix[a];
                    if (bassRig || a == 10)
                        x = x * (1 - .6f * blend) + bassClean[c] * (1 + 3 * blend);
                    const float trim[] = {.23f, .36f, .21f, .11f, .16f, .11f, .25f, .10f, 7.2f, 10.f, 1.f, .47f};
                    p[i] = bassRig ? x / (2.6f + .19f * drive) : x * trim[a];
                }
            }
            oversampling.processSamplesDown(base);
        }
        for (int c = 0; c < b.getNumChannels(); c++)
            for (int i = 0; i < b.getNumSamples(); i++)
            {
                auto &x = b.getWritePointer(c)[i];
                dc[c] += .001f * (x - dc[c]);
                x -= dc[c];
                postLow[c] += lo * (x - postLow[c]);
                postMid[c] += mi * (x - postMid[c]);
                mem[11][c] += .003f * (std::abs(x) - mem[11][c]);
                x = (postLow[c] * bass + (postMid[c] - postLow[c]) * middle +
                     (x - postMid[c]) * treble * (1 + .8f * presence)) /
                    (1 + sag * mem[11][c] * 3);
                if (!neural && a >= 8 && a <= 9)
                    x = 1.1f * std::tanh(x / 1.1f);
            }
        return !neural;
    }

    void clearCabinet(){irLoaded=false;state.state.removeProperty("irPath",nullptr);}
    void loadIR(const juce::File &file)
    {
        if (!file.existsAsFile())
            return;
#ifdef KINGK_BASS
        if(bassUnit.modern){
            auto next=bassUnit.custom(file);
            if(!next)return;
            {
                const juce::ScopedLock guard(getCallbackLock());
                bassUnit.engines[4].swap(next);bassUnit.lastBox=-1;irLoaded=true;
            }
            state.state.removeProperty("micPoint",nullptr);
            state.state.setProperty("irPath",file.getFullPathName(),nullptr);return;
        }
#endif
        const juce::ScopedLock lock(getCallbackLock());
        convolution.loadImpulseResponse(file, juce::dsp::Convolution::Stereo::yes, juce::dsp::Convolution::Trim::yes, 0,
                                        juce::dsp::Convolution::Normalise::yes);
        irLoaded.store(true);
        state.state.removeProperty("micPoint",nullptr);
        state.state.setProperty("irPath", file.getFullPathName(), nullptr);
    }
    bool hasEditor() const override
    {
        return true;
    }
    juce::AudioProcessorEditor *createEditor() override;
    void getStateInformation(juce::MemoryBlock &b) override
    {
        if (auto xml = state.copyState().createXml()){
            for(int i=0;i<5;i++){
                xml->setAttribute("crownSlot"+juce::String(i),snapshots[i].toBase64Encoding());
                xml->setAttribute("rigCC"+juce::String(i),snapshotCC[i].load());
            }
            copyXmlToBinary(*xml, b);
        }
    }
    void setStateInformation(const void *d, int n) override {restoreRig(d,n,false);}
    void restoreRig(const void *d,int n,bool recalling)
    {
        if (auto xml = getXmlFromBinary(d, n))
            if (xml->hasTagName(state.state.getType()))
            {
                for(int i=0;i<5;i++){
                    auto ccKey="rigCC"+juce::String(i);
                    if(!recalling)snapshotCC[i]=juce::jlimit(-1,2047,xml->getIntAttribute(ccKey,-1));
                    xml->removeAttribute(ccKey);
                    auto key="crownSlot"+juce::String(i);
                    if(xml->hasAttribute(key)){snapshots[i].reset();snapshots[i].fromBase64Encoding(xml->getStringAttribute(key));xml->removeAttribute(key);}
                }
                auto tree = juce::ValueTree::fromXml(*xml);
                auto oldIR=state.state.getProperty("irPath").toString();
                auto oldNam=state.state.getProperty("namPath").toString();
                auto oldB=state.state.getProperty("secondIR").toString();
                int oldSlot=state.state.getProperty("second",-1);
#ifdef KINGK_BASS
                bool previous=bassUnit.modern;
                bassUnit.modern=int(tree.getProperty("bassRevision",0))>=1;
                bassUnit.metalProduction=bool(tree.getProperty("bassMetalProduction",false));
                bassUnit.cabinet=juce::jlimit(0,3,int(tree.getProperty("bassBox",1)));
                if(previous!=bassUnit.modern){
                    irLoaded=false;oldSlot=-2;
                    setLatencySamples(latency.getNumSamples()+pitchLatency.load()+cabLatency());
                }
#endif
                state.replaceState(tree);
                if(!recalling){lastRecall=juce::roundToInt(val("RigRecall"));pendingRig=-1;learning=-1;}
                int slot = tree.getProperty("second", -1);
                if ((slot >= 0 || parallel)&&(!recalling||slot!=oldSlot||oldB!=tree.getProperty("secondIR").toString()))
                    setParallel(slot, tree.getProperty("secondIR").toString());
                route(tree.getProperty(
                              "route",
                              "Gate,Comp,Drive,Dist,Fuzz,Boost,Amp,Cab,Delay,Chorus,Flanger,Phaser,Tremolo,LoFi,Reverb")
                          .toString());
                int rig = tree.getProperty("calibration", -1);
                auto namFile = tree.getProperty("namPath").toString();
                bool reuse=recalling&&captureSlot>=0&&captureSlot==int(val("amp"))&&oldNam==namFile;
                if(!reuse)captureSlot=-1;
                if (!reuse&&juce::File::isAbsolutePath(namFile))
                {
                    auto group = stagesFor(int(val("amp")));
                    loadNAM(juce::File(namFile), rig >= 0 && group.contains(juce::File(namFile).getFileName())
                                                     ? group
                                                     : juce::StringArray{});
                }
                if (captureSlot >= 0 && rig >= 0 && rig < 29 &&
                    juce::File(namFile).getParentDirectory().getFileName() == juce::String(captureSlot.load()))
                    balance(rig);
                auto path = state.state.getProperty("irPath").toString();
                if(recalling&&irLoaded&&path==oldIR)return;
                irLoaded.store(false);
                if (juce::File::isAbsolutePath(path))
                {
                    auto point=tree.getProperty("micPoint").toString();
                    auto sheet=tree.getProperty("micSheet").toString();
                    if(juce::File::isAbsolutePath(sheet)&&point.isNotEmpty())
                      for(auto& entry:Cabinets::MicPoint::read(juce::File(sheet),rate))
                        if(entry.title()==point){path=entry.wav.getFullPathName();break;}
                    loadIR(juce::File(path));
                    if(point.isNotEmpty())state.state.setProperty("micPoint",point,nullptr);
                }
            }
    }

  private:
    int namBlock = 512;
    juce::dsp::Oversampling<float> oversampling{2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true,
                                                true};
    juce::dsp::Convolution convolution;
    std::atomic<bool> irLoaded{false};
    juce::AudioBuffer<float> delay;
    juce::Reverb rev;
    float phaseMem[2]{}, loMem[2]{};
    double rate = 48000;
    float low[2]{}, mid[2]{}, cab[2]{}, env[2]{}, dc[2]{}, postLow[2]{}, postMid[2]{}, bassClean[2]{};
};

#include "Suite.h"
#include "../../CrownPresets.h"
class StudioKnobs final : public Suite::Style
{
  public:
    void drawRotarySlider(juce::Graphics &g, int x, int y, int w, int h, float pos, float start, float end,
                          juce::Slider &s) override
    {
        float limit = float(s.getProperties().getWithDefault("diameter", 38.f));
        float d = juce::jmin(limit, juce::jmin(float(w), float(h)) - 8.f);
        if (d <= 4)
            return;
        juce::Rectangle<float> r(float(x) + (w - d) / 2, float(y) + (h - d) / 2, d, d);
        auto centre = r.getCentre();
        float radius = d * .5f;
        g.setColour(KksTheme::workspace(juce::Colour(0xff08090b)));
        g.fillEllipse(r.expanded(2).translated(1, 2));
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff92979c), r.getX(), r.getY(), KksTheme::workspace(juce::Colour(0xff22252a)),
                                               r.getRight(), r.getBottom(), false));
        g.fillEllipse(r);
        int design = int(s.getProperties().getWithDefault("design", 0));
        if (design % 3 == 1 || design % 4 == 2)
        {
            g.setColour(KksTheme::workspace(juce::Colour(0xff202124)));
            for (int j = 0; j < 24; j++)
            {
                float ang = j * juce::MathConstants<float>::twoPi / 24;
                g.drawLine(
                    {centre.getPointOnCircumference(radius - 4, ang), centre.getPointOnCircumference(radius, ang)}, 2);
            }
        }
        auto face = r.reduced(4 + design % 4);
        g.setGradientFill(juce::ColourGradient(KksTheme::workspace(juce::Colour(0xff4b5057)), face.getX(), face.getY(),
                                               KksTheme::workspace(juce::Colour(0xff111317)), face.getRight(), face.getBottom(), false));
        g.fillEllipse(face);
        juce::ColourGradient rim(juce::Colour(0xfff4e9d3),r.getX(),r.getY(),KksTheme::workspace(juce::Colour(0xff08090a)),r.getRight(),r.getBottom(),false);
        rim.addColour(.32,juce::Colour(0xff898f95));rim.addColour(.58,KksTheme::workspace(juce::Colour(0xff35363b)));rim.addColour(.87,KksTheme::workspace(juce::Colour(0xff85837d)));
        g.setGradientFill(rim);
        g.drawEllipse(r.reduced(.45f),.9f);
        g.drawEllipse(face.expanded(.6f),1.15f);
        if (design % 4 == 1 || design % 4 == 3)
        {
            auto cap = face.reduced(design % 4 == 1 ? 2 : 4);
            juce::ColourGradient chrome(design % 4 == 1 ? juce::Colour(0xffc7cbd1) : juce::Colour(0xffe7c387),
                                        cap.getX(), cap.getY(), KksTheme::workspace(juce::Colour(0xff575755)), cap.getRight(),
                                        cap.getBottom(), false);
            chrome.addColour(.4, juce::Colour(0xfff3ebdb));
            chrome.addColour(.55, juce::Colour(0xffaba397));
            g.setGradientFill(chrome);
            g.fillEllipse(cap);
        }
        juce::ColourGradient gleam(juce::Colours::white.withAlpha(.24f),centre.x-radius*.34f,centre.y-radius*.62f,
                                  juce::Colours::transparentWhite,centre.x+radius*.32f,centre.y+radius*.25f,true);
        g.setGradientFill(gleam);g.fillEllipse(face.reduced(.8f));
        g.setColour(juce::Colours::white.withAlpha(.17f));
        g.drawEllipse(face.reduced(1), 1.f);

        for (int i = 0; i <= 10; ++i)
        {
            float a = start + (end - start) * i / 10.f;
            auto p = centre.getPointOnCircumference(radius + 4, a);
            auto q = centre.getPointOnCircumference(radius + 5, a);
            g.setColour(KksTheme::workspace(juce::Colour(0xff83878c)));
            g.drawLine({p, q}, 1.f);
        }
        juce::Path arc;
        arc.addCentredArc(centre.x, centre.y, radius + 3, radius + 3, 0, start, start + (end - start) * pos, true);
        g.setColour(s.findColour(juce::Slider::rotarySliderFillColourId));
        g.strokePath(arc, juce::PathStrokeType(2.f));
        float a = start + (end - start) * pos;
        g.setColour(design % 2 ? juce::Colours::black : juce::Colours::whitesmoke);
        g.drawLine({centre.getPointOnCircumference(radius * .48f, a), centre.getPointOnCircumference(radius * .79f, a)},
                   2.5f);
    }
};

// Original procedural studio materials; no photographic pixels used.
static juce::Image makeStudioMaterial(bool grille)
{
    juce::Image tile(juce::Image::RGB, 256, 256, true);
    for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 256; ++x)
        {
            float v;
            if (grille)
            {
                float u = (x % 8) / 8.f, w = (y % 8) / 8.f;
                float warp = std::sin(3.14159265f * u), weft = std::sin(3.14159265f * w);
                bool over = ((x / 8 + y / 8) % 2) == 0;
                v = 12.f + 24.f * (over ? warp : weft) + 10.f * (over ? weft : warp);
                v += 5.f * std::sin(6.2831853f * (over ? y : x) / 4.f);
            }
            else
            {
                float u = 6.2831853f * x / 256.f, w = 6.2831853f * y / 256.f;
                float grain = std::sin(31 * u + 2 * std::sin(19 * w)) * std::cos(29 * w + std::sin(23 * u));
                v = 21.f + 7.f * grain + 3.f * std::sin(61 * u + 53 * w);
            }
            auto l = juce::uint8(juce::jlimit(0.f, 255.f, v));
            tile.setPixelAt(x, y, juce::Colour(l, l, l));
        }
    return tile;
}

class GuitarEditor final : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
    Processor &proc;
    juce::Image ownerGrille = makeStudioMaterial(true), cabinetTolex = makeStudioMaterial(false);
    StudioKnobs studioKnobs;
    juce::TooltipWindow tips{this,650};
    juce::ComboBox themes;
    int appearanceTick=0,appearanceIndex=-1;
    juce::Image materials=juce::ImageCache::getFromMemory(BinaryData::Hardware_png,BinaryData::Hardware_pngSize);
    void material(juce::Graphics& g,int index,juce::Rectangle<float> r,float opacity,float radius=2)const{
        juce::Graphics::ScopedSaveState state(g);
        juce::Path mask;mask.addRoundedRectangle(r,radius);g.reduceClipRegion(mask);
        int h=materials.getHeight()/4;
        auto tile=materials.getClippedImage({0,h*index+6,materials.getWidth(),h-12});
        g.setOpacity(opacity);g.drawImage(tile,r,juce::RectanglePlacement::fillDestination);
    }
    juce::Image makeCabPreview() const
    {
        juce::Image im(juce::Image::RGB, 768, 242, true);
        juce::Graphics g(im);
        g.setTiledImageFill(cabinetTolex,0,0,1.f); g.fillAll();
        auto cloth = im.getBounds().toFloat().reduced(19);
        material(g,3,cloth,1,7);
        g.setColour(juce::Colour(0xff97815a)); g.drawRoundedRectangle(cloth,7,3);
        auto badge = cloth.withSizeKeepingCentre(124,56);
        g.setColour(KksTheme::workspace(juce::Colour(0xff161415))); g.fillRoundedRectangle(badge,5);
        g.setColour(juce::Colour(0xffe5c99e)); g.drawRoundedRectangle(badge,5,2);
        g.setFont(juce::Font(34.f,juce::Font::bold));
        g.drawText(rigBadge,badge.toNearestInt(),juce::Justification::centred);
        for(float x:{210.f,558.f}){
            juce::Graphics::ScopedSaveState hold(g);
            g.addTransform(juce::AffineTransform::rotation(x<300?-.35f:.42f,x,134));
            g.setGradientFill(juce::ColourGradient(juce::Colours::black,x-12,0,juce::Colours::grey,x+10,0,false));
            g.fillRoundedRectangle(x-10,121,20,172,5);
            g.setColour(juce::Colours::silver);g.fillRoundedRectangle(x-14,98,28,32,5);
            g.setTiledImageFill(ownerGrille,0,0,.75f);g.fillRoundedRectangle(x-13,99,26,27,5);
            g.setColour(juce::Colours::silver);g.fillRect(x-11,135.f,22.f,2.f);
        }
        return im;
    }
    juce::Image hdCab = makeCabPreview();
    float pitch = 0; int pitchTick = 0;
    juce::ComboBox amp, equipment, artist;
    juce::ComboBox second, secondCab;
    juce::ComboBox factoryCab;
    juce::Array<juce::File> factoryFiles;
    int rigRevision=0;
    void timerCallback() override
    {
        if(++appearanceTick>=20){appearanceTick=0;
          int t=KksTheme::resolve(Suite::pref(JucePlugin_Name),Suite::read("KingKStudio DAW",0),bassRig?4:0);
          if(t!=appearanceIndex){appearanceIndex=t;studioKnobs.theme(t);sendLookAndFeelChange();repaint();}}
        if(rigRevision!=proc.revision.load()){rigRevision=proc.revision.load();refreshIR();}
        if (++pitchTick % 3 == 0) pitch = proc.tuner.detect();
        second.setSelectedId(int(proc.state.state.getProperty("second", -1)) + 2, juce::dontSendNotification);
        const char *states[] = {"Loop", "Recording", "Playing", "Overdub", "Loop", "Undo", "Loop"};
        loopMenu.setButtonText(states[proc.loop.mode.load()]);
        int a = currentModel();
#ifdef KINGK_BASS
        int preset=int(proc.state.state.getProperty("bassPreset",-1))+2;
        if(artist.getSelectedId()!=preset)artist.setSelectedId(preset,juce::dontSendNotification);
        if(!proc.bassUnit.modern)amp.setText("Legacy / "+juce::String(a+1),juce::dontSendNotification);
        if(shownIR!=proc.state.state.getProperty("irPath").toString())refreshIR();
        int selectedCab=proc.val("CabOn")<.5f?1:proc.hasCabIR()?factoryCab.getSelectedId():
                        proc.bassUnit.modern?900001+proc.bassUnit.cabinet.load():900005;
        if(proc.hasCabIR()&&selectedCab==1&&proc.val("CabOn")>.5f)refreshIR();
        else if(factoryCab.getSelectedId()!=selectedCab)factoryCab.setSelectedId(selectedCab,juce::dontSendNotification);
        if(proc.bassUnit.modern)
#endif
        if (amp.getSelectedItemIndex() != a || displayedModel != a)
        {
            amp.setSelectedItemIndex(a, juce::dontSendNotification);
            resized();
            repaint();
        }
        auto path = proc.state.state.getProperty("namPath").toString();
        auto files = Processor::stagesFor(a);
        int index = proc.stageView.load();
        auto label = juce::File::isAbsolutePath(path) ? juce::File(path).getFileNameWithoutExtension() : juce::String{};
        if (files.size() > 1 && proc.stages > 1 && juce::isPositiveAndBelow(index, files.size()))
            label = files[index].dropLastCharacters(4);
        namButton.setButtonText(proc.captureSlot == a ? "NAM  /  " + label : "Load NAM   /   algorithmic amp");
        repaint(getWidth() - 110, 92, 108, getHeight() - 215);
        repaint(18, getHeight() - 168, 150, 26);
        repaint(20, line(), getWidth() - 40, 90);
    }
    juce::TextButton savePreset{"Save As"}, loadPreset{"Load preset"};
    std::unique_ptr<juce::FileChooser> presetChooser;
    int displayedModel = -1;
    int currentModel() const {
        int index=juce::jlimit(0,11,int(proc.val("amp")));
#ifdef KINGK_BASS
        if(proc.bassUnit.modern)return index%3;
#endif
        return index;
    }
    int insertion = -1;
    int selected = 0, drag = -1, first = 0, library = 0;
    static constexpr int fxIds[] = {6, 5, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 23, 24, 25, 26, 27};
    juce::TextButton loopMenu{"Loop"};
    juce::TextButton reset{"Reset"}, undo{"Revert"};
    juce::MemoryBlock before;
    void checkpoint()
    {
        before.reset();
        proc.getStateInformation(before);
    }
    void choose(int a)
    {
        checkpoint();
#ifdef KINGK_BASS
        if(!proc.bassUnit.modern||proc.val("BassDI")>=1)proc.bassPreset(a==0?1:a==1?6:2);
        proc.clearNAM();proc.setParam("amp",float(a%3));proc.setParam("AmpOn",1);
        proc.state.state.removeProperty("bassPreset",nullptr);
        refreshIR();
#else
        proc.factory(a);
#endif
        amp.setSelectedItemIndex(currentModel(), juce::dontSendNotification);
        artist.setSelectedId(1, juce::dontSendNotification);
        selected = 0;
        first = 0;
         
        resized();
        repaint();
    }

    juce::TextButton prevAmp{"<"}, nextAmp{">"};
    juce::TextButton namButton{"Load NAM"};
    std::unique_ptr<juce::FileChooser> namChooser;
    juce::TextButton irButton{"Cabinet Library"};
#ifdef KINGK_BASS
    juce::String shownIR;
#endif
    void refreshIR(){
        using namespace juce;
        auto old=secondCab.getSelectedId()-2;
        File oldB=isPositiveAndBelow(old,factoryFiles.size())?factoryFiles[old]:File();
        factoryFiles=Cabinets::list(proc.getSampleRate()>0?proc.getSampleRate():48000);
        factoryCab.clear(dontSendNotification);secondCab.clear(dontSendNotification);
        factoryCab.addItem(bassRig?"Direct / bypass":"Paired cabinet",1);secondCab.addItem("B   /   Paired IR",1);
#ifdef KINGK_BASS
        for(int j=0;j<4;++j)factoryCab.addItem(BassRig::boxes[j],900001+j);
        if(!proc.bassUnit.modern)factoryCab.addItem("Legacy cabinet",900005);
#endif
        int a=1,b=1;
        for(int j=0;j<factoryFiles.size();++j){
            auto f=factoryFiles[j];auto name=Cabinets::label(f);
            factoryCab.addItem(name,j+2);secondCab.addItem(name,j+2);
            if(proc.state.state.getProperty("irPath").toString()==f.getFullPathName())a=j+2;
            if(f==oldB)b=j+2;
        }
        auto external=proc.state.state.getProperty("irPath").toString();
        if(a==1&&File::isAbsolutePath(external)){
          File wav(external);
          factoryCab.addItem((wav.existsAsFile()?String("Linked / "):String("Missing / "))+wav.getFileNameWithoutExtension(),999999);
          a=999999;
        }
#ifdef KINGK_BASS
        shownIR=external;
        if(a==1)a=proc.bassUnit.modern?900001+proc.bassUnit.cabinet.load():900005;
        if(proc.val("CabOn")<.5f)a=1;
#endif
        factoryCab.setSelectedId(a,dontSendNotification);secondCab.setSelectedId(b,dontSendNotification);
    }
    bool isInterestedInFileDrag(const juce::StringArray& fs)override{
      for(auto path:fs)if(juce::File(path).isDirectory()||juce::File(path).hasFileExtension("wav;zip;rar"))return true;
      return false;
    }
    void filesDropped(const juce::StringArray& fs,int,int)override{
        Cabinets::Import imp;for(auto path:fs)imp.add(juce::File(path));
        if(imp.count){
            proc.loadIR(Cabinets::preferred(imp.first,proc.getSampleRate()));
            if(bassRig)proc.setParam("CabOn",1);
        }
        refreshIR();
        if(imp.skipped||!imp.count)juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon,"Cabinet Library",
        juce::String(imp.count)+" WAV files accepted. Use mono or stereo WAV impulses up to 10 seconds. Extract RAR archives first, then drop the folder.");
    }
    void libraryMenu(juce::String filter={}){
        using namespace juce;refreshIR();PopupMenu m,remove;
        m.addItem(1,"Import WAV files or ZIP...");m.addItem(2,"Import folder...");m.addItem(3,"Search...");m.addItem(4,"Refresh");m.addItem(5,"Get More Cabinet IRs");
        PopupMenu shift;
        for(int i=-12;i<=12;i++)shift.addItem(60+i+12,i==0?String("Bypass"):String(i)+" st",true,proc.val("Transpose")==i);
        shift.addItem(86,"Studio window / 24 ms",true,proc.val("StudioShift")>.5f);
        m.addSubMenu("Poly transpose",shift);
        m.addItem(87,"Resonance and gate settings...");
        PopupMenu alignment,snapshots;
        alignment.addItem(88,"Auto-align custom WAV cabinets");
        alignment.addItem(94,"Compare original / no time or phase correction",true,proc.val("RawPair")>=.5f);
        alignment.addItem(89,"Reset time and polarity");
        m.addItem(90,"Match reference WAV...");
        m.addItem(91,"Edit tone match...");
        m.addItem(92,"Bypass tone match");
        m.addItem(93,"Acoustic-style contour");
        alignment.addItem(6,"Invert B polarity",true,proc.val("CrownInvertB")>.5f);
        for(int j=0;j<=20;j++)alignment.addItem(10+j,String(j*.25,2)+" ms",true,std::abs(proc.val("CrownOffsetB")-j*.25)<.01);
        m.addSubMenu("Parallel rig B / alignment",alignment);
        for(int j=0;j<5;j++){
          snapshots.addItem(40+j,"Store "+String(j+1));
          int cc=proc.snapshotCC[j].load();
          if(!bassRig)snapshots.addItem(31+j,"Learn "+String(j+1)+(cc<0?String():" / ch "+String(cc/128+1)+" CC "+String(cc%128)),true,proc.learning==j);
          snapshots.addItem(50+j,"Recall "+String(j+1),proc.snapshots[j].getSize()>0);
        }
        if(!bassRig){snapshots.addItem(36,"Cancel MIDI learn");snapshots.addItem(37,"Clear snapshot MIDI mappings");}
        m.addSubMenu("Rig snapshots / project",snapshots);
        m.addItem(97,"Measured mic positions...");
        m.addItem(95,proc.calibrationLeft>0?"Measuring input...":"Measure playing for 6 seconds",proc.calibrationLeft<=0);
        if(proc.calibrationLeft<=0&&proc.capturedPeak>.001f){
          float db=Decibels::gainToDecibels(proc.capturedPeak.load());
          m.addSectionHeader(String(db>=0?"CLIP  ":"Peak  ")+String(db,1)+" dBFS    /    aim -18 to -9");
          m.addItem(96,"Apply "+String(jlimit(-48.f*proc.val("Input"),48.f*(1-proc.val("Input")),-12.f-db),1)+" dB input correction");
        }
        m.addItem(7,"Set input peak to -12 dBFS",proc.inputPeak.load()>.001f);
        m.addSectionHeader("Audition through current rig");
        auto files=factoryFiles;
        for(int j=0;j<files.size();++j){auto label=Cabinets::label(files[j]);if(label.containsIgnoreCase(filter)){m.addItem(100+j,label);remove.addItem(100000+j,label);}}
        m.addSubMenu("Remove from library (keep project files)",remove);
        auto safe=Component::SafePointer<GuitarEditor>(this);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(&irButton),[safe,files](int n){
          if(!safe||!n)return;
          auto& engine=safe->proc;
          if(n>=60&&n<=84){engine.setParam("Transpose",float(n-72));return;}
          if(n==86){engine.setParam("StudioShift",engine.val("StudioShift")>.5f?0:1);return;}
          if(n==87){
            auto* w=new AlertWindow("Crown tone","Gate detection at zero keeps the original gate. Enable the Gate pedal to hear it.",MessageBoxIconType::NoIcon);
            StringArray ids{"Body","Suppress","FocusHz","SensitivityDB","ResponseMs","GateDetect","GateHoldMs","GateAttackMs","GateReleaseMs","GateFloor"};
            for(auto id:ids)w->addTextEditor(id,String(engine.val(id.toRawUTF8()),2),id);
            w->addButton("Apply",1,KeyPress(KeyPress::returnKey));w->addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
            w->enterModalState(true,ModalCallbackFunction::create([safe,w,ids](int ok){
              if(safe&&ok)for(auto id:ids){auto text=w->getTextEditorContents(id);if(text.isNotEmpty())safe->proc.setParam(id.toRawUTF8(),text.getFloatValue());}
            }),true);return;
          }
          if(n==94){engine.setParam("RawPair",engine.val("RawPair")<.5f?1.f:0.f);return;}
          if(n==88||n==89){
            float ms=0;bool flip=false;
            auto a=engine.state.state.getProperty("irPath").toString(),b=engine.state.state.getProperty("secondIR").toString();
            if(n==88&&(!File::isAbsolutePath(a)||!File::isAbsolutePath(b)||!CrownTone::align(File(a),File(b),ms,flip))){
              AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"Cabinet alignment","Choose two custom WAV cabinets with matching rates and a clear impulse in the first 20 ms.");return;}
            engine.setParam("RawPair",0);engine.setParam("DelayA",jmax(0.f,-ms));engine.setParam("CrownOffsetB",jmax(0.f,ms));engine.setParam("CrownInvertB",flip?1.f:0.f);return;
          }
          if(n==90){
            safe->irChooser=std::make_unique<FileChooser>("Choose reference after playing your rig",File{},"*.wav");
            safe->irChooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[safe](const FileChooser& f){
              if(!safe||!f.getResult().existsAsFile())return;
              float gains[5];if(safe->proc.tone.reference(f.getResult(),gains))safe->matchDialog(gains);
              else AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"Tone match","Play your guitar first and select a non-silent WAV reference.");
            });return;
          }
          if(n==91){safe->matchDialog(nullptr);return;}
          if(n==92){engine.setParam("Match",0);return;}
          if(n==93){float gains[]={-3,2,-2,3,4};safe->matchDialog(gains);return;}
          if(n==6){engine.setParam("CrownInvertB",engine.val("CrownInvertB")>.5f?0.f:1.f);return;}
          if(n==95){engine.capturedPeak=0;engine.calibrationLeft=roundToInt(engine.getSampleRate()*6);return;}
          if(n==7||n==96){auto level=n==7?engine.inputPeak.load():engine.capturedPeak.exchange(0);if(level>.001f)engine.setParam("Input",jlimit(0.f,1.f,engine.val("Input")+(-12.f-Decibels::gainToDecibels(level))/48.f));return;}
          if(n>=10&&n<=30){engine.setParam("DelayA",0);engine.setParam("CrownOffsetB",(n-10)*.25f);return;}
          if(n==97){safe->measuredMics();return;}
          if(n>=31&&n<36){engine.learning=n-31;return;}
          if(n==36||n==37){engine.learning=-1;if(n==37)for(auto& cc:engine.snapshotCC)cc=-1;return;}
          if(n>=40&&n<45){engine.storeRig(n-40);return;}
          if(n>=50&&n<55){engine.recallRig(n-50);return;}
          if(n>=100000){for(auto f:Cabinets::home().findChildFiles(File::findFiles,false,"*.wav"))if(Cabinets::label(f)==Cabinets::label(files[n-100000]))Cabinets::hidden(f).create();safe->refreshIR();return;}
          if(n>=100){safe->proc.loadIR(files[n-100]);if(bassRig)safe->proc.setParam("CabOn",1);safe->refreshIR();return;}
          if(n==5){URL("https://github.com/kingkcheifre/KingKStudio-Suite/blob/main/Expand.md#cabinet-irs").launchInDefaultBrowser();return;}
          if(n==4)return;
          if(n==3){auto* w=new AlertWindow("Find cabinet","Enter part of the name",MessageBoxIconType::NoIcon);w->addTextEditor("q","");w->addButton("Find",1,KeyPress(KeyPress::returnKey));w->addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
             w->enterModalState(true,ModalCallbackFunction::create([safe,w](int ok){if(ok&&safe)safe->libraryMenu(w->getTextEditorContents("q"));}),true);return;}
          safe->irChooser=std::make_unique<FileChooser>("Cabinet Library",File{},n==1?"*.wav;*.zip":"*");
          safe->irChooser->launchAsync(FileBrowserComponent::openMode|(n==1?(FileBrowserComponent::canSelectFiles|FileBrowserComponent::canSelectMultipleItems):FileBrowserComponent::canSelectDirectories),
          [safe](const FileChooser& f){StringArray paths;for(auto file:f.getResults())paths.add(file.getFullPathName());if(safe&&paths.size())safe->filesDropped(paths,0,0);});
        });
    }
    void measuredMics(){
        using namespace juce;
        auto path=proc.state.state.getProperty("micSheet").toString();
        auto points=Cabinets::MicPoint::read(File::isAbsolutePath(path)?File(path):File(),proc.getSampleRate());
        PopupMenu m;
        m.addItem(1,"Open measured IR map (.kkmic)...");
        m.addItem(2,"Map format...");
        if(points.isEmpty()&&path.isNotEmpty())m.addSectionHeader("No valid positions / check map and files");
        int i=3;
        for(auto& p:points)m.addItem(i++,p.title(),true,p.wav.getFullPathName()==proc.state.state.getProperty("irPath").toString());
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(&irButton),[safe=Component::SafePointer<GuitarEditor>(this),points](int n){
            if(!safe||!n)return;
            if(n==2){AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"Measured microphones",
              "One measurement per line in a .kkmic text file. Cabinet | mic | position | distance in cm | angle in degrees | relative WAV path. Repeat for rate variants. Only use measurements supplied by the recording source. No interpolation.");return;}
            if(n==1){
                safe->irChooser=std::make_unique<FileChooser>("Measured cabinet map",File{},"*.kkmic");
                safe->irChooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[safe](const FileChooser& f){
                    if(!safe||!f.getResult().existsAsFile())return;
                    safe->proc.state.state.removeProperty("micPoint",nullptr);
                    safe->proc.state.state.setProperty("micSheet",f.getResult().getFullPathName(),nullptr);
                    safe->measuredMics();
                });return;
            }
            if(isPositiveAndBelow(n-3,points.size())){auto& point=points.getReference(n-3);safe->proc.loadIR(point.wav);safe->proc.state.state.setProperty("micPoint",point.title(),nullptr);safe->refreshIR();}
        });
    }
    void matchDialog(const float* proposed){
        using namespace juce;
        StringArray keys{"SubMatch","LowMatch","MidMatch","HighMatch","AirMatch","Match"};
        auto* w=new AlertWindow("Reference contour","Five bands at 80, 320, 1280, 5120 and 14000 Hz. Preview keeps this editor open.",MessageBoxIconType::NoIcon);
        keys.addArray({"MatchLowHz","MatchHighHz","MatchLimit","MatchSmooth"});
        Array<float> before;for(auto k:keys)before.add(proc.val(k.toRawUTF8()));
        struct Grid:Component{
          Label labels[10];TextEditor fields[10];
          Grid(){
            const char* titles[]={"80 Hz dB","320 Hz dB","1280 Hz dB","5120 Hz dB","14 kHz dB","Strength 0–1","Min Hz","Max Hz","Limit dB","Smooth 0–1"};
            setSize(412,174);
            for(int i=0;i<10;i++){
              int x=i/5*208,y=i%5*34;
              addAndMakeVisible(labels[i]);addAndMakeVisible(fields[i]);
              labels[i].setText(titles[i],dontSendNotification);labels[i].setBounds(x,y,112,27);
              fields[i].setBounds(x+114,y,86,27);fields[i].setInputRestrictions(9,"0123456789.-");
            }
          }
        };
        auto grid=std::make_shared<Grid>();w->addCustomComponent(grid.get());
        auto update=[safe=Component::SafePointer<GuitarEditor>(this),keys,grid,before](int mode){
          if(!safe)return;
          float defaults[]={0,0,0,0,0,0,20,20000,9,0};
          for(int j=0;j<keys.size();++j){
            auto key=keys[j].toRawUTF8();auto* param=safe->proc.state.getParameter(key);
            auto value=mode==0?before[j]:mode==2?defaults[j]:grid->fields[j].getText().getFloatValue();
            if(std::isfinite(value))safe->proc.setParam(key,param->getNormalisableRange().snapToLegalValue(value));
          }
        };
        for(int i=0;i<10;++i)grid->fields[i].setText(String(proposed&&i<6?(i<5?proposed[i]:.65f):before[i],2));
        auto preview=std::make_shared<TextButton>("Preview");
        preview->setSize(220,26);preview->onClick=[update]{update(1);};w->addCustomComponent(preview.get());
        w->addButton("Apply",1);w->addButton("Reset",2);w->addButton("Cancel",0);
        w->enterModalState(true,ModalCallbackFunction::create([update,preview](int ok){update(ok);}),true);
    }
    std::unique_ptr<juce::FileChooser> irChooser;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ampLink;
    std::array<juce::Slider, 67> knobs;
    std::array<juce::Label, 67> labels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 67> links;
    const char *names[67] = {"Gain",
                             "Bass",
                             "Mid",
                             "Treble",
                             "Presence",
                             "Boost",
                             "Gate",
                             "Cabinet",
                             "Output",
                             "Drive",
                             "Dist",
                             "Fuzz",
                             "Comp",
                             "Chorus",
                             "Flanger",
                             "Phaser",
                             "Tremolo",
                             "Delay",
                             "Reverb",
                             "LoFi",
                             "BassDI",
                             "BassCrossover",
                             "Input",
                             "TrebleBoost",
                             "EQ",
                             "Wah",
                             "Limiter",
                             "Octave",
                             "LowCut",
                             "HighCut",
                             "Frequency",
                             "Sag",
                             "Parallel",
                             "GateRelease",
                             "GateLevel",
                             "BoostTone",
                             "BoostLevel",
                             "DriveTone",
                             "DriveLevel",
                             "DistTone",
                             "DistLevel",
                             "FuzzTone",
                             "FuzzLevel",
                             "CompRelease",
                             "CompLevel",
                             "ChorusRate",
                             "ChorusLevel",
                             "FlangerRate",
                             "FlangerLevel",
                             "PhaserRate",
                             "PhaserLevel",
                             "TremoloRate",
                             "TremoloLevel",
                             "DelayTime",
                             "DelayLevel",
                             "ReverbSize",
                             "ReverbLevel",
                             "LoFiBits",
                             "LoFiLevel",
                             "TrebleBoostTone",
                             "TrebleBoostLevel",
                             "WahSweep",
                             "WahLevel",
                             "LimiterMakeup",
                             "LimiterLevel",
                             "OctaveTone",
                             "OctaveLevel"};

  public:
    friend int runChecks();
    Suite::PresetBank bankMenu;
    GuitarEditor(Processor &p) : proc(p)
    {
        bankMenu.attach(p,*this,JucePlugin_Name,{699,16,118,34},[this]{refreshIR();resized();repaint();});
        int original=bassRig?4:0;
        int themeIndex=KksTheme::resolve(Suite::pref(JucePlugin_Name),Suite::read("KingKStudio DAW",0),original);
        studioKnobs.theme(themeIndex);
        setLookAndFeel(&studioKnobs);
        addAndMakeVisible(themes);
        KksTheme::bind(themes,Suite::pref(JucePlugin_Name),original,[this]{
          studioKnobs.theme(KksTheme::resolve(Suite::pref(JucePlugin_Name),Suite::read("KingKStudio DAW",0),bassRig?4:0));
          sendLookAndFeelChange();repaint();
        });
        artist.setTooltip("Select an artist-inspired rig");amp.setTooltip("Amplifier model");
        namButton.setTooltip("Choose a hardware capture");
        startTimerHz(20);
        auto *choice = dynamic_cast<juce::AudioParameterChoice *>(p.state.getParameter("amp"));
#ifdef KINGK_BASS
        for(auto name:BassRig::amps)amp.addItem(name,amp.getNumItems()+1);
        artist.setTooltip("Bass factory presets");
#else
        amp.addItemList(choice->choices, 1);
#endif
        addAndMakeVisible(amp);

        amp.setSelectedItemIndex(int(proc.val("amp")), juce::dontSendNotification);
        for (int i = 0; i < 67; ++i)
        {
            auto &s = knobs[i];
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 17);
            s.setTooltip("Drag to adjust. Double-click to reset.");
            s.setColour(juce::Slider::rotarySliderOutlineColourId, KksTheme::workspace(juce::Colour(0xff41454a)));
            s.setColour(juce::Slider::thumbColourId, juce::Colours::whitesmoke);
            addAndMakeVisible(s);
            labels[i].setText(
                i < 33 ? names[i]
                       : ((i - 33) % 2 ? "Level" : Processor::detail[(i - 33) / 2 + ((i - 33) / 2 >= 14 ? 1 : 0)]),
                juce::dontSendNotification);
            labels[i].setJustificationType(juce::Justification::centred);
            addAndMakeVisible(labels[i]);
            links[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, names[i], s);
            s.setDoubleClickReturnValue(true, p.val(names[i]));
            s.setVelocityModeParameters(.25, 1, 0, true, juce::ModifierKeys::shiftModifier);
            s.setTextBoxIsEditable(false);
            s.textFromValueFunction = [i](double x) -> juce::String {
                if (i >= 33)
                {
                    int j = (i - 33) / 2;
                    if (j >= 14)
                        ++j;
                    if ((i - 33) % 2)
                        return juce::String(36 * (x - .5), 1) + " dB";
                    if (j == 0 || j == 5)
                        return juce::String(int(5 + 70 * x)) + " ms";
                    if (j >= 6 && j <= 9)
                        return juce::String((j == 9 ? 4 : 1.2) * std::pow(2., 4 * x - 2), 2) + " Hz";
                    if (j == 10)
                        return juce::String(int(20 + 600 * x)) + " ms";
                    if (j == 12)
                        return juce::String(2 + 6 * x, 1) + " bit";
                    return juce::String(x * 10, 1);
                }
                if (i == 8)
                    return juce::Decibels::toString(juce::Decibels::gainToDecibels(x, -96.), 1);
                if (i == 22)
                    return juce::String((x - .5) * 48, 1) + " dB";
                if (i == 21)
                    return juce::String(int(60 + 240 * x)) + " Hz";
                if (i >= 28 && i <= 30)
                {
                    double hz = 20 * std::pow(1000., x);
                    return hz >= 1000 ? juce::String(hz * .001, 1) + " kHz" : juce::String(int(hz)) + " Hz";
                }
                if (i > 0 && i < 4)
                    return juce::String((x - .5) * 32, 1) + " dB";
                if (i == 24)
                    return juce::String((x - .5) * 36, 1) + " dB";
                if (i == 0 || i == 4 || i == 31)
                    return juce::String(10 * x, 1);
                return juce::String(juce::roundToInt(x * 100)) + "%";
            };
            s.updateText();
        }
        addAndMakeVisible(namButton);
        auto useCapture = [this](const juce::File& file) {
            auto result = proc.loadNAM(file);
            if (!result.startsWith("NAM:")) {
                juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "NAM import", result);
                return;
            }
            auto kind = juce::JSON::parse(file).getProperty("metadata", juce::var()).getProperty("gear_type", juce::var()).toString();
            if (kind == "amp_cab" || kind == "pedal_amp_cab") proc.setParam("CabOn", 0);
            else if (kind == "amp" || kind == "pedal_amp") proc.setParam("CabOn", 1);
        };
        auto browseCapture = [this,useCapture] {
            namChooser = std::make_unique<juce::FileChooser>("Load mono amp capture", juce::File{}, "*.nam");
            namChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                    [useCapture](const juce::FileChooser &f) {
                if (f.getResult().existsAsFile()) useCapture(f.getResult());
            });
        };
        namButton.onClick = [this,browseCapture,useCapture] {
            auto files = Cabinets::home().getParentDirectory().getParentDirectory()
                .getChildFile("Content/Captures").findChildFiles(juce::File::findFiles,false,"*.nam");
            if (files.isEmpty()) { browseCapture(); return; }
            files.sort();
            juce::PopupMenu menu;
            menu.addItem(1,"Browse for NAM...");
            menu.addSectionHeader("Expand Your Studio");
            for (int i=0;i<files.size();++i) menu.addItem(i+2,files[i].getFileNameWithoutExtension());
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&namButton),
                [safe=juce::Component::SafePointer<GuitarEditor>(this),files,browseCapture,useCapture](int n){
                    if(!safe || !n) return;
                    if(n==1) browseCapture(); else useCapture(files[n-2]);
                });
        };
        addAndMakeVisible(factoryCab);
        factoryCab.addItem("Paired cabinet", 1);
        factoryFiles=Cabinets::list(proc.getSampleRate());
        for (int i = 0; i < factoryFiles.size(); ++i)
            factoryCab.addItem(factoryFiles[i].getFileNameWithoutExtension() + " / " +
                                   factoryFiles[i].getParentDirectory().getFileName(),
                               i + 2);
        factoryCab.setSelectedId(1, juce::dontSendNotification);
        factoryCab.onChange = [this] {
#ifdef KINGK_BASS
            int box= factoryCab.getSelectedId();
            if(box==1){proc.setParam("CabOn",0);return;}
            if(box>=900001&&box<=900004){
                if(!proc.bassUnit.modern){
                    checkpoint();
                    proc.activateBassEngine();
                }
                proc.selectBox(box-900001);
                proc.setParam("Cabinet",1);proc.setParam("CabOn",1);refreshIR();return;
            }
            proc.setParam("CabOn",1);
#endif
            int i = factoryCab.getSelectedId() - 2;
            if(i==-1){proc.clearCabinet();return;}
            if (juce::isPositiveAndBelow(i, factoryFiles.size()))
            {
                proc.loadIR(factoryFiles[i]);
                irButton.setTooltip(factoryFiles[i].getFileName());
            }
        };
        addAndMakeVisible(second);
        addAndMakeVisible(secondCab);
        second.addItem("B   /   Off", 1);
#ifdef KINGK_BASS
        for(auto name:BassRig::amps)second.addItem(name,second.getNumItems()+1);
#else
        second.addItemList(choice->choices, 2);
#endif
        secondCab.addItem("B   /   Paired IR", 1);
        for (int i = 0; i < factoryFiles.size(); i++)
            secondCab.addItem(factoryFiles[i].getFileNameWithoutExtension(), i + 2);
        secondCab.setSelectedId(1, juce::dontSendNotification);
        second.onChange = [this] {
            int a = second.getSelectedId() - 2;
            proc.setParallel(a);
            proc.setParam("Parallel", a >= 0 ? .35f : 0);
            secondCab.setSelectedId(1, juce::dontSendNotification);
        };
        secondCab.onChange = [this] {
            int i = secondCab.getSelectedId() - 2;
            int slot = second.getSelectedId() - 2;
            if (slot >= 0)
                proc.setParallel(slot, i < 0 ? juce::String{} : factoryFiles[i].getFullPathName());
        };
        addAndMakeVisible(irButton);
        refreshIR();
        irButton.onClick=[this]{libraryMenu();};
        amp.onChange = [this] {
            if (amp.getSelectedItemIndex() >= 0)
                choose(amp.getSelectedItemIndex());
        };
        addAndMakeVisible(loopMenu);
        loopMenu.onClick = [this] {
            juce::PopupMenu menu;
            auto &lp = proc.loop;
            for (auto name : {"Record new", "Play", "Overdub one pass", "Stop", "Undo last pass", "Clear"})
                menu.addItem(menu.getNumItems() + 1, name);
            menu.addItem(7, "Reverse", true, lp.reverse);
            menu.addItem(8, "Half speed", true, lp.half);
            menu.addItem(9, "Trim recording to beats", true, lp.sync);
            menu.addItem(10, "Export stopped loop as WAV", lp.mode == LiveLoop::stop);
            auto safe = juce::Component::SafePointer<GuitarEditor>(this);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&loopMenu), [safe](int action) {
                if (!safe || !action)
                    return;
                auto &l = safe->proc.loop;
                if (action <= 6)
                    l.command = action;
                if (action == 7)
                    l.reverse = !l.reverse;
                if (action == 8)
                    l.half = !l.half;
                if (action == 9)
                    l.sync = !l.sync;
                if (action == 10)
                {
                    safe->presetChooser =
                        std::make_unique<juce::FileChooser>("Export loop to a new WAV", juce::File{}, "*.wav");
                    safe->presetChooser->launchAsync(
                        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                        [safe](const juce::FileChooser &chooser) {
                            if (!safe || chooser.getResult() == juce::File{})
                                return;
                            auto file = chooser.getResult().withFileExtension(".wav").getNonexistentSibling();
                            auto &p = safe->proc;
                            juce::AudioBuffer<float> copy;
                            double sr;
                            {
                                const juce::ScopedLock guard(p.getCallbackLock());
                                if (p.loop.mode != LiveLoop::stop || !p.loop.length)
                                    return;
                                sr = p.getSampleRate();
                                copy.setSize(p.getTotalNumInputChannels(), p.loop.length);
                                for (int c = 0; c < copy.getNumChannels(); c++)
                                    copy.copyFrom(c, 0, p.loop.track, c, 0, p.loop.length);
                            }
                            auto out = file.createOutputStream();
                            if (!out)
                                return;
                            juce::WavAudioFormat wav;
                            std::unique_ptr<juce::AudioFormatWriter> writer(
                                wav.createWriterFor(out.get(), sr, unsigned(copy.getNumChannels()), 24, {}, 0));
                            if (writer)
                            {
                                out.release();
                                writer->writeFromAudioSampleBuffer(copy, 0, copy.getNumSamples());
                            }
                        });
                }
            });
        };
        addAndMakeVisible(reset);
        reset.onClick = [this] {
#ifdef KINGK_BASS
            checkpoint();proc.bassPreset(7);selected=first=0;refreshIR();resized();repaint();
#else
            choose(int(proc.val("amp")));
#endif
        };
        addAndMakeVisible(undo);
        undo.onClick = [this] {
            if (before.getSize())
            {
                float out = proc.val("Output");
                proc.setStateInformation(before.getData(), int(before.getSize()));
                proc.setParam("Output", out);
                before.reset();
            }
        };
        knobs[8].setSliderStyle(juce::Slider::LinearVertical);
        knobs[8].setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        
        labels[8].setText("OUT", juce::dontSendNotification);
        labels[21].setText("Split", juce::dontSendNotification);
        labels[20].setText("DI mix", juce::dontSendNotification);
        labels[22].setText("INPUT TRIM", juce::dontSendNotification);

        addAndMakeVisible(artist);
#ifdef KINGK_BASS
        artist.addItem("Bass presets",1);
        for(auto& voice:BassRig::sounds)artist.addItem(voice.name,artist.getNumItems()+1);
        artist.setSelectedId(int(proc.state.state.getProperty("bassPreset",-1))+2,juce::dontSendNotification);
        artist.onChange=[this]{
            int id=artist.getSelectedId()-2;if(!juce::isPositiveAndBelow(id,8))return;
            checkpoint();proc.bassPreset(id);refreshIR();selected=first=0;resized();repaint();
        };
        knobs[21].textFromValueFunction=[](double v){return juce::String(juce::roundToInt(60+260*v))+" Hz";};
        knobs[21].valueFromTextFunction=[](juce::String s){return (s.getDoubleValue()-60)/260;};
        knobs[21].updateText();
        knobs[20].textFromValueFunction=[](double v){return juce::String(juce::roundToInt(100*v))+"%";};
        knobs[20].valueFromTextFunction=[](juce::String s){return s.getDoubleValue()/100;};
        knobs[20].updateText();
#else
        artist.addItem("Artist-inspired rigs", 1);
        artist.setSelectedId(1, juce::dontSendNotification);
        const char *artists[] = {
            "Knocked Free",       "Memphis May Burn", "Linkin Yard", "The Crown",        "The Beetlez",
            "AC/Thunder",         "Metallik",         "Kornfield",   "Slipnot Nine",     "Woe Is We",
            "Crown Conqueror",    "Dealey Square",    "Spiritcase",  "The Ghost Within", "Motionless in Black",
            "I Prevail Over All", "JawLocked"};
        for (int j = 0; j < 17; ++j)
            artist.addItem(artists[j], j + 2);
        artist.onChange = [this] {
            int j = artist.getSelectedId() - 2;
            if (j < 0 || j >= 17)
                return;
            const int models[] = {2, 0, 1, 11, 11, 4, 1, 1, 0, 2, 0, 6, 2, 0, 6, 0, 2};
            const float gains[] = {.48f, .54f, .58f, .42f, .18f, .32f, .52f, .49f, .58f,
                                   .51f, .59f, .55f, .45f, .49f, .56f, .51f, .47f};
            const float mids[] = {.67f, .56f, .42f, .73f, .61f, .72f, .25f, .36f, .48f,
                                  .53f, .58f, .45f, .62f, .65f, .46f, .60f, .70f};
            int a = models[j];
            choose(a);
            artist.setSelectedId(j + 2, juce::dontSendNotification);
            amp.setSelectedItemIndex(a, juce::dontSendNotification);
            proc.setParam("Gain", gains[j]);
            proc.setParam("Mid", mids[j]);
            proc.setParam("Bass", j == 7 ? .63f : .44f);
            proc.setParam("Treble", j == 3 ? .78f : .56f);
            const char *rigs[] = {"Gate,Fuzz,Drive,Amp,Cab,EQ",
                                  "Gate,Drive,Amp,EQ,Cab,Delay",
                                  "Comp,Gate,Amp,Cab,EQ",
                                  "TrebleBoost,Amp,Cab,Delay,Reverb",
                                  "Comp,Amp,Cab,Reverb",
                                  "Drive,Amp,Cab,Reverb",
                                  "Gate,Drive,Amp,EQ,Cab",
                                  "Comp,Drive,Amp,Cab,EQ",
                                  "Gate,Boost,Amp,Cab,EQ",
                                  "Gate,Drive,Amp,Cab,Delay",
                                  "Gate,Dist,Amp,Cab,EQ",
                                  "Gate,Comp,Amp,Cab,EQ",
                                  "Gate,Drive,Amp,Cab,Chorus,Reverb",
                                  "Gate,Drive,Amp,Cab,EQ",
                                  "Gate,Comp,Amp,Cab,Delay,Reverb",
                                  "Comp,Drive,Amp,Cab,EQ",
                                  "Gate,Fuzz,Amp,Cab,EQ"};
            proc.route(rigs[j]);
            if (proc.captureSlot == a)
                proc.balance(j + 12);
            proc.setParam("Comp", j == 4 ? .48f : .24f);
            proc.setParam("Delay", j == 14 ? .31f : .14f);
            proc.setParam("Boost", .21f);
            proc.setParam("EQ", j == 6 ? .18f : j == 7 ? .29f : .62f);
            proc.setParam("Dist", .22f);
            proc.setParam("Fuzz", .19f);
            proc.setParam("Chorus", .21f);
            proc.setParam("Reverb", j == 12 ? .35f : .16f);
            proc.setParam("LowCut", bassRig ? .04f : j == 7 ? .12f : .25f);
            if (j == 3)
            {
                proc.setParam("TrebleBoost", .68f);
                proc.setParam("Delay", .12f);
            }
            if (j == 12)
            {
                proc.setParam("Gate", .35f);
                proc.setParam("Drive", .23f);
            }
            if (j == 0)
                proc.setParam("Fuzz", .08f);
        };

#endif
        addAndMakeVisible(savePreset);
        addAndMakeVisible(loadPreset);
        savePreset.onClick = [this] {
            presetChooser = std::make_unique<juce::FileChooser>(
                "Save user rig", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.kkg");
            auto safe = juce::Component::SafePointer<GuitarEditor>(this);
            presetChooser->launchAsync(
                juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                    juce::FileBrowserComponent::warnAboutOverwriting,
                [safe](const juce::FileChooser &f) {
                    if (safe != nullptr && f.getResult() != juce::File{})
                    {
                        juce::MemoryBlock data;
                        safe->proc.getStateInformation(data);
                        f.getResult().withFileExtension("kkg").replaceWithData(data.getData(), data.getSize());
                    }
                });
        };
        loadPreset.onClick = [this] {
            presetChooser = std::make_unique<juce::FileChooser>(
                "Load user rig", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.kkg");
            auto safe = juce::Component::SafePointer<GuitarEditor>(this);
            presetChooser->launchAsync(juce::FileBrowserComponent::openMode |
                                           juce::FileBrowserComponent::canSelectFiles,
                                       [safe](const juce::FileChooser &f) {
                                           if (safe != nullptr)
                                           {
                                               juce::MemoryBlock data;
                                               if (f.getResult().loadFileAsData(data))
                                               {
                                                   float out = safe->proc.val("Output");
                                                   safe->proc.setStateInformation(data.getData(), int(data.getSize()));
                                                   safe->proc.setParam("Output", out);
                                               }
                                           }
                                       });
        };
        addAndMakeVisible(prevAmp);
        addAndMakeVisible(nextAmp);
        prevAmp.onClick = [this] { choose((int(proc.val("amp")) + (bassRig?2:11)) % (bassRig?3:12)); };
        nextAmp.onClick = [this] { choose((int(proc.val("amp")) + 1) % (bassRig?3:12)); };
        setOpaque(true);
        setSize(1200, 760);
    }
    ~GuitarEditor() override
    {
        stopTimer();
        setLookAndFeel(nullptr);
    }
    static void pedalWordmark(juce::Graphics& g, int j, juce::Rectangle<int> r, bool compact)
    {
        constexpr int fonts[]={12,13,14,0,15,19,16,9,17,6,18,8,12,5,2,4,1,20};
        const char* shortNames[] = {"GATE","BOOST","DRIVE","DIST","FUZZ","COMP","CHORUS","FLANGE","PHASE","TREMOLO","DELAY","REVERB","LO-FI","TREBLE","EQ","WAH","LIMIT","OCTAVE"};
        const char* longNames[] = {"Night Gate","Lift",bassRig?"Split Drive":"Green Drive",bassRig?"Bass Grind":"RUPTURE",bassRig?"Sub Fuzz":"Filthy Habit","Pressure","Undertow","JETSTREAM","Vertigo","PULSE","Echo Line","Afterlife","Broken Signal","Crown Lift","Sculptor","Voodoo Sweep","CEILING","Subterra"};
        hardware::lettering(g, !compact && j==11 ? 18 : compact && (j==2||j==11||j==17)?2:fonts[j],
            compact?shortNames[j]:longNames[j],r.toFloat().reduced(compact?1.f:6.f,compact?2.f:4.f),j==4||j==10||j==12||j==13,compact);

    }
    static void pedalMotif(juce::Graphics& g, int j, juce::Rectangle<float> r)
    {
        juce::Graphics::ScopedSaveState save(g); g.reduceClipRegion(r.toNearestInt());
        float w=r.getWidth(),h=r.getHeight(),cx=r.getCentreX(),cy=r.getCentreY();
        g.setColour(juce::Colour(0x59ffebc0));
        for(int i=-3;i<=3;i++){
            float x=cx+i*w*.14f,y=cy+i*h*.13f;
            juce::Path p;
            switch(j){
            case 0: case 3: case 13:
                p.startNewSubPath(r.getX(),y);p.lineTo(cx+(j==3?i*w*.05f:0),y+h*(j==13?-.22f:.22f));p.lineTo(r.getRight(),y);break;
            case 1: case 2: case 7:
                g.drawLine(x,r.getBottom(),x+w*(j==7?-.65f:.55f),r.getY(),w*(j==2&&i==0?.08f:.014f));break;
            case 4: case 8: case 17:{
                auto orbit=r.withSizeKeepingCentre(w*(.85f+i*.14f),h*(j==8?.34f:.7f));
                p.addEllipse(orbit);p.applyTransform(juce::AffineTransform::rotation(i*(j==4?.55f:.18f),cx,cy));break;}
            case 5: case 14: case 16:
                g.drawLine(x,cy-h*.23f,x,cy+h*.23f,1);
                g.fillRect(x-w*.035f,cy+h*.16f*std::sin(float(i+j)),w*.07f,h*.024f);break;
            case 6: case 9: case 11:
                p.startNewSubPath(r.getX(),y);
                for(int k=1;k<=70;k++)p.lineTo(r.getX()+w*k/70.f,y+h*.08f*std::sin(k*(j==9?.47f:.11f)+i*(j==11?.8f:.22f)));break;
            case 10:
                for(float side:{-.24f,.24f}){float a=i*.8976f;
                    float d=w*.071f;g.fillEllipse(cx+w*side+std::cos(a)*w*.127f-d/2,cy+std::sin(a)*w*.127f-d/2,d,d);
                    if(!i)g.drawEllipse(cx+w*side-w*.19f,cy-w*.19f,w*.38f,w*.38f,2);}
                break;
            case 12: case 15:
                p.startNewSubPath(r.getX(),y);p.cubicTo(x,y-h*.3f,cx,y+h*.3f,r.getRight(),y);break;
            }
            g.strokePath(p,juce::PathStrokeType(w*.007f));
        }

    }
    void paint(juce::Graphics &g) override
    {
        g.fillAll(KksTheme::workspace(juce::Colour(0xff0b0d10)));
        g.setTiledImageFill(cabinetTolex, 0, 0, .25f);
        g.fillRect(getLocalBounds());
        auto r = getLocalBounds().toFloat().reduced(14);
        g.setGradientFill(
            juce::ColourGradient(KksTheme::workspace(juce::Colour(0xff272b31)), 0, 0, KksTheme::workspace(juce::Colour(0xff111318)), 0, getHeight(), false));
        g.fillRoundedRectangle(r, 12);
        g.setColour(KksTheme::workspace(juce::Colour(0xff111214)));
        g.fillRoundedRectangle(18.f, 104.f, 150.f, float(getHeight()-240), 6);
        g.fillRoundedRectangle(float(getWidth()-105), 104.f, 87.f, float(getHeight()-240), 6);
        g.setGradientFill(juce::ColourGradient(KksTheme::workspace(juce::Colour(0xff79818a)),0,14,KksTheme::workspace(juce::Colour(0xff343741)),0,getHeight(),false));
        g.drawRoundedRectangle(r,12,1.15f);
        g.setOpacity(1.f);g.setColour(KksTheme::workspace(Suite::base));g.fillRect(15,12,getWidth()-30,49);studioKnobs.brand(g,bassRig?"BASS":"GUITAR",bassRig?"Bass Processor":"Guitar & Bass Processor");
        g.setColour(studioKnobs.accent);g.fillRect(16,61,getWidth()-32,2);g.setFont(studioKnobs.font(15));
        for (int ch = 0; ch < 2; ++ch)
        {
            auto m = juce::Rectangle<float>(float(getWidth() - 100 + ch * 8), 160, 6, float(getHeight() - 300));
            g.setColour(KksTheme::workspace(juce::Colour(0xff101010)));
            g.fillRect(m);
            float peak = ch ? proc.peakR.load() : proc.peakL.load();
            float v = juce::jlimit(0.f, 1.f, (juce::Decibels::gainToDecibels(peak, -60.f) + 60.f) / 60.f);
            g.setGradientFill(juce::ColourGradient(studioKnobs.accent, 0, m.getY(), juce::Colour(0xff6bc9af), 0,
                                                   m.getBottom(), false));
            g.fillRect(m.withTop(m.getBottom() - m.getHeight() * v));
        }
        g.setFont(11.f);
        for (int db : {0, -6, -12, -24, -36, -48, -60})
        {
            int y = 160 + (-db) * (getHeight() - 300) / 60;
            g.setColour(juce::Colours::lightgrey);
            g.drawText(juce::String(db), getWidth() - 83, y - 7, 24, 14, juce::Justification::centredRight);
        }
        int iy = getHeight() - 159;
        g.setColour(KksTheme::workspace(juce::Colour(0xff101218)));
        g.fillRoundedRectangle(24.f, float(iy), 138, 12, 3);
        float frac = juce::jlimit(0.f, 1.f, 1 + juce::Decibels::gainToDecibels(proc.inputPeak.load(), -60.f) / 60);
        g.setGradientFill(
            juce::ColourGradient(juce::Colour(0xff6bc9af), 24, iy, studioKnobs.accent, 154, iy, false));
        g.fillRect(25.f, float(iy + 1), 125 * frac, 10.f);
        g.setColour(proc.inputClip ? juce::Colours::red : KksTheme::workspace(juce::Colour(0xff493832)));
        g.fillEllipse(151.f, float(iy + 2), 8, 8);
        const juce::uint32 finishes[] = {0xff35383d, 0xff4b4140, 0xff282b30, 0xff544733, 0xff66563a, 0xffa65b27,
                                         0xff293d48, 0xff594b40, 0xff77716a, 0xff303c43, 0xff3e4650};
        drawRoute(g);
        int model = currentModel();
        if (selected == 0)
        {
            auto head = ampPanel().toFloat();
            auto stack = area().toFloat();
            auto cabinet = juce::Rectangle<float>(head.getX()+5, head.getBottom()-4, head.getWidth()-10, juce::jmax(20.f, stack.getBottom()-head.getBottom()+4));
            g.setColour(KksTheme::workspace(juce::Colour(0xff171515))); g.fillRoundedRectangle(cabinet, 8);
            g.setTiledImageFill(cabinetTolex, 0, 0, .65f); g.fillRoundedRectangle(cabinet,8);
            auto cloth = cabinet.reduced(10);
            g.setColour(KksTheme::workspace(juce::Colour(0xff514332))); g.fillRoundedRectangle(cloth,3);
            material(g,3,cloth,.98f,3);
            g.setColour(juce::Colour(0xffa18a66)); g.drawRoundedRectangle(cloth,3,1.5f);
            g.setColour(KksTheme::workspace(juce::Colour(0xff151515))); auto badge=cloth.withSizeKeepingCentre(74,22); g.fillRoundedRectangle(badge,3);
            g.setColour(juce::Colour(0xffd9bb87)); g.setFont(juce::Font("Bahnschrift",15.f,juce::Font::bold)); g.drawText(rigBadge,badge.toNearestInt(),juce::Justification::centred);
            g.setOpacity(1.f); 

            const juce::uint32 bodies[] = {0xff282a2c, 0xff242526, 0xff242424, 0xff252525, 0xff242424, 0xffcf6b27,
                                           0xff282d33, 0xff514337, 0xff272727, 0xff30363b, 0xff252b33, 0xff392720};
            const juce::uint32 faces[] = {0xffb4b4ae, 0xff92999e, 0xffe3dfce, 0xffc0a16b, 0xffc5a15b, 0xfff0e5cb,
                                          0xff657d8c, 0xffdfd4bd, 0xffaeb5b9, 0xff343e47, 0xff536d87, 0xffbb8445};
            const juce::uint32 grilles[] = {0xff161719, 0xff53585c, 0xff343434, 0xff151515, 0xff38342c, 0xffaa956e,
                                            0xff161c22, 0xff282420, 0xff777b7e, 0xff55595b, 0xff24262a, 0xff542f20};
            bool combo = model == 8 || model == 9 || model == 11;
            float meshOffset = combo ? 38.f : 0.f;
            auto X = [&](float x) { return head.getX() + x * head.getWidth() / 340.f; };
            auto Y = [&](float y) { return head.getY() + y * head.getHeight() / 105.f; };
            auto R = [&](float x, float y, float w, float h) {
                return juce::Rectangle<float>(X(x), Y(y), w * head.getWidth() / 340.f, h * head.getHeight() / 105.f);
            };
            g.setColour(KksTheme::workspace(juce::Colour(0xff171717)));
            g.fillRoundedRectangle(R(14, 89, 25, 9), 2);
            g.fillRoundedRectangle(R(301, 89, 25, 9), 2);
            g.setColour(KksTheme::workspace(juce::Colour(0xff292929)));
            g.fillRoundedRectangle(R(139, 2, 62, 9), 4);
            auto body = R(5, 8, 330, 85);
            auto bodyColour = juce::Colour(bodies[model]);
            g.setColour(juce::Colours::black.withAlpha(.38f));
            g.fillRoundedRectangle(body.translated(3, 5), 7);
            g.setGradientFill(juce::ColourGradient(bodyColour.brighter(.22f), body.getX(), body.getY(),
                                                   bodyColour.darker(.32f), body.getX(), body.getBottom(), false));
            g.fillRoundedRectangle(body, 7);
            material(g,2,body,.49f,7);
            auto handle=R(139,2,62,9);
            g.setGradientFill(juce::ColourGradient(juce::Colours::grey,0,handle.getY(),juce::Colours::black,0,handle.getBottom(),false));
            g.fillRoundedRectangle(handle,4);
            g.setColour(juce::Colours::silver);
            for(float x:{140.f,194.f})g.fillRoundedRectangle(R(x,4,6,5),2);
            g.setColour(juce::Colours::black.withAlpha(.7f));
            g.drawRoundedRectangle(body.reduced(1), 6, 2);
            g.setColour(juce::Colours::white.withAlpha(.18f));
            g.drawRoundedRectangle(R(9, 12, 322, 77), 5, 1);
            g.setColour(juce::Colour(grilles[model]));
            g.fillRoundedRectangle(R(17, 15 + meshOffset, 306, 34), 2);
            g.setTiledImageFill(ownerGrille, 0, 0, .65f);
            g.fillRoundedRectangle(R(17, 15 + meshOffset, 306, 34), 2);
            auto mesh = R(17, 15 + meshOffset, 306, 34);
            material(g,0,mesh,model==5||model==2?.36f:.82f);
            {
                juce::Graphics::ScopedSaveState clip(g);
                g.reduceClipRegion(mesh.toNearestInt());
                auto metal = juce::Colour(faces[model]);
                g.setColour(metal.withAlpha(.38f));
                auto l = X(17), r = X(323), t = Y(15 + meshOffset), b = Y(49 + meshOffset);
                switch (model)
                {
                case 0:
                    for (float x = l; x < r; x += 9)
                        g.fillRect(x, t, 2.f, b - t);
                    break;
                case 1:
                    for (float x = l - 12; x < r; x += 18)
                        for (float y = t; y < b; y += 12)
                        {
                            g.drawLine(x, y, x + 7, y + 6, 2);
                            g.drawLine(x + 9, y + 6, x + 16, y, 2);
                        }
                    break;
                case 2:
                    for (int j = 0; j < 3; j++)
                        g.fillRoundedRectangle(R(20, 19 + meshOffset + 8 * j, 300, 3), 2);
                    break;
                case 3:
                    for (float x = l - 50; x < r; x += 17)
                        g.drawLine(x, b, x + 52, t, 1.4f);
                    break;
                case 4:
                    for (float y = t; y < b; y += 6)
                        g.drawLine(l, y, r, y);
                    break;
                case 5:
                    for (float x = l; x < r; x += 15)
                        for (float y = t; y < b; y += 15)
                            g.drawRect(x, y, 11.f, 11.f, 2.f);
                    break;
                case 6:
                    for (float x = l; x < r; x += 12)
                        for (float y = t; y < b; y += 10)
                            g.fillEllipse(x, y, 5, 5);
                    break;
                case 7:
                    for (float x = l; x < r; x += 24)
                        g.fillRoundedRectangle(x, t + 8, 12, b - t - 16, 6);
                    break;
                case 8:
                    for (float x = l - 44; x < r; x += 6)
                    {
                        g.drawLine(x, t, x + 44, b);
                        g.drawLine(x, b, x + 44, t);
                    }
                    break;
                case 9:
                    for (int j = 0; j < 6; j++)
                    {
                        auto box = R(20 + 50 * j, 18 + meshOffset, 47, 25);
                        g.drawRoundedRectangle(box, 2, 2);
                    }
                    break;
                case 10:
                    for (float x = l; x < r; x += 8)
                        for (float y = t; y < b; y += 9)
                            g.fillRect(x, y, 5.f, 3.f);
                    break;
                case 11:
                    for (float x = l - 125; x < r; x += 36)
                    {
                        g.drawLine(x, t, x + 110, b, 1.5f);
                        g.drawLine(x, b, x + 110, t, 1.5f);
                    }
                    break;
                }
                g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(.65f), l, t,
                                                       juce::Colours::transparentBlack, l, t + 12, false));
                g.fillRect(mesh);
            }
            g.setOpacity(1.f);
            auto top = head.withHeight(head.getHeight()*.49f);
            
            hardware::ampMark(g,top,model,bassRig?amp.getText():amp.getItemText(model));

            juce::Graphics::ScopedSaveState faceState(g);
            
            auto face = R(17, 51, 306, 36);
            auto fc = juce::Colour(faces[model]).darker(.65f);
            g.setGradientFill(juce::ColourGradient(fc.brighter(.22f), face.getX(), face.getY(), fc.darker(.18f),
                                                   face.getX(), face.getBottom(), false));
            g.fillRoundedRectangle(face, 2);
            material(g,1,face,.41f);
            g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(.33f), 0, face.getY(),
                                                   juce::Colours::transparentBlack, 0, face.getY() + 7, false));
            g.fillRect(face.withHeight(7));
            g.setColour(juce::Colours::white.withAlpha(.10f));
            for (int line = 2; line < face.getHeight(); line += 3)
                g.drawHorizontalLine(int(face.getY() + line), face.getX(), face.getRight());

            g.setColour(juce::Colours::black.withAlpha(.5f));
            g.drawRoundedRectangle(face.expanded(1), 3, 2);
            for (float x : {X(20), X(320)})
                for (float y : {Y(54), Y(84)})
                {
                    g.setColour(juce::Colours::silver);
                    g.fillEllipse(x - 3, y - 3, 6, 6);
                    g.setColour(juce::Colours::darkgrey);
                    g.drawLine(x - 2, y + 1, x + 2, y - 1, 1);
                }
            g.setColour(juce::Colours::white.withAlpha(.25f));
            g.drawHorizontalLine(juce::roundToInt(face.getY() + 1), face.getX() + 3, face.getRight() - 3);
            g.setColour(proc.enabled[0]->load() > .5f ? juce::Colour(0xffeaa45a) : KksTheme::workspace(juce::Colour(0xff302d2a)));
            g.fillEllipse(R(309, 66, 3, 3));
            g.setColour(juce::Colours::white.withAlpha(.6f));
            g.fillEllipse(R(309.5f, 66, 1, 1));
            auto socket = R(27, 65, 7, 6);
            g.setColour(juce::Colours::black);
            g.fillEllipse(socket.expanded(2));
            g.setColour(juce::Colours::silver);
            g.drawEllipse(socket, 2);
            g.setFont(10.f);
            g.setColour(fc.contrasting());
            g.drawText("IN", R(21, 57, 19, 6).toNearestInt(), juce::Justification::centred);
            g.setGradientFill(juce::ColourGradient(KksTheme::workspace(juce::Colour(0xff747779)), X(295), Y(67), KksTheme::workspace(juce::Colour(0xff181a1b)),
                                                   X(301), Y(71), false));
            g.fillRoundedRectangle(R(295, 63, 7, 11), 2);
            g.setColour(juce::Colours::white.withAlpha(.75f));
            g.fillRect(R(298, 65, 1, 3));
            g.setColour(juce::Colours::black.withAlpha(.5f));
            g.fillRect(R(296, 70, 5, 1));
        }
        if (selected == 1)
        {
            auto panel = area().reduced(8);
            g.setColour(KksTheme::workspace(juce::Colour(0xff16191d))); g.fillRoundedRectangle(panel.toFloat(), 8);
            g.setColour(studioKnobs.accent); g.setFont(juce::Font("Bahnschrift", 20.f, juce::Font::bold));
            g.drawText("CABINET STUDIO", panel.removeFromTop(34), juce::Justification::centred);
            auto footer = panel.removeFromBottom(64);
            g.setOpacity(1.f); g.drawImage(hdCab, panel.reduced(8).toFloat(), juce::RectanglePlacement::centred);
            g.setColour(juce::Colours::whitesmoke); g.setFont(14.f);
            auto path = proc.state.state.getProperty("irPath").toString();
            auto point=proc.state.state.getProperty("micPoint").toString();
#ifdef KINGK_BASS
            if(proc.val("CabOn")<.5f)point="Direct / bypass";
            else if(path.isEmpty()&&proc.bassUnit.modern)point=BassRig::boxes[proc.bassUnit.cabinet.load()];
#endif
            g.drawFittedText(point.isNotEmpty()?point:path.isEmpty() ? juce::String("Factory cabinet / algorithmic fallback") : juce::File(path).getFileNameWithoutExtension(), footer.removeFromTop(30), juce::Justification::centred, 1);
            g.setColour(juce::Colours::silver); g.setFont(12.f);
            g.drawText("Primary cabinet IR  |  Parallel rig blend", footer, juce::Justification::centred);
        }
        if (selected <= 1)
        {
            auto cab = cabPanel();
            auto cr = cab.toFloat();
            g.setColour(juce::Colours::black.withAlpha(.35f));
            g.fillRoundedRectangle(cr.translated(3, 5), 8);
            g.setGradientFill(juce::ColourGradient(KksTheme::workspace(juce::Colour(0xff41464d)), cr.getX(), cr.getY(),
                                                   KksTheme::workspace(juce::Colour(0xff202328)), cr.getX(), cr.getBottom(), false));
            g.fillRoundedRectangle(cr, 8);
            g.setColour(juce::Colours::white.withAlpha(.14f));
            g.drawRoundedRectangle(cr.reduced(2), 7, 1);
            g.setColour(juce::Colours::whitesmoke);
            g.setFont(13.f);
            g.drawText("CABINET / CUSTOM IR", cab.withHeight(24), juce::Justification::centred);
            auto speaker = cab.reduced(12).withTrimmedTop(16).withHeight(58);
            g.drawImage(hdCab,speaker.toFloat(),juce::RectanglePlacement::centred);
            g.setColour(juce::Colours::silver); g.setFont(11.f);
            auto caption=[&](int y,juce::String s){g.drawText(s,cab.withY(y-18).withHeight(17),juce::Justification::centred);};
            if(second.getY()-labels[7].getY()>115) caption(second.getY(),"PARALLEL RIG B");
            if(factoryCab.getY()-secondCab.getBottom()>=18) caption(factoryCab.getY(),"PRIMARY CABINET A");

        }
        const juce::uint32 colours[] = {0xff53616e, 0xff8c7960, 0xff4d8956, 0xffb76b38, 0xffa34848, 0xff497da1,
                                        0xff398b88, 0xff5269a5, 0xffb28b40, 0xffa46b8c, 0xff7560a0, 0xff498c83,
                                        0xff8c7960, 0xffa96834, 0xff54627e, 0xff915436, 0xff38675f, 0xff644689};
        for (int j = 0; j < 18; ++j)
        {
            if (selected != j + 2)
                continue;
            auto p = pedal(j).toFloat();
            bool active = proc.enabled[selected]->load() > .5f;
            auto pc = juce::Colour(colours[j]);
            if (!active)
                pc = pc.withSaturation(.05f).darker(.5f);
            g.setColour(juce::Colours::black.withAlpha(.35f));
            g.fillRoundedRectangle(p.translated(2, 4), 6);
            g.setGradientFill(juce::ColourGradient(pc.brighter(.24f), p.getX(), p.getY(), pc.darker(.25f), p.getX(),
                                                   p.getBottom(), false));
            g.fillRoundedRectangle(p, 3 + 2 * (j % 5));
            material(g,1,p,.24f,3+2*(j%5));
            juce::Random grain(941+j);
            g.setColour(juce::Colour(0x25ffffff));
            for(int n=0;n<1450;++n)g.fillRect(p.getX()+6+grain.nextFloat()*(p.getWidth()-12),p.getY()+6+grain.nextFloat()*(p.getHeight()-12),.8f,.8f);
            if(j==0||j==5||j==10||j==14||j==16){
                g.setColour(pc.darker(.77f));
                g.fillRoundedRectangle(p.reduced(10).withHeight(34),2);
            }

            pedalMotif(g, j, p.reduced(8).withTrimmedTop(42).withTrimmedBottom(90));
            pedalWordmark(g, j, p.reduced(7).withHeight(36).toNearestInt(), false);
            auto pad = p.reduced(14).withTrimmedTop(p.getHeight() - 83);
            g.setColour(KksTheme::workspace(juce::Colour(0xff24262a)));
            g.fillRoundedRectangle(pad, 5);
            for (float yy = pad.getY() + 5; yy < pad.getBottom() - 2; yy += 4)
            {
                g.setColour(juce::Colours::white.withAlpha(.14f));
                g.drawHorizontalLine(int(yy), pad.getX() + 4, pad.getRight() - 4);
            }
            for (float x : {p.getX() + 7, p.getRight() - 7})
                for (float y : {p.getY() + 7, p.getBottom() - 7})
                {
                    g.setColour(juce::Colours::black);
                    g.fillEllipse(x - 3, y - 3, 6, 6);
                    g.setColour(juce::Colours::silver);
                    g.drawLine(x - 1, y - 1, x + 1, y + 1, 1);
                }
            g.setColour(active ? juce::Colour(0xffffbd4a) : KksTheme::workspace(juce::Colour(0xff333333)));
            g.fillEllipse(p.getCentreX() - 4, p.getBottom() - 78, 8, 8);
            if(active){
                float cx=p.getCentreX(),cy=p.getBottom()-74;
                g.setGradientFill(juce::ColourGradient(juce::Colour(0xdffff8a0),cx,cy,juce::Colour(0x00ff8520),cx+17,cy,true));
                g.fillEllipse(cx-17,cy-17,34,34);
            }
            g.setColour(juce::Colours::white.withAlpha(.22f));
            g.drawHorizontalLine(juce::roundToInt(p.getY() + 3), p.getX() + 6, p.getRight() - 6);
            g.setColour(juce::Colours::white.withAlpha(.22f));
            g.drawRoundedRectangle(p.reduced(2), 5, 1);
            hardware::stomp(g,{p.getCentreX()-20,p.getBottom()-62,40,40});

        }
    }
    juce::Rectangle<int> area() const
    {
        return {175, 108, getWidth() - 505, getHeight() - 244};
    }
    juce::Rectangle<int> ampPanel() const
    {
        auto r = area();
        int model = currentModel();
        const float aspect[] = {2.38f, 2.5f, 2.56f, 2.4f, 2.58f, 2.24f, 2.68f, 2.48f, 2.04f, 2.08f, 2.34f, 2.18f};
        int width = juce::jmin(r.getWidth(), juce::roundToInt(r.getHeight() * .72f * aspect[model]));
        return r.withSizeKeepingCentre(width, juce::roundToInt(width / aspect[model])).withY(r.getY());
    }
    juce::Rectangle<int> cabPanel() const
    {
        return {getWidth()-320, 108, 210, getHeight()-244};
    }
    juce::Rectangle<int> pedal(int) const
    {
        auto r = area();
        int h = juce::jmin(440, r.getHeight() - 10);
        return r.withSizeKeepingCentre(selected == 16 ? 456 : int(h * (.59f + .025f * (selected % 4))), h);
    }

    static constexpr int libraryCount=bassRig?18:20;
    static int libraryID(int i){return bassRig&&i>=12?i+2:i;}
    Processor::Route displayRoute()const{
        auto list=proc.snapshot();
        if(bassRig){
            auto end=std::remove_if(list.begin(),list.end(),[](int i){return i==12||i==13;});
            std::fill(end,list.end(),-1);
        }
        return list;
    }
    int rows() const
    {
        return (getHeight() - 309) / 25;
    }
    int slots() const
    {
        return juce::jmax(1, (getWidth() - 158) / 98);
    }
    int chainStart() const
    {
        auto order = displayRoute();
        int count = int(std::count_if(order.begin(), order.end(), [](int i){return i >= 0;}));
        return (getWidth() - (1 + juce::jmin(slots(), juce::jmax(0,count-first))) * 98) / 2 + 98;
    }
    int line() const
    {
        return getHeight() - 108;
    }
    void scroll(int d, bool left)
    {
        if (left)
            library = juce::jlimit(0, libraryCount - juce::jmin(libraryCount, rows()), library + d);
        else
        {
            auto order = displayRoute();
            first = juce::jlimit(
                0,
                juce::jmax(0, int(std::count_if(order.begin(), order.end(), [](int i) { return i >= 0; })) - slots()),
                first + d);
        }
        repaint();
    }
    void mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &w) override
    {
        scroll(w.deltaY < 0 || w.deltaX < 0 ? 1 : -1, e.x < 170 && e.y < line());
    }
    void toggle(int id)
    {
        proc.setParam((juce::String(Processor::ids[id]) + "On").toRawUTF8(), proc.enabled[id]->load() < .5f ? 1 : 0);
        repaint();
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        drag = -1;
        if (e.x < 165 && e.y > getHeight() - 168 && e.y < getHeight() - 139)
        {
            proc.inputClip = false;
            return;
        }
        if (e.x >= getWidth() - 104 && e.y < 145)
        {
            proc.clipped = false;
            return;
        }
        if (e.y >= line())
        {
            if (e.x < chainStart() || e.x >= chainStart() + 98 * slots())
            {
                scroll(e.x < chainStart() ? -1 : 1, false);
                return;
            }
            int index = first + (e.x - chainStart()) / 98;
            if (index >= 20)
                return;
            int id = displayRoute()[index];
            if (id < 0)
                return;
            if (e.mods.isRightButtonDown())
            {
                proc.move(id, -1);
                scroll(0, false);
                return;
            }
            if (e.y >= line() + 42)
            {
                toggle(id);
                return;
            }
            drag = id;
        }
        else if (e.x >= 22 && e.x < 165 && e.y >= 110 && e.y < 110 + rows() * 25)
        {
            int id = libraryID(library + (e.y - 110) / 25);
            if (id >= 20)
                return;
            drag = id;
        }
        else if (selected == 0 && ampPanel().contains(e.getPosition()) &&
                 e.x > ampPanel().getX() + ampPanel().getWidth() * 85 / 100 &&
                 std::abs(e.y - ampPanel().getY() -
                          ampPanel().getHeight() *
                              68 /
                              105) < 28)
            toggle(0);
        else if (selected >= 2 && pedal(0).withTrimmedTop(pedal(0).getHeight() - 82).contains(e.getPosition()))
            toggle(selected);
        if (drag >= 0)
        {
            selected = drag;
            resized();
            repaint();
        }
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        insertion = -1;
        if (drag >= 0 && e.y >= line())
        {
            insertion = juce::jlimit(0, slots(), (e.x - chainStart() + 49) / 98);
            if (e.x < 30 || e.x > getWidth() - 30)
                scroll(e.x < 30 ? -1 : 1, false);
            repaint();
        }
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (drag >= 0 && e.y >= line() && e.getDistanceFromDragStart() > 4)
        {
            proc.move(drag, first + juce::jmax(0, (e.x - chainStart() + 49) / 98));
            scroll(0, false);
        }
        drag = -1;
        insertion = -1;
        repaint();
    }
    void drawRoute(juce::Graphics &g)
    {
        auto amber = studioKnobs.accent;
        g.setFont(13.f);
        g.setColour(amber);
        g.drawText("EQUIPMENT   /   scroll", 24, 84, 148, 22, juce::Justification::centredLeft);
        for (int i = 0; i < rows() && library + i < libraryCount; i++)
        {
            int id = libraryID(i + library);
            int y = 110 + i * 25;
            g.setColour(id == selected ? amber : KksTheme::workspace(juce::Colour(0xff202328)));
            g.fillRoundedRectangle(22.f, float(y), 140, 23, 4);
            g.setColour(id == selected ? juce::Colours::black : juce::Colours::white);
            g.drawText(juce::String("+   ") + Processor::ids[id], 30, y, 127, 23, juce::Justification::centredLeft);
        }
        g.setColour(proc.clipped ? juce::Colours::red : amber);
        g.drawText(proc.clipped ? "CLIP" : "MASTER", getWidth() - 100, 94, 78, 18, juce::Justification::centred);
        g.drawText(juce::Decibels::toString(juce::Decibels::gainToDecibels(proc.val("Output")), 1), getWidth() - 100,
                   115, 78, 20, juce::Justification::centred);
        g.setColour(juce::Colours::lightgrey);
        studioKnobs.footer(g,bassRig?"KKB     " JucePlugin_VersionString:"KKG     0.2.1",line()-25);g.setFont(studioKnobs.font(14));
        g.drawText("SIGNAL   >    Drag to insert or move     /     Switch to bypass     /     Right-click to remove",
                   237, line() - 23, getWidth() - 260, 18, juce::Justification::centredLeft);
        auto order = displayRoute();
        auto board = juce::Rectangle<float>(18.f,float(line()-3),float(getWidth()-36),88.f);
        g.setColour(KksTheme::workspace(juce::Colour(0xff111113))); g.fillRoundedRectangle(board,6);
        g.setTiledImageFill(cabinetTolex,0,0,.45f); g.fillRoundedRectangle(board,6);
        g.setColour(amber.withAlpha(.18f)); g.drawLine(30.f,float(line()+42),float(getWidth()-30),float(line()+42),7.f);
        g.setColour(amber); g.drawLine(30.f,float(line()+42),float(getWidth()-30),float(line()+42),1.5f);
        { int x=chainStart()-98, y=line(); auto t=juce::Rectangle<float>(x+17.f,y+2.f,56.f,78.f);
          g.setColour(KksTheme::workspace(juce::Colour(0xff080b0a))); g.fillRoundedRectangle(t,5); g.setColour(juce::Colours::silver); g.drawRoundedRectangle(t,5,1);
          auto reading=KkgTuner::note(pitch); g.setColour(juce::Colour(0xff73ff40)); g.setFont(juce::Font("Consolas",23.f,juce::Font::bold));
          const char* notes[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
          g.drawText(reading.midi<0?juce::String("--"):juce::String(notes[reading.midi%12]),x+18,y+20,54,27,juce::Justification::centred);
          for(int k=-4;k<=4;++k){g.setColour(reading.midi>=0 && k==juce::jlimit(-4,4,juce::roundToInt(reading.cents/12.5f))?juce::Colour(0xff73ff40):juce::Colour(0xff234323));g.fillRect(x+44+k*5,y+9,3,7);}
          g.setFont(10.f);g.drawText("TUNER",x+18,y+49,54,15,juce::Justification::centred);
        }
        if (insertion >= 0)
        {
            g.setColour(amber);
            g.fillRect(chainStart() - 5 + 98 * insertion, line() - 3, 4, 90);
            g.fillEllipse(float(chainStart() - 8 + 98 * insertion), float(line() - 6), 10, 10);
        }
        g.drawText("<", 8, line(), 22, 79, juce::Justification::centred);
        g.drawText(">", getWidth() - 30, line(), 24, 79, juce::Justification::centred);
        for (int i = 0; i < slots() && first + i < 20; i++)
        {
            int id = order[first + i];
            if (id < 0)
                break;
            int x = chainStart() + i * 98, y = line();
            bool on = proc.enabled[id]->load() > .5f;
            const juce::uint32 palette[] = {0xff34383e,0xff34383e,0xff53616e,0xff8c7960,0xff4d8956,0xffb76b38,0xffa34848,0xff497da1,0xff398b88,0xff5269a5,0xffb28b40,0xffa46b8c,0xff7560a0,0xff498c83,0xff8c7960,0xffa96834,0xff54627e,0xff915436,0xff38675f,0xff644689};
            auto col = juce::Colour(palette[id]);
            if (!on) col = col.withSaturation(.15f).darker(.45f);
            auto r = id < 2 ? juce::Rectangle<float>(x+3.f,y+9.f,84.f,62.f) : juce::Rectangle<float>(x+17.f,y+2.f,56.f,78.f);
            g.setColour(juce::Colours::black.withAlpha(.85f));
            g.fillRoundedRectangle(r.translated(2,4),5);
            juce::ColourGradient enamel(col.brighter(.55f),r.getX(),r.getY(),col.darker(.55f),r.getRight(),r.getBottom(),false);
            enamel.addColour(.24, col.brighter(.12f)); enamel.addColour(.78,col.darker(.16f));
            g.setGradientFill(enamel); g.fillRoundedRectangle(r,5);
            g.setColour(id == selected ? amber : juce::Colours::white.withAlpha(.30f));
            g.drawRoundedRectangle(r.reduced(1),4,1.3f);
            if (id < 2) {
                auto mesh=r.reduced(5).withHeight(27);
                g.setColour(KksTheme::workspace(juce::Colour(0xff111317))); g.fillRoundedRectangle(mesh,2);
                g.setTiledImageFill(ownerGrille,0,0,.8f); g.fillRoundedRectangle(mesh,2);
                g.setColour(juce::Colours::silver); g.drawRoundedRectangle(mesh,2,.7f);
                g.setFont(juce::Font("Bahnschrift",11.f,juce::Font::bold));
                g.drawText(Processor::ids[id],mesh.toNearestInt(),juce::Justification::centred);
            } else {
                for (float dx : {-15.f,0.f,15.f}) {
                    auto k=juce::Rectangle<float>(x+39.f+dx,y+8.f,12.f,12.f);
                    g.setColour(juce::Colours::black); g.fillEllipse(k.expanded(1));
                    g.setGradientFill(juce::ColourGradient(KksTheme::workspace(juce::Colour(0xff777b80)),k.getX(),k.getY(),KksTheme::workspace(juce::Colour(0xff111216)),k.getRight(),k.getBottom(),false)); g.fillEllipse(k);
                    g.setColour(juce::Colours::white); g.drawLine(k.getCentreX(),k.getY()+1,k.getCentreX(),k.getY()+4,1);
                }
                g.setFont(juce::Font("Bahnschrift",10.f,juce::Font::bold)); g.setColour(juce::Colours::white);
                pedalMotif(g, id-2, r.reduced(3).withTrimmedTop(18).withHeight(25));
                pedalWordmark(g, id-2, {x+18,y+21,54,14}, true);
                g.setColour(KksTheme::workspace(juce::Colour(0xff24262a))); g.fillRoundedRectangle(r.withTrimmedTop(45).reduced(4),3);
                for(float yy=y+49;yy<y+77;yy+=4){g.setColour(juce::Colours::white.withAlpha(.10f));g.drawHorizontalLine(int(yy),x+23.f,x+67.f);}
            }
            // Preserve original switch hit target (x+31..59, y+47..75).
            auto sw=juce::Rectangle<float>(x+35.f,y+50.f,20.f,20.f);
            hardware::stomp(g,sw);

            if(on){g.setColour(amber.withAlpha(.25f));g.fillEllipse(x+38.f,y+33.f,14,14);}
            g.setColour(on?amber:juce::Colour(0xff282a2d));g.fillEllipse(x+42.f,y+37.f,6,6);

        }
    }
    void resized() override
    {
        displayedModel = currentModel();
        int w = getWidth();
        int left=244;
        int aw=juce::jmin(240,w-789);
        artist.setBounds(left,16,aw,34);left+=aw+6;
        reset.setBounds(left,16,58,34);undo.setBounds(left+64,16,64,34);loopMenu.setBounds(left+134,16,61,34);
        themes.setBounds(w-329,16,135,34);savePreset.setBounds(w-188,16,72,34);loadPreset.setBounds(w-110,16,93,34);
        prevAmp.setBounds(180, 72, 34, 28);
        amp.setBounds(219, 72, 218, 28);
        nextAmp.setBounds(442, 72, 34, 28);
        namButton.setBounds(486, 72, w - 606, 28);
        for (int i = 0; i < 67; i++)
        {
            knobs[i].setVisible(false);
            labels[i].setVisible(false);
        }
        auto show = [&](int i, juce::Rectangle<int> q) {
            knobs[i].getProperties().set("diameter", selected == 0
                                                         ? juce::jlimit(34.f, 65.f, ampPanel().getWidth() * .060f)
                : selected==1 ? 50.f : juce::jlimit(54.f, 94.f, pedal(0).getWidth()*.33f));
            knobs[i].getProperties().set("design", selected < 2 ? currentModel() : selected + 2);
            labels[i].setColour(juce::Label::textColourId,
                                juce::Colours::white);
            knobs[i].setColour(juce::Slider::textBoxBackgroundColourId, KksTheme::workspace(Suite::well));
            labels[i].setVisible(true);
            knobs[i].setVisible(true);
            labels[i].setBounds(q.removeFromTop(18));
            knobs[i].setBounds(q);
        };
        show(8, {w - 60, 143, 38, getHeight() - 290});
        second.setVisible(selected <= 1);
        secondCab.setVisible(selected <= 1);
        irButton.setVisible(selected <= 1);
        factoryCab.setVisible(selected <= 1);
        if (selected == 0)
        {
            int slot = currentModel();
            auto h = ampPanel();
            h = h.withTrimmedTop(h.getHeight() * 51 / 105)
                    .withHeight(h.getHeight() * 36 / 105)
                    .reduced(h.getWidth() * 14 / 100, 2);
            int groupHeight = juce::roundToInt(juce::jlimit(34.f, 65.f, ampPanel().getWidth() * .06f)) + 50;
            if (h.getHeight() > groupHeight)
                h = h.withSizeKeepingCentre(h.getWidth(), groupHeight);
            bool bass = bassRig || currentModel() == 10;
            int width = h.getWidth() / (bass ? 7 : 6);
            static constexpr int panel[][7] = {{0, 1, 2, 3, 4, 31}, {0, 4, 1, 2, 3, 31},     {0, 31, 1, 2, 3, 4},
                                               {0, 3, 2, 1, 4, 31}, {4, 1, 2, 3, 0, 31},     {0, 1, 3, 2, 31, 4},
                                               {0, 4, 31, 1, 2, 3}, {0, 1, 2, 3, 31, 4},     {0, 3, 2, 1, 31, 4},
                                               {0, 3, 1, 2, 4, 31}, {0, 1, 2, 3, 4, 20, 21}, {0, 3, 1, 4, 2, 31}};
            for (int i = 0; i < (bass ? 7 : 6); i++)
                show(panel[bassRig?10:currentModel()][i],
                     {h.getX() + i * width, h.getY(), width, h.getHeight()});
        }
        if (selected <= 1)
        {
            auto h = cabPanel().reduced(12);
            irButton.setBounds(h.removeFromBottom(30));
            factoryCab.setBounds(h.removeFromBottom(32));
            secondCab.setBounds(h.removeFromBottom(30));
            second.setBounds(h.removeFromBottom(30));
            int spacing=juce::jlimit(3,20,(h.getHeight()-204)/3);
            second.setTopLeftPosition(second.getX(),second.getY()-spacing);
            secondCab.setTopLeftPosition(secondCab.getX(),secondCab.getY()-spacing);
            h.removeFromBottom(spacing*2);
            h.removeFromTop(juce::jmin(124, juce::jmax(0, h.getHeight()-80)));
            h = h.withHeight(juce::jmin(100, h.getHeight()));
            show(7, h.removeFromLeft(h.getWidth() / 2));
            show(32, h);
        }
        else
        {
            auto q = pedal(0).reduced(18).withTrimmedTop(48).withTrimmedBottom(77);
            if (selected == 16)
            {
                int width = q.getWidth() / 4;
                for (int i : {24, 28, 29, 30})
                    show(i, q.removeFromLeft(width));
            }
            else
            {
                auto body = pedal(0);
                int center = body.getCentreX(), top = body.getY() + 53;
                int dx = body.getWidth()/4, hh = (body.getHeight()-138)/2;
                int aux = 33 + (selected - 2 - (selected > 16 ? 1 : 0)) * 2;
                show(fxIds[selected - 2], {center - dx - dx, top, dx*2, hh});
                show(aux + 1, {center + dx - dx, top, dx*2, hh});
                show(aux, {center - dx, top + hh, dx*2, hh});
            }
        }
        knobs[22].setSliderStyle(juce::Slider::LinearHorizontal);
        knobs[22].setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 18);
        show(22, {22, 113 + 25 * rows(), 140, 40});
    }
};
juce::AudioProcessorEditor *Processor::createEditor()
{
    return new Suite::InstrumentFrame<GuitarEditor,1200,760>(*this,JucePlugin_Name);
}

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter()
{
    return new Processor();
}

#ifdef KKB_CHECKS
#include "BassChecks.h"
#endif
#ifdef KKG_CHECKS
#include "Checks.h"
#endif
