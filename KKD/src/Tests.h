#if defined(KKD_TESTS)
#include <cstdio>
int checks() {
  ScopedJuceInitialiser_GUI gui;
  auto e = std::make_unique<Engine>();
  auto &p = *e;
  auto dir = File::getCurrentWorkingDirectory();
  int errors = 0;
  auto check = [&](bool val, String name) {
    printf("%s %s\n", val ? "OK" : "FAIL", name.toRawUTF8());
    if (!val)
      errors++;
    fflush(stdout);
  };
  check(p.lib->count == 360, "Factory bank");
  check(p.clips.size() == 156, "grooves");
  Buf b(2, 512);
  MidiBuffer m;
  auto run = [&](int note, int velocity, int time = 0) {
    m.clear();
    if (note >= 0)
      m.addEvent(MidiMessage::noteOn(10, note, (uint8)velocity), time);
    p.processBlock(b, m);
    return b.getRMSLevel(0, 0, 512);
  };
  for (int sr : {44100, 48000, 96000}) {
    p.prepareToPlay(sr, 512);
    p.human = 0;
    float a = run(38, 32, 123);
    check(b.getMagnitude(0, 123) == 0 && a > 0, "timing " + String(sr));
    p.silence();
    float h = run(38, 126);
    check(h > a * 1.5, "velocity");
    p.silence();
    run(36, 126);
    check(p.voices[0].id == 0, "right kick");
    auto first = p.voices[0].sample;
    run(36, 126);
    bool left = false;
    for (auto &v : p.voices)
      if (v.sample && v.id == 1)
        left = true;
    check(left, "left kick");
    p.silence();
    run(36, 126);
    check(first != p.voices[0].sample, "round robin");
    p.silence();
    run(49, 120);
    m.addEvent(MidiMessage::aftertouchChange(10, 49, 100), 0);
    p.processBlock(b, m);
    for (int i = 0; i < 4; i++)
      run(-1, 0);
    check(b.getMagnitude(0, 512) < .000001f, "aftertouch choke");
    p.silence();
    run(46, 113);
    m.addEvent(MidiMessage::controllerEvent(10, 4, 127), 12);
    p.processBlock(b, m);
    for (int i = 0; i < 4; i++)
      run(-1, 0);
    check(b.getMagnitude(0, 512) < .000001f, "pedal choke");
    p.silence();
    for (int i = 0; i < 128; i++)
      m.addEvent(MidiMessage::noteOn(10, 38, (uint8)115), i * 3);
    p.processBlock(b, m);
    check(b.getMagnitude(0, 512) <= 1 && std::isfinite(b.getSample(0, 500)), "polyphony");
  }
  p.prepareToPlay(48000, 512);
  for (int i = 0; i < 20; i++) {
    p.silence();
    check(run(gm[i], 126) > 1e-6f, drums[i]);
  }
  p.mapping(1);
  check(p.map[44] == 6 && p.map[65] == 8 && p.map[83] == 99, "MT");
  p.mapping(2);
  check(p.map[37] == 2 && p.map[71] == 18, "GGD");
  p.mapping(3);
  check(p.map[52] == 18 && p.map[55] == 15, "SD3");
  p.mapping(4);
  check(p.map[55] == 19 && p.map[52] == 16, "EZ3");
  p.mapping(0);
  p.learn = 18;
  run(77, 99);
  check(p.map[77] == 18, "MIDI learn");
  p.silence();
  p.mix[2].bus = 1;
  bool enabled = p.getBus(false, 1)->enable(true);
  Buf buses(4, 512);
  m.addEvent(MidiMessage::noteOn(10, 38, (uint8)120), 11);
  p.processBlock(buses, m);
  printf("output %d main %f aux %f\n", int(enabled), buses.getMagnitude(0, 0, 512),
         buses.getMagnitude(2, 0, 512));
  check(enabled && buses.getMagnitude(0, 0, 512) == 0 && buses.getMagnitude(2, 0, 512) > .001,
        "stereo routing");
  p.getBus(false, 1)->enable(false);
  p.factory(2);
  p.mix[0].p[Tune] = 3;
  p.pattern = 22;
  p.song = {0, 22};
  p.arrange = true;
  auto f = dir.getChildFile("roundtrip.mid");
  check(p.exportMidi(f) && p.importMidi(f) &&
            p.clips.back().notes.size() == p.clips[0].notes.size() + p.clips[22].notes.size(),
        "MIDI I/O");
  MemoryBlock blob;
  p.getStateInformation(blob);
  p.factory(0);
  p.song.clear();
  p.setStateInformation(blob.getData(), int(blob.getSize()));
  check(p.kit == 2 && p.mix[0].p[Tune] == 3 && p.song.size() == 2 && p.map[77] == 18 &&
            p.clips.size() == 157,
        "state");
  p.arrange = false;
  p.pattern = 10;
  p.tempo = 175;
  for (int k = 0; k < 4; k++) {
    p.factory(k);
    p.beat = 0;
    p.play = true;
    auto file = dir.getChildFile("mix" + String(k) + ".wav");
    file.deleteFile();
    std::unique_ptr<AudioFormatWriter> w(
        WavAudioFormat().createWriterFor(file.createOutputStream().release(), 48000, 2, 16, {}, 0));
    auto start = Time::getMillisecondCounterHiRes();
    float peak = 0;
    double rms = 0;
    for (int i = 0; i < 375; i++) {
      run(-1, 0);
      peak = jmax(peak, b.getMagnitude(0, 512));
      rms += b.getRMSLevel(0, 0, 512);
      w->writeFromAudioSampleBuffer(b, 0, 512);
    }
    printf("Preset %d peak %.3f rms %.4f time %.2f ms per 4 s\n", k, peak, rms / 375,
           Time::getMillisecondCounterHiRes() - start);
    check(peak < 1 && rms > 1, "factory render");
  }
  p.play = false;
  p.factory(0);
  auto sf = dir.getChildFile("demo.sfz");
  sf.replaceWithText("<group> key=38\n<region> lovel=1 hivel=70 sample=bank/2-0-0.flac\n<region> "
                     "lovel=71 hivel=127 sample=bank/2-4-0.flac\n");
  check(p.sfz(sf) == 2, "SFZ velocity zones");
  check(p.addFile(dir.getChildFile("mix0.wav"), 2, true, true), "WAV layer");
  {
    auto file = dir.getChildFile("demo.ogg");
    file.deleteFile();
    std::unique_ptr<AudioFormatWriter> writer(OggVorbisAudioFormat().createWriterFor(
        file.createOutputStream().release(), 48000, 2, 16, {}, 3));
    if (writer)
      writer->writeFromAudioSampleBuffer(b, 0, 512);
  }
  check(p.addFile(dir.getChildFile("demo.ogg"), 4, false, true), "OGG import");
  auto folder = dir.getChildFile("portable");
  folder.createDirectory();
  auto x = p.state(folder);
  p.factory(0);
  check(x && p.recall(*x, folder) && p.zones[2].size() == 3 && p.zones[4].size() == 1, "portable kit");
  p.factory(0);
  p.mapping(0);
  p.human = .04f;
  auto grooves = dir.getChildFile("Grooves");
  grooves.createDirectory();
  bool ok = true;
  for (int i = 0; i < 120; i++) {
    p.pattern = i;
    ok &= p.exportMidi(grooves.getChildFile(String(i + 1).paddedLeft('0', 3) + ".mid"));
  }
  check(ok, "export 120 MIDI clips");
  p.pattern = 0;
  Editor ui(p);
  auto &rack = ui.view;
  for (int page : {0, 1}) {
    rack.tab = page;
    rack.refresh();
    int rotary = 0, vertical = 0;
    for (auto *item : rack.items)
      if (auto *s = dynamic_cast<Slider *>(item)) {
        bool f = s->getSliderStyle() == Slider::LinearVertical;
        if (f)
          vertical++;
        else if (s->isRotary())
          rotary++;
        auto old = s->getValue();
        auto str = s->getTextFromValue(old);
        check(std::abs(s->getValueFromText(str) - old) < .001, "numeric round trip");
        check(s->getValueFromText("nonsense") == old, "invalid input rejected");
        check(s->getValueFromText("999999") <= s->getMaximum(), "input range");
        check(s->isDoubleClickReturnEnabled() && s->getDoubleClickReturnValue() >= s->getMinimum() &&
                  s->getDoubleClickReturnValue() <= s->getMaximum(),
              "reset range");
        if (s->getProperties().contains("strip")) {
          int strip = int(s->getProperties()["strip"]);
          s->setValue(s->getValueFromText("-7.5 dB"), sendNotificationSync);
          check(p.mix[strip].p[Gain] == -7.5f, "direct gain entry");
          s->setValue(old, sendNotificationSync);
        }
      }
    check(rotary == (page ? 7 : 8) && vertical == (page ? 8 : 0), "rotary and fader count");
  }
  rack.tab = 0;
  rack.refresh();
  check(SuiteChecks::themes(ui, dir, "KingKDrums"), "six kit themes");
  dir.getChildFile("mixer").createDirectory();
  rack.tab = 1;
  rack.refresh();
  check(SuiteChecks::themes(ui, dir.getChildFile("mixer"), "KingKDrums"), "six mixer themes");
  {
    auto &view = ui.view;
    auto &box = view.mainTempo;
    KeyPress space(KeyPress::spaceKey);
    p.follow = p.play = false;
    p.tempo = 165;
    check(!view.handleSpace(space, &box.field) && !p.play, "no preview while typing");
    check(view.handleSpace(space, &view) && p.play, "space starts focused preview");
    view.handleSpace(space, &view);
    check(p.play, "space autorepeat suppressed");
    view.spaceDown = false;
    check(view.handleSpace(space, &view) && !p.play, "space stops preview");
    view.spaceDown = false;
    auto enter = [&](String s) {
      box.field.setText(s, false);
      box.dirty = true;
      box.commit();
    };
    enter("201.25");
    check(p.tempo == 201.25f, "direct BPM");
    box.adjust(1, false);
    check(p.tempo == 202.25f, "plus one");
    box.adjust(-1, true);
    check(p.tempo == 192.25f, "minus ten");
    box.adjust(-1, false);
    box.adjust(1, true);
    check(p.tempo == 201.25f, "minus one and plus ten");
    enter("0");
    check(p.tempo == 40, "min BPM");
    enter("999");
    check(p.tempo == 300, "max BPM");
    enter("");
    enter("1.2.3");
    check(p.tempo == 300, "invalid BPM rejected");
    enter("120");
    p.pattern = 0;
    p.arrange = false;
    p.silence();
    p.beat = 0;
    p.play = true;
    Clip original = p.clips[0];
    p.clips[0].notes = {{0, 38, 120}, {.125, 38, 120}, {.25, 38, 120}};
    int before = p.rr[2][2];
    for (int k = 0; k < 3; k++)
      run(-1, 0);
    double cursor = p.beat;
    enter("180");
    check(p.play && p.beat == cursor && p.rr[2][2] == before + 1, "tempo edit preserves playhead");
    for (int k = 0; k < 6; k++)
      run(-1, 0);
    check(p.rr[2][2] == before + 3 && std::abs(p.beat - .256) < 1e-8,
          "tempo edit triggers each event once");
    p.beat = 0;
    p.tempo = 120;
    p.clips[0].notes = {{512. / 24000, 38, 120}};
    before = p.rr[2][2];
    run(-1, 0);
    box.adjust(1, true);
    run(-1, 0);
    run(-1, 0);
    check(p.rr[2][2] == before + 1, "tempo edit on block boundary");
    p.clips[0] = original;
    p.play = false;
    p.silence();
    struct TestHost final : AudioPlayHead {
      PositionInfo pos;
      Optional<PositionInfo> getPosition() const override { return pos; }
    } host;
    p.setPlayHead(&host);
    host.pos.setBpm(93.5);
    host.pos.setIsPlaying(true);
    host.pos.setPpqPosition(2.);
    p.beat = 0;
    p.play = true;
    run(-1, 0);
    check(std::abs(p.beat - 130. * 512 / (60 * 48000)) < 1.e-8, "independent preview");
    p.follow = true;
    p.play = false;
    run(-1, 0);
    view.updateTempo();
    check(std::abs(p.beat - (2. + 93.5 * 512 / (60 * 48000))) < 1.e-8 && box.field.getText() == "93.5",
          "DAW tempo and PPQ");
    box.adjust(-1, true);
    check(!view.handleSpace(space, &view) && p.tempo == 130 && !p.play,
          "DAW owns transport and local BPM protected");
    host.pos.setBpm(215.);
    host.pos.setPpqPosition(4.);
    run(-1, 0);
    check(std::abs(p.beat - (4. + 215. * 512 / (60 * 48000))) < 1.e-8, "host tempo change");
    host.pos.setIsPlaying(false);
    host.pos.setPpqPosition(0.);
    p.silence();
    run(-1, 0);
    check(p.beat == 0 && b.getMagnitude(0, 512) == 0, "host stop");
    auto preset = p.state();
    p.follow = false;
    p.tempo = 99;
    check(p.recall(*preset) && p.follow && p.tempo == 130, "kit tempo and sync recall");
    MemoryBlock saved;
    p.getStateInformation(saved);
    p.follow = false;
    p.tempo = 99;
    p.setStateInformation(saved.getData(), (int)saved.getSize());
    check(p.tempo == 130 && p.follow && !p.play, "project tempo and sync recall");
    p.setPlayHead(nullptr);
    p.follow = false;
    p.tempo = 165;
    view.updateTempo();
  }

  for (int i = 0; i < 7; i++) {
    ui.view.tab = i;
    ui.view.refresh();
    auto im = ui.createComponentSnapshot(ui.getLocalBounds());
    FileOutputStream stream(dir.getChildFile("view" + String(i) + ".png"));
    stream.setPosition(0);
    stream.truncate();
    check(PNGImageFormat().writeImageToStream(im, stream), "snapshot " + String(i));
  }
  {
    ui.view.tab = 0;
    ui.view.refresh();
    p.follow = p.play = false;
    p.factory(0);
    p.mapping(0);
    p.human = 0;
    p.prepareToPlay(48000, 512);
    p.outputs(false);
    auto tmp = dir.getNonexistentChildFile("Review04", "", false);
    tmp.createDirectory();
    auto sample = tmp.getChildFile("Metal");
    auto kick = sample.getChildFile("Kick");
    kick.createDirectory();
    for (int i = 0; i < 4; i++) {
      auto f = kick.getChildFile("Kick_Vel0" + String(1 + i / 2) + "_RR0" + String(1 + i % 2) + ".wav");
      dir.getChildFile("mix" + String(i) + ".wav").copyFileTo(f);
    }
    auto source = dir.getChildFile("mix1.wav");
    for (auto path : {"Snare/Rimshot/Hard.wav", "HiHat/Pedal/pedal.wav", "Toms/Floor/Floor.wav",
                      "Percussion/Cowbell.wav", "Overheads/Kick.wav", "Room/Kick.wav"}) {
      auto f = sample.getChildFile(path);
      f.getParentDirectory().createDirectory();
      source.copyFileTo(f);
    }
    auto rows = scanFolder(sample);
    check(rows.size() == 10 && rows.front().id == 0 && rows[0].high == 63 && rows[2].low == 64 &&
              rows[3].high == 127,
          "Nested kit and velocity partitions");
    ui.wizard.show(rows);
    auto snapshot = [&](String name) {
      FileOutputStream file(dir.getChildFile(name + ".png"));
      file.setPosition(0);
      file.truncate();
      PNGImageFormat().writeImageToStream(ui.createComponentSnapshot(ui.getLocalBounds()), file);
    };
    snapshot("Review");
    ui.wizard.commit(false);
    check(p.zones[0].size() == 6 && p.zones[23].size() == 1 && p.zones[12].size() == 1 &&
              p.zones[3].size() == 1 && p.zones[8].size() == 1,
          "Reviewed mapping with close, room and overhead");
    p.silence();
    run(36, 1);
    auto a = p.voices[0].sample;
    p.silence();
    run(36, 1);
    check(a && a != p.voices[0].sample, "Imported velocity 1 alternate takes");
    p.silence();
    run(36, 127);
    check(p.voices[0].sample && p.voices[0].sample->file.getFileName().contains("Vel02"),
          "Velocity 127 high layer");
    auto archive = tmp.getChildFile("Source.zip");
    {
      ZipFile::Builder builder;
      for (auto &r : rows)
        builder.addFile(r.file, 2, r.file.getRelativePathFrom(sample));
      FileOutputStream stream(archive);
      stream.setPosition(0);
      stream.truncate();
      builder.writeToStream(stream, nullptr);
    }
    MemoryBlock before, after;
    archive.loadFileAsData(before);
    auto unzipped = unpack(archive);
    archive.loadFileAsData(after);
    check(unzipped.isDirectory() && before == after && p.applyPlan(scanFolder(unzipped)) == 10,
          "ZIP import and immutable source");
    auto portable = tmp.getChildFile("Portable");
    portable.createDirectory();
    auto portableKit = p.state(portable);
    check(portableKit && p.recall(*portableKit, portable) && p.zones[0].size() == 6,
          "Portable references");
    auto absent = p.zones[0][0].sound->file;
    auto location = tmp.getChildFile("New location");
    location.createDirectory();
    auto moved = location.getChildFile(absent.getFileName());
    auto saved = p.state();
    check(absent.moveFileTo(moved) && p.recall(*saved) && p.missing.size() == 1 &&
              p.relink(location) == 1 && p.missing.isEmpty(),
          "Missing retained and relinked");
    auto instructions = p.sfzPlan(sf);
    check(instructions.size() == 2 && p.applyPlan(instructions) == 2 && p.zones[2].size() == 2,
          "Reviewed SFZ retains velocity mapping");
    p.mapping(6);
    check(p.map[36] == 0 && p.map[38] == 2 && p.map[42] == 5, "Slate GM subset");
    p.mapping(0);
    p.listen(source);
    p.silence();
    float audible = 0;
    for (int j = 0; j < 80; j++)
      audible = jmax(audible, run(-1, 0));
    check(audible > .0001f, "Stereo audition PCM");
    p.audition.reset();
    p.factory(0);
    p.outputs(true);
    p.enableAllBuses();
    p.prepareToPlay(48000, 512);
    Buf channels(26, 512);
    for (auto [key, target] :
         std::map<int, int>{{36, 1}, {38, 2}, {48, 3}, {42, 4}, {49, 5}, {51, 8}, {52, 9}}) {
      p.silence();
      m.clear();
      m.addEvent(MidiMessage::noteOn(10, key, uint8(122)), 0);
      float levels[13]{};
      for (int step04 = 0; step04 < 20; step04++) {
        p.processBlock(channels, m);
        for (int i = 0; i < 13; i++)
          levels[i] = jmax(levels[i], channels.getMagnitude(i * 2, 0, 512));
      }
      bool isolated = levels[target] > .00001f;
      for (int j = 0; j < 13; j++)
        if (j != target && j != 6 && j != 7 && levels[j] > 1.e-7f)
          isolated = false;
      check(isolated, "Discrete output " + String(target) + " peak " + String(levels[target], 6) +
                          " room " + String(levels[6], 6) + " OH " + String(levels[7], 6));
    }
    p.groups = 1;
    p.mix[2].group = 24;
    p.mix[24].bus = 11;
    p.silence();
    m.addEvent(MidiMessage::noteOn(10, 38, uint8(120)), 0);
    p.processBlock(channels, m);
    check(channels.getMagnitude(22, 0, 512) > .0001 && channels.getMagnitude(4, 0, 512) == 0,
          "User bus replaces direct path");
    p.outputs(false);
    p.silence();
    m.addEvent(MidiMessage::noteOn(10, 38, uint8(120)), 0);
    p.processBlock(channels, m);
    check(channels.getMagnitude(0, 0, 512) > .0001 && channels.getMagnitude(22, 0, 512) == 0,
          "Stereo mode collapses active buses");
    ui.console.pull();
    ui.shelf.go(-1);
    snapshot("Console");
  }
  {
    p.factory(0);
    p.arrange = false;
    p.mapping(0);
    p.human = .04f;
    p.follow = false;
    p.play = false;
    p.outputs(false);
    for (int j = 1; j < 13; j++)
      p.getBus(false, j)->enable(false);
    ui.view.tab = 2;
    ui.view.refresh();
    auto &lab = ui.view.lab;
    lab.choose(151);
    lab.seed.setValue(8267, sendNotificationSync);
    auto musical = dir.getChildFile("Natural.mid");
    auto variation = dir.getChildFile("Variation.mid");
    p.exportMidi(musical);
    auto draw = [&](String s) {
      FileOutputStream fo(dir.getChildFile(s + ".png"));
      fo.setPosition(0);
      fo.truncate();
      PNGImageFormat().writeImageToStream(ui.createComponentSnapshot(ui.getLocalBounds()), fo);
    };
    draw("Groove05");
    p.pads[28] = 19;
    p.keyboard = true;
    p.padStrength = 90;
    auto saved = p.state();
    auto capture05 = [&]() {
      p.prepareToPlay(48000, 512);
      p.beat = 0;
      p.play = true;
      Buf mix(2, 512 * 320);
      for (int i = 0; i < 320; i++) {
        run(-1, 0);
        for (int c = 0; c < 2; c++)
          mix.copyFrom(c, i * 512, b, c, 0, 512);
      }
      p.play = false;
      return mix;
    };
    auto original = capture05();
    p.recall(*saved);
    auto repeated = capture05();
    p.exportMidi(variation);
    auto equal = [](Buf &a, Buf &b) {
      for (int c = 0; c < 2; c++)
        if (memcmp(a.getReadPointer(c), b.getReadPointer(c), size_t(a.getNumSamples()) * sizeof(float)))
          return false;
      return true;
    };
    p.reset();
    p.play = true;
    run(-1, 0);
    check(!memcmp(original.getReadPointer(0), b.getReadPointer(0), 512 * sizeof(float)),
          "Reset reproduces initial groove buffer");
    p.play = false;
    check(original.getMagnitude(0, original.getNumSamples()) > .01 && equal(original, repeated) &&
              musical.hasIdenticalContentTo(variation),
          "Sample-identical seeded performance and MIDI after reload");
    {
      auto output = dir.getChildFile("Natural.wav").createOutputStream();
      if (output) {
        output->setPosition(0);
        output->truncate();
        std::unique_ptr<AudioFormatWriter> wr(
            WavAudioFormat().createWriterFor(output.get(), 48000, 2, 16, {}, 0));
        if (wr) {
          output.release();
          wr->writeFromAudioSampleBuffer(original, 0, original.getNumSamples());
        }
      }
    }
    p.feel.seed++;
    auto other = capture05();
    p.exportMidi(variation);
    check(!equal(original, other) && !musical.hasIdenticalContentTo(variation),
          "Different seed changes feel");
    check(p.pads[28] == 19 && p.padStrength == 90, "Numpad reassignment and velocity saved");
    auto event05 = [&](int x, int y, int mod) {
      return MouseEvent(Desktop::getInstance().getMainMouseSource(), Point<float>(float(x), float(y)),
                        ModifierKeys(mod), 1, 0, 0, 0, 0, &lab, &lab, Time::getCurrentTime(),
                        Point<float>(x, y), Time::getCurrentTime(), 1, false);
    };
    auto n = lab.clip().notes.size();
    lab.mouseDown(event05(113, 111, ModifierKeys::leftButtonModifier));
    lab.mouseDrag(event05(209, 111, ModifierKeys::leftButtonModifier));
    check(lab.clip().notes.size() == n + 4, "Grid continuous drag paint");
    lab.mouseDown(event05(113, 111, ModifierKeys::rightButtonModifier));
    check(lab.clip().notes.size() == n + 3, "Secondary erase");
    lab.undo(false);
    check(lab.clip().notes.size() == n + 4, "Grid undo");
    lab.undo(true);
    check(lab.clip().notes.size() == n + 3, "Grid redo");
    lab.mouseDown(event05(113, 71, ModifierKeys::leftButtonModifier));
    lab.mouseDrag(event05(225, 71, ModifierKeys::leftButtonModifier));
    check(p.length() == 1, "Loop ruler range");
    lab.buttons[10].onClick();
    p.silence();
    p.preview = -1;
    p.beat = 0;
    ui.console.rec05.onClick();
    n = lab.clip().notes.size();
    check(!ui.keyPressed(KeyPress('Z'), &lab.search) &&
              !ui.keyPressed(KeyPress('Q'), &ui.view.mainTempo.field),
          "Performance excluded while editing");
    bool pair =
        ui.keyPressed(KeyPress('Z'), &ui.view) && ui.keyPressed(KeyPress(KeyPress::returnKey), &ui.view);
    float v = run(-1, 0);
    check(pair && v > .00001f && p.flash[0] > .5f && p.flash[19] > .5f &&
              lab.clip().notes.size() == n + 2,
          "Simultaneous keyboard and remapped pad PCM + recording");
    ui.console.rec05.onClick();
    ui.down.clear();
    ui.view.tab = 6;
    ui.view.refresh();
    draw("Pads05");
    p.pads[28] = 18;
    p.keyboard = false;
    ui.view.switchKit(2, {}, true);
    check(p.kit == 2 && p.preview == 2 && ui.view.signature() == ui.view.cleanKit,
          "Kit recovery save, switch and audition");
    ui.view.tab = 2;
    ui.view.refresh();
    lab.choose(122);
    lab.search.setText("Metalcore", false);
    lab.filter();
    check(lab.list.getNumItems() == 6, "Filtered groove lookup");
    lab.choose(126);
    lab.buttons[1].onClick();
    check(p.pattern == 127, "Next selected filtered groove");
    lab.buttons[5].onClick();
    lab.choose(128);
    lab.buttons[6].onClick();
    check(lab.clip().notes.size() == p.clips[127].notes.size(), "Copy and paste groove");
    auto length = lab.clip().length;
    lab.size.setValue(4, sendNotificationSync);
    check(lab.clip().length == 4, "Pattern length");
    lab.undo(false);
    check(lab.clip().length == length, "Restore edited length");
    p.play = false;
    p.preview = -1;
  }
  if (SystemStats::getEnvironmentVariable("KKD_AUDIO_CHECK", "") == "1") {
    struct Probe : AudioIODeviceCallback {
      Engine &e;
      std::atomic<float> peak{};
      std::atomic<int> callbacks{};
      Probe(Engine &d) : e(d) {}
      void audioDeviceAboutToStart(AudioIODevice *d) override {
        e.prepareToPlay(d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples());
        e.preview = 2;
      }
      void audioDeviceStopped() override { e.releaseResources(); }
      void audioDeviceIOCallbackWithContext(const float *const *, int, float *const *out, int no, int n,
                                            const AudioIODeviceCallbackContext &) override {
        if (no != 2)
          return;
        Buf live(out, no, n);
        MidiBuffer mb;
        e.processBlock(live, mb);
        live.applyGain(.035f);
        peak = jmax(peak.load(), live.getMagnitude(0, n));
        callbacks++;
      }
    } probe(p);
    p.enableAllBuses();
    for (int j = 1; j < 13; j++)
      p.getBus(false, j)->enable(false);
    p.factory(0);
    p.outputs(false);
    p.play = false;
    AudioDeviceManager manager;
    auto error = manager.initialise(0, 2, nullptr, true);
    if (auto *dev = manager.getCurrentAudioDevice()) {
      manager.addAudioCallback(&probe);
      Thread::sleep(650);
      manager.removeAudioCallback(&probe);
      printf("Device %s callbacks %d peak %.6f\n", dev->getName().toRawUTF8(), probe.callbacks.load(),
             probe.peak.load());
    }
    check(error.isEmpty() && probe.peak > 0, "Live Windows stereo output " + error);
    manager.closeAudioDevice();
  }
  printf("Failures %d\n", errors);
  return errors;
}
#endif
