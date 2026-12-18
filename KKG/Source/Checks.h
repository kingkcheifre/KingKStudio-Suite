#include <cstdio>
#include "../../ReviewViews.h"
#include "SuiteChecks.h"
#include "../../EditorFitChecks.h"
int runChecks()
{
    setbuf(stdout, nullptr);
    juce::ScopedJuceInitialiser_GUI gui;
    auto home = juce::File::getCurrentWorkingDirectory();
    Processor::testLibrary = juce::File(juce::SystemStats::getEnvironmentVariable("KKG_TEST_LIBRARY",home.getParentDirectory().getChildFile("personal").getFullPathName()));
    if(juce::SystemStats::getEnvironmentVariable("CROWN_VIEWS","")=="1"){
        using namespace juce;
        auto p=std::make_unique<Processor>();p->prepareToPlay(48000,256);
        GuitarEditor editor(*p);editor.setSize(1200,760);editor.addToDesktop(0);editor.setVisible(true);
        auto page=[&](int id,String name){editor.selected=id;editor.resized();editor.timerCallback();return ReviewViews::save(editor,name);};
        bool ok=page(0,"Amplifier")&&page(1,"Cabinet")&&page(3,"Pedalboard");
        editor.bankMenu.library=home.getChildFile("PresetQA");
        editor.bankMenu.library.createDirectory();
        editor.bankMenu.store(editor.bankMenu.library.getChildFile("Review.kkstate"));
        editor.bankMenu.select(1);
        Timer::callAfterDelay(150,[&]{
          ok&=ReviewViews::menu(editor,"Presets");
          if(auto* box=dynamic_cast<CallOutBox*>(Component::getCurrentlyModalComponent()))box->dismiss();
          PopupMenu::dismissAllActiveMenus();
          Timer::callAfterDelay(160,[&]{
            editor.selected=1;editor.resized();editor.libraryMenu();
            ok&=ReviewViews::menu(editor,"IR-Library");
            Timer::callAfterDelay(150,[&]{
              PopupMenu::dismissAllActiveMenus();
              Timer::callAfterDelay(100,[]{MessageManager::getInstance()->stopDispatchLoop();});
            });
          });
        });
        MessageManager::getInstance()->runDispatchLoop();
        editor.removeFromDesktop();return ok?0:21;
    }
    if(juce::SystemStats::getEnvironmentVariable("CROWN_FIT","")=="1"){
      auto proc=std::make_unique<Processor>();return EditorFit::run(*proc,1200,760);
    }
    if(juce::SystemStats::getEnvironmentVariable("CROWN_RIG_CHECK","")=="1"){
        auto model=std::make_unique<Processor>();auto& p=*model;
        p.prepareToPlay(48000,256);
        p.setParam("Body",-.65f);p.storeRig(0);p.setParam("Body",.65f);p.storeRig(1);
        juce::MidiBuffer cc;cc.addEvent(juce::MidiMessage::controllerEvent(2,21,127),0);
        p.learning=0;p.rigInput(cc);if(p.snapshotCC[0]!=149)return 11;
        p.rigInput(cc);p.handleAsyncUpdate();
        if(std::abs(p.val("Body")+.65f)>.01f)return 12;
        juce::MemoryBlock state;p.getStateInformation(state);p.snapshotCC[0]=-1;p.snapshots[1].reset();
        p.setStateInformation(state.getData(),int(state.getSize()));
        if(p.snapshotCC[0]!=149||!p.snapshots[1].getSize())return 13;
        p.setParam("RigRecall",2);juce::MidiBuffer empty;p.rigInput(empty);p.handleAsyncUpdate();
        if(std::abs(p.val("Body")-.65f)>.01f)return 14;
        juce::AudioBuffer<float> audio(2,256);audio.clear();audio.setSample(0,0,.5f);
        p.processBlock(audio,empty);
        if(p.blendRemaining||!std::isfinite(audio.getMagnitude(0,256)))return 15;
        auto sheet=home.getChildFile("Example.kkmic");
        sheet.replaceWithText("Test|Mic|Edge|3|15|a.wav\nTest|Mic|Edge|3|15|b.wav\nTest|Mic|Cone|3|bad|a.wav\nTest|Mic|Other|1|5|missing.wav");
        auto points=Cabinets::MicPoint::read(sheet,48000);
        if(points.size()!=1||points[0].wav.getFileName()!="b.wav")return 16;
        auto low=Cabinets::MicPoint::read(sheet,44100);
        if(low.size()!=1||low[0].wav.getFileName()!="a.wav")return 17;
        p.loadIR(low[0].wav);p.state.state.setProperty("micSheet",sheet.getFullPathName(),nullptr);
        p.state.state.setProperty("micPoint",low[0].title(),nullptr);
        state.reset();p.getStateInformation(state);p.setStateInformation(state.getData(),int(state.getSize()));
        if(p.state.state.getProperty("irPath").toString()!=points[0].wav.getFullPathName())return 18;
        printf("PASS CC learn, switch, state, automated recall, transition, mic validation and rate selection\n");return 0;
    }
    auto test=juce::SystemStats::getEnvironmentVariable("KKS_IR_CHECK","");
    if(test.isNotEmpty()){
      Cabinets::Import imp;imp.add(juce::File(test));
      auto a=Cabinets::list(44100),b=Cabinets::list(48000);
      printf("accepted %d skipped %d cabinets %d/%d\\n",imp.count,imp.skipped,a.size(),b.size());
      if(a.size()!=15||b.size()!=15)return 1;
      for(int j=0;j<15;++j)if(Cabinets::rate(a[j])!=44100||Cabinets::rate(b[j])!=48000||Cabinets::preferred(a[j],48000)!=b[j])return 2;
      return 0;
    }
    int failures = 0;
    auto require = [&](bool ok, const char *what) {
        if (!ok)
        {
            printf("FAIL %s\n", what);
            failures++;
        }
    };
    juce::AudioBuffer<float> di[2];
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    for (int k = 0; k < 2; k++)
    {
        std::unique_ptr<juce::AudioFormatReader> reader(
            fm.createReaderFor(home.getChildFile(k ? "bass.wav" : "guitar.wav")));
        if (!reader)
            continue;
        juce::AudioBuffer<float> raw(1, int(reader->lengthInSamples));
        reader->read(&raw, 0, raw.getNumSamples(), 0, true, false);
        di[k].setSize(1, 48000);
        juce::LagrangeInterpolator sampler;
        sampler.process(reader->sampleRate / 48000., raw.getReadPointer(0), di[k].getWritePointer(0), 48000,
                        raw.getNumSamples(), 0);
        di[k].applyGain(.16f / juce::jmax(.0001f, di[k].getMagnitude(0, 48000)));
    }
    int source = -1;
    int signalRate = 48000;
    auto render = [&](Processor &p, float level) {
        juce::AudioBuffer<float> buf(2, 128);
        juce::MidiBuffer midi;
        std::vector<float> result;
        for (int pos = 0; pos < (source < 0 ? 12000 : 48000); pos += 128)
        {
            for (int i = 0; i < 128; i++)
            {
                float t = float(pos + i) / signalRate;
                float x = level * std::exp(-5 * t) *
                          (std::sin(518.36f * t) + .45f * std::sin(776.6f * t) + .27f * std::sin(1555 * t));
                if (source >= 0)
                    x = di[source].getSample(0, pos + i) * level;
                for (int c = 0; c < 2; c++)
                    buf.setSample(c, i, x);
            }
            p.processBlock(buf, midi);
            auto *data = buf.getReadPointer(0);
            result.insert(result.end(), data, data + 128);
        }
        return result;
    };
    auto rms = [](auto &a) {
        double s = 0;
        for (float x : a)
            s += x * x;
        return std::sqrt(s / a.size());
    };
    auto diff = [](auto &a, auto &b) {
        double d = 0;
        for (size_t i = 0; i < a.size(); i++)
            d += std::abs(a[i] - b[i]);
        return d / a.size();
    };
    std::vector<std::vector<float>> matched;
    for (int j = 0; j < 29; j++)
    {

        std::vector<float> take;
        double quiet = 0;
        for (int pass = 0; pass < 2; pass++)
        {
            Processor p;
            p.prepareToPlay(48000, 128);
            p.setParam("Output", .63f);
            GuitarEditor editor(p);
            if(j==0&&pass==0)require(SuiteChecks::themes(editor,home,"KingKGuitar"),"six guitar themes");
            if (j < 12)
                editor.choose(j);
            else
                editor.artist.setSelectedId(j - 10, juce::sendNotificationSync);
            if(!pass && j==0){
                auto check=[&](int expected){
                    require(editor.currentModel()==expected && editor.displayedModel==expected &&
                            editor.amp.getSelectedItemIndex()==expected && p.captureSlot==expected,"switch sync");
                    for(int id:{0,1,2,3,4})
                        require(std::abs(editor.knobs[id].getValue()-p.val(editor.names[id]))<.001,"knob sync");
                };
                for(int i=11;i>=0;i--){editor.prevAmp.onClick();check(i);}
                for(int i=1;i<=12;i++){editor.nextAmp.onClick();check(i%12);}
                for(int i=1;i<=12;i++){editor.amp.setSelectedItemIndex(i%12,juce::sendNotificationSync);check(i%12);}
            }
            if (p.captureSlot < 0)
                printf("LOAD %s\n", p.lastLoad.toRawUTF8());
            require(p.captureSlot == int(p.val("amp")), "factory NAM");
            require(p.state.state.hasProperty("irPath"), "cabinet missing");
            p.prepareToPlay(48000, 128);
            require(std::abs(p.val("Output") - .63f) < .0001f, "master changed");
            if (!pass && j < 12)
            {
                editor.timerCallback();
                if (j == 11)
                    require(editor.amp.getText() == juce::String::fromUTF8("V\xc3\xb8x Crown 30"), "Vox encoding");
                if (j == 1 || j == 3 || j == 7)
                    editor.setSize(1180, 720);
                if (j == 11)
                    editor.setSize(1500, 900);
                auto image = editor.createComponentSnapshot(editor.getLocalBounds(), true,
                                                            j == 7   ? 1.25f
                                                            : j == 8 ? 1.5f
                                                                     : 1.f);
                juce::FileOutputStream stream(home.getChildFile("editor" + juce::String(j) + ".png"));
                stream.setPosition(0);
                stream.truncate();
                juce::PNGImageFormat().writeImageToStream(image, stream);
            }
            if (!pass && j == 0)
            {
                for(int i=1;i<=19;i++){
                    editor.selected=i;
                    editor.setSize(1200,760);
                    editor.resized();
                    auto snap=editor.createComponentSnapshot(editor.getLocalBounds());
                    juce::FileOutputStream out(home.getChildFile("effect"+juce::String(i)+".png"));
                    out.setPosition(0);out.truncate();
                    require(juce::PNGImageFormat().writeImageToStream(snap,out),"editor snapshot");
                    for(auto size:{juce::Point<int>(960,600),juce::Point<int>(1500,900)}){
                        editor.setSize(size.x,size.y);
                        for(auto& dial:editor.knobs)
                            if(dial.isVisible())require(editor.getLocalBounds().contains(dial.getBounds()),"control offscreen");
                    }
                }
                editor.setSize(1200,760);
                editor.selected = 4;
                editor.insertion = 2;
                editor.resized();
                auto image = editor.createComponentSnapshot(editor.getLocalBounds());
                juce::FileOutputStream stream(home.getChildFile("pedal.png"));
                stream.setPosition(0);
                stream.truncate();
                juce::PNGImageFormat().writeImageToStream(image, stream);
            }
            take = render(p, pass ? .13f : .013f);
            require(p.neuralBlocks > 0, "NAM inference skipped");
            require(std::isfinite(rms(take)) && rms(take) > .00001, "silent or invalid");
            if (!pass)
                quiet = rms(take);
            if (pass && j < 12)
            {
                for (int sr : {44100, 48000, 96000})
                {
                    signalRate = sr;
                    p.prepareToPlay(sr, 128);
                    RateBridge check;
                    check.prepare(sr, 48000, 128);
                    float pulse[128]{};
                    pulse[0] = 1;
                    int frames = check.convert(pulse, 128);
                    std::copy_n(check.in.data(), frames, check.out.data());
                    check.restore(pulse, 128, frames);
                    int delay = int(std::max_element(pulse, pulse + 128) - pulse);
                    require(std::abs(delay - p.conversionDelay) <= 1, "SRC delay");
                    float saved = p.val("Gain");
                    for (float setting : {.16f, .4f, .71f})
                    {
                        p.setParam("Gain", setting);
                        auto start = juce::Time::getMillisecondCounterHiRes();
                        auto trial = render(p, .07f);
                        auto elapsed = (juce::Time::getMillisecondCounterHiRes() - start) * sr / trial.size() / 10.;
                        int expected = p.stages == 2    ? (setting < .45f ? 0 : 1)
                                       : setting < .25f ? 0
                                       : setting < .46f ? 1
                                                        : 2;
                        require(p.stageView == expected, "wrong channel");
                        require(rms(trial) > 1e-6 && std::isfinite(rms(trial)), "rate signal");
                        printf("RATE %02d %d stage %d level %.6f cpu %.1f latency %d srcPeak %d\n", j, sr,
                               p.stageView.load(), rms(trial), elapsed, p.getLatencySamples(), delay);
                    }
                    p.setParam("Gain", saved);
                    signalRate = 48000;
                }
            }
            if (pass)
                for (int k = 0; k < 2; k++)
                    if (di[k].getNumSamples())
                    {
                        source = k;
                        p.prepareToPlay(48000, 128);
                        auto start = juce::Time::getMillisecondCounterHiRes();
                        auto output = render(p, 1);
                        auto elapsed = juce::Time::getMillisecondCounterHiRes() - start;
                        source = -1;
                        double power = rms(output), pk = 0, hi = 0;
                        for (size_t i = 0; i < output.size(); i++)
                        {
                            pk = std::max(pk, std::abs(double(output[i])));
                            if (i)
                                hi += std::pow(output[i] - output[i - 1], 2);
                        }
                        require(power > .00001 && std::isfinite(power) && pk < 1, "recorded DI");
                        printf("DI %02d %d rms %.6f peak %.5f diff_rms %.6f ms %.1f\n", j, k, power, pk,
                               std::sqrt(hi / output.size()), elapsed);
                        float scale = float(std::min(.06 / power, .9 / pk));
                        for (auto &sample : output)
                            sample *= scale;
                        auto file = home.getChildFile("renders/" + juce::String(k ? "bass-" : "guitar-") +
                                                      juce::String(j) + ".wav");
                        file.getParentDirectory().createDirectory();
                        auto out = file.createOutputStream();
                        if (out)
                        {
                            out->setPosition(0);
                            out->truncate();
                            juce::WavAudioFormat wav;
                            std::unique_ptr<juce::AudioFormatWriter> writer(
                                wav.createWriterFor(out.get(), 48000, 1, 24, {}, 0));
                            if (writer)
                            {
                                out.release();
                                const float *mono = output.data();
                                require(writer->writeFromFloatArrays(&mono, 1, int(output.size())), "render write");
                            }
                        }
                    }
        }
        double norm = rms(take), peak = 0, bright = 0;
        for (size_t i = 0; i < take.size(); i++)
        {
            peak = std::max(peak, double(std::abs(take[i])));
            take[i] *= float(.075 / norm);
            if (i)
                bright += std::abs(take[i] - take[i - 1]);
        }
        require(norm > .044 && norm < .067, "level mismatch");
        require(peak < 1, "clip");
        printf("rig %02d peak %.4f rms %.5f response_dB %.2f delta %.6f\n", j, peak, norm,
               20 * std::log10(norm / quiet), bright / take.size());
        for (auto &other : matched)
            require(diff(take, other) > .0001, "duplicate matched signal");
        matched.push_back(take);
    }
    Processor p;
    p.prepareToPlay(48000, 128);
    p.route("Drive,Comp");
    p.setParam("Drive", .65f);
    p.setParam("Comp", .6f);
    auto a = render(p, .12f);
    p.move(7, 0);
    auto b = render(p, .12f);
    require(diff(a, b) > .001, "routing unchanged");
    p.setParam("CompOn", 0);
    juce::MemoryBlock save;
    p.getStateInformation(save);
    Processor restored;
    restored.prepareToPlay(48000, 128);
    restored.setStateInformation(save.getData(), int(save.getSize()));
    require(restored.snapshot() == p.snapshot() && restored.val("CompOn") == 0, "route recall");
    restored.move(4, -1);
    require(restored.snapshot()[0] == 7 && restored.snapshot()[1] == -1, "remove");
    auto dry = render(restored, .12f);
    require(diff(b, dry) > .001, "bypass");
    auto args = juce::JUCEApplicationBase::getCommandLineParameterArray();
    if (args.size() > 0)
    {
        Processor model;
        model.prepareToPlay(48000, 128);
        model.route("Drive,Amp,Cab");
        auto msg = model.loadNAM(juce::File(args[0]));
        printf("%s\n", msg.toRawUTF8());
        require(model.captureSlot == 0 && msg.startsWith("NAM:"), "NAM load");
        auto n = render(model, .06f);
        require(rms(n) > .000001, "NAM silent");
        model.setParam("Drive", .85f);
        auto m = render(model, .06f);
        require(diff(n, m) > .00001, "NAM drive");
        model.factory(2);
        require(model.captureSlot != 0, "stale NAM");
    }
    else
        require(false, "missing NAM fixture");
    p.setParallel(2);
    p.setParam("Parallel", .5f);
    auto dual = render(p, .12f);
    require(p.parallel && p.parallel->neuralBlocks > 0 && diff(dual, b) > .001, "parallel signal");
    p.setParallel(-1);
    Processor od;
    od.prepareToPlay(48000, 128);
    od.route("Drive");
    od.setParam("Drive", .6f);
    auto baseOD = render(od, .08f);
    od.setParam("DriveTone", .92f);
    auto dark = render(od, .08f);
    require(diff(baseOD, dark) > .001, "Drive tone");
    od.setParam("DriveLevel", .32f);
    auto cut = render(od, .08f);
    require(rms(cut) < rms(dark) * .55, "Drive output level");
    od.setParam("Drive", .12f);
    auto less = render(od, .08f);
    require(diff(cut, less) > .001, "Drive gain");
    LiveLoop loop;
    loop.prepare(48000);
    juce::AudioBuffer<float> block(2, 128);
    auto fill = [&](float v) {
        for (int c = 0; c < 2; c++)
            for (int i = 0; i < 128; i++)
                block.setSample(c, i, v);
    };
    fill(.25f);
    loop.command = LiveLoop::record;
    loop.run(block, 0);
    fill(0);
    loop.command = LiveLoop::play;
    loop.run(block, 0);
    require(block.getSample(1, 0) == .25f, "loop playback");
    fill(.25f);
    loop.command = LiveLoop::dub;
    loop.run(block, 0);
    require(block.getSample(0, 127) == .5f, "overdub");
    fill(0);
    loop.command = LiveLoop::undo;
    loop.run(block, 0);
    require(block.getSample(0, 127) == .25f, "undo");
    printf("Failures %d\n", failures);
    return failures ? 1 : 0;
}
