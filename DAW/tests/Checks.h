#pragma once
#include "../Source/Desk.h"
namespace kks {
inline int hostCheck() {
  auto dir = File::getCurrentWorkingDirectory().getChildFile("Verification");
  dir.createDirectory();
  auto log = dir.getChildFile("host.txt");
  log.replaceWithText("");
  auto print = [&](String msg) { log.appendText(msg + "\n"); };
  int errors = 0;
  for (auto name : {"KingKVox", "KingKGuitar", "KingKDrums"}) {
    auto f = standard(name);
    print(f.getFullPathName());
    auto fx = std::make_shared<Slot>();
    fx->desc = description(f);
    if (!fx->load(48000)) {
      print(fx->error);
      errors++;
      continue;
    }
    print(fx->desc.createIdentifierString());
    print(fx->desc.name + " " + fx->desc.version + " " +
          String(fx->desc.isInstrument ? "instrument" : "effect"));
    if (fx->desc.isInstrument) {
      bool ok = fx->split();
      print("split " + String(int(ok)));
      if (!ok)
        errors++;
      fx->plugin->prepareToPlay(48000, 512);
    }
    fx->save();
    print("State " + String(int(fx->state.getSize())) + " bytes. Outputs " +
          String(fx->plugin->getTotalNumOutputChannels()));
    auto *p = fx->plugin.get();
    if (!fx->state.getSize())
      errors++;
    else
      p->setStateInformation(fx->state.getData(), int(fx->state.getSize()));
    auto probeStorage=std::make_unique<Desk>(false);
    auto& probe=*probeStorage;
    probe.openEditor(fx);
    bool shown = !probe.editors.empty();
    if (!shown)
      errors++;
    if (shown) {
      auto &internal = *probe.editors.back();
      internal.minimise();
      bool ok = internal.mini;
      internal.show();
      internal.maximize();
      ok &= internal.maxim;
      internal.maximize();
      internal.hide();
      probe.openEditor(fx);
      ok &= internal.isVisible() && probe.editors.size() == 1 &&
            internal.getParentComponent() == &probe.workspace;
      if (!ok)
        errors++;
      print(ok ? "PASS internal editor minimize, maximize and reopen" : "FAIL editor lifecycle");
      auto *ed = probe.editors.back()->viewer.getViewedComponent();
      if(SystemStats::getEnvironmentVariable("KKS_NO_CAPTURE","")!="1"){
      auto im = ed->createComponentSnapshot(ed->getLocalBounds());
      FileOutputStream out(dir.getChildFile(String(name) + ".png"));
      out.setPosition(0);
      out.truncate();
      PNGImageFormat().writeImageToStream(im, out);
      }
      probe.closeEditors();
    }
    Buffer b(jmax(2, p->getTotalNumOutputChannels()), 512);
    MidiBuffer m;
    float peak = 0, aux = 0, delta = 0;
    for (int k = 0; k < 72; k++) {
      b.clear();
      m.clear();
      fx->clock.update(k * 512 / 48000., 48000, 120, true);
      if (fx->desc.isInstrument) {
        if (k == 1)
          m.addEvent(MidiMessage::noteOn(1, 36, uint8(110)), 23);
      } else
        for (int j = 0; j < 512; j++)
          for (int c = 0; c < 2; c++)
            b.setSample(c, j, .12f * std::sin(float((k * 512 + j) * .021)));
      p->processBlock(b, m);
      if (!fx->desc.isInstrument)
        for (int j = 0; j < 512; j++)
          delta =
              jmax(delta, std::abs(b.getSample(0, j) - .12f * std::sin(float((k * 512 + j) * .021))));
      peak = jmax(peak, b.getMagnitude(0, 512));
      if (b.getNumChannels() > 2)
        aux = jmax(aux, b.getMagnitude(2, 0, 512));
    }
    print("peak " + String(peak, 6) + " additional pair " + String(aux, 6));
    if (!fx->desc.isInstrument)
      print("Max output difference from dry " + String(delta, 7));
    if (suiteProbe) {
      auto verify = [&](bool ok, String text) {
        print(String(ok ? "PASS " : "FAIL ") + text);
        if (!ok)
          errors++;
      };
      verify(fx->desc.version == (String(name) == "KingKVox"      ? "0.5.1"
                                  : String(name) == "KingKGuitar" ? "0.2.1"
                                                                  : "1.0.4"),
             "polished VST3 version");
      if(String(name)=="KingKGuitar" && !StringBank::get(false).regions.empty()){
        AudioProcessorParameter* pitch=nullptr;
        for(auto param:p->getParameters())if(param->getName(80)=="Poly transpose")pitch=param;
        verify(pitch!=nullptr,"transpose parameter");
        AudioProcessorParameter* recall=nullptr;
        for(auto* param:p->getParameters())if(param->getName(80)=="Rig snapshot")recall=param;
        verify(recall&&recall->getNumSteps()==6,"five rig slots plus idle exposed by KKG");
        if(recall){
          kks::Rack original,after;original.slots.push_back(fx);fx->rigTriggers[149]=3;
          XmlElement saved("Rack");original.serialize(saved);after.restore(saved);
          verify(after.slots.size()==1&&after.slots.front()->rigTriggers[149]==3,"foot controller channel and snapshot recall");
          probe.song.lanes.emplace_back();probe.song.lanes.back().rack->slots.push_back(fx);
          probe.engine.resume();
          probe.engine.handleIncomingMidiMessage(nullptr,MidiMessage::controllerEvent(2,21,127));
          probe.engine.handleIncomingMidiMessage(nullptr,MidiMessage::controllerEvent(2,21,0));
          probe.pollBindings();
          verify(std::abs(recall->getValue()-.6f)<.01f,"short CC tap reaches hosted rig 3");
          recall->setValueNotifyingHost(0.f);
          probe.song.lanes.pop_back();fx->rigTriggers.clear();
        }
        if(pitch){
          Sound cfg;cfg.id=patchCount-3;cfg.metal=false;
          std::vector<float> dry;
          for(int semis:{0,-5,7}){
            pitch->setValueNotifyingHost((12+semis)/24.f);p->prepareToPlay(48000,512);
            Player player(cfg);float sum=0,difference=0;
            for(int m=0;m<48;m++){
              MidiBuffer notes,empty;
              if(m==0||m==24)for(int key:{40,47,52})notes.addEvent(MidiMessage::noteOn(1,key+(m?2:0),uint8(111)),0);
              if(m==20)for(int key:{40,47,52})notes.addEvent(MidiMessage::noteOff(1,key),0);
              AudioBuffer<float> out(2,512);out.clear();player.process(out,notes,512,48000);
              p->processBlock(out,empty);
              for(int j=0;j<512;j++){float v=out.getSample(0,j);sum+=std::abs(v);if(!semis)dry.push_back(v);else difference+=std::abs(v-dry[m*512+j]);}
            }
            verify(std::isfinite(sum)&&sum>.01f&&(!semis||difference>.01f),"recorded guitar chord / transpose "+String(semis));
          }
          pitch->setValueNotifyingHost(.5f);p->prepareToPlay(48000,512);
        }
      }
      auto snap = dir.getNonexistentChildFile(String(name), ".kks");
      Library media;
      Song test;
      Lane channel;
      channel.name = name;
      channel.rack->slots.push_back(fx);
      channel.rack->split = fx->desc.isInstrument;
      test.lanes.push_back(channel);
      if (!fx->desc.isInstrument) {
        int index = -1;
        String title;
        float target = 0;
        for (auto param : p->getParameters())
          if (param->isAutomatable() && !param->isDiscrete() && !param->isMetaParameter() &&
              param->getName(64).equalsIgnoreCase(String(name) == "KingKVox" ? "Output" : "Gain")) {
            index = param->getParameterIndex();
            title = param->getName(64);
            float old = param->getValue();
            param->beginChangeGesture();
            param->setValueNotifyingHost(old < .53f ? .63f : .37f);
            param->endChangeGesture();
            target = param->getValue();
            if (std::abs(target - old) > .03f)
              break;
            index = -1;
          }
        if (index < 0)
          for (auto param : p->getParameters())
            if (param->isAutomatable() && !param->isDiscrete()) {
              index = param->getParameterIndex();
              title = param->getName(64);
              float old = param->getValue();
              param->setValueNotifyingHost(old < .53f ? .63f : .37f);
              target = param->getValue();
              if (std::abs(target - old) > .03f)
                break;
              index = -1;
            }
        int band = -1;
        float bandValue = 0;
        if (fx->desc.name == "KingKVox")
          for (auto param : p->getParameters())
            if (param->getName(64) == "Band gain 1") {
              param->setValueNotifyingHost(.63f);
              band = param->getParameterIndex();
              bandValue = param->getValue();
              break;
            }
        Song back;
        bool ok = index >= 0 && media.save(test, snap) && media.load(snap, back) &&
                  back.lanes.size() == 1 && !back.lanes[0].rack->slots.empty();
        float value = -1;
        if (ok) {
          auto fresh = back.lanes[0].rack->slots[0];
          ok = fresh->load(48000);
          if (ok && index < fresh->plugin->getParameters().size()) {
            auto processor = fresh->plugin.get();
            float change = 0, maxOut = 0;
            for (int block = 0; block < 64; block++) {
              Buffer audio(2, 512);
              MidiBuffer input;
              for (int j = 0; j < 512; j++)
                for (int c = 0; c < 2; c++)
                  audio.setSample(c, j, .1f * std::sin(float((block * 512 + j) * .021)));
              fresh->clock.update(block * 512 / 48000., 48000, 120, true);
              processor->processBlock(audio, input);
              for (int j = 0; j < 512; j++) {
                float v = audio.getSample(0, j);
                change = jmax(change, std::abs(v - .1f * std::sin(float((block * 512 + j) * .021))));
                maxOut = jmax(maxOut, std::abs(v));
              }
            }
            verify(change > 1.e-5f && maxOut > 1.e-5f && std::isfinite(maxOut),
                   "recalled audio differs from dry / delta " + String(change, 6) + " peak " +
                       String(maxOut, 6));
            value = processor->getParameters()[index]->getValue();
            if (fx->desc.name == "KingKVox")
              verify(band >= 0 &&
                         std::abs(processor->getParameters()[band]->getValue() - bandValue) < .001f &&
                         bandValue > .6f,
                     "KKV Band gain 1 immediate-save recall");
          }
        }
        verify(ok && std::abs(value - target) < .001f, "fresh instance project recall " + title +
                                                           " set " + String(target, 5) + " read " +
                                                           String(value, 5));
      } else {
        // Exercise a non-default native strip parameter in an isolated instance.
        fx->save();
        auto head = AudioProcessor::getXmlFromBinary(fx->state.getData(), int(fx->state.getSize()));
        auto comp = head ? head->getChildByName("IComponent") : nullptr;
        MemoryBlock data;
        if (comp && data.fromBase64Encoding(comp->getAllSubText()) && data.getSize() > 9) {
          auto doc = AudioProcessor::getXmlFromBinary(data.getData(), int(data.getSize()));
          auto bytes = ByteOrder::littleEndianInt(static_cast<const char *>(data.getData()) + 4) + 9u;
          if (doc && bytes <= data.getSize()) {
            for (auto *strip : doc->getChildWithTagNameIterator("strip"))
              if (strip->getIntAttribute("id") == 0)
                strip->setAttribute("p0", -5.5);
            MemoryBlock next;
            AudioProcessor::copyXmlToBinary(*doc, next);
            next.append(static_cast<const char *>(data.getData()) + bytes, data.getSize() - bytes);
            comp->deleteAllChildElements();
            comp->addTextElement(next.toBase64Encoding());
            MemoryBlock edited;
            AudioProcessor::copyXmlToBinary(*head, edited);
            p->setStateInformation(edited.getData(), int(edited.getSize()));
          }
        }
        Song back;
        bool ok = media.save(test, snap) && media.load(snap, back) && back.lanes.size() == 1 &&
                  !back.lanes.front().rack->slots.empty();
        if (ok) {
          auto fresh = back.lanes.front().rack->slots.front();
          // Enabling VST buses alone does not switch KKD's internal stereo-only
          // mode. Use the same routing setup as Split to Mixer.
          ok = fresh->load(48000, true) && fresh->split();
          if (ok) {
            fresh->plugin->prepareToPlay(48000,512);
            fresh->save();
            auto h =
                AudioProcessor::getXmlFromBinary(fresh->state.getData(), int(fresh->state.getSize()));
            MemoryBlock raw;
            auto node = h ? h->getChildByName("IComponent") : nullptr;
            if (node)
              raw.fromBase64Encoding(node->getAllSubText());
            auto xml = raw.getSize()
                           ? AudioProcessor::getXmlFromBinary(raw.getData(), int(raw.getSize()))
                           : nullptr;
            bool gainRestored = false;
            if (xml)
              for (auto strip : xml->getChildWithTagNameIterator("strip"))
                if (strip->getIntAttribute("id") == 0)
                  gainRestored = std::abs(strip->getDoubleAttribute("p0") + 5.5) < .001;
            verify(gainRestored, "KKD kick gain restored at -5.5 dB");
            int mapped = 0;
            int routes[] = {1, 1, 2, 2, 2, 4, 4, 4, 4, 3, 3, 3, 3, 3, 5, 5, 8, 8, 9, 9};
            if (xml)
              for (auto strip : xml->getChildWithTagNameIterator("strip")) {
                int id = strip->getIntAttribute("id", -1);
                if (isPositiveAndBelow(id, 20) && strip->getIntAttribute("bus") == routes[id])
                  mapped++;
              }
            verify(mapped == 20, "drum strip output parameters restored " + String(mapped) + "/20");
            auto *drum = fresh->plugin.get();
            verify(drum->getTotalNumOutputChannels() == 26, "restored 13 stereo output pairs");
            const size_t componentBytes = raw.getSize() >= 9
                ? ByteOrder::littleEndianInt(static_cast<const char *>(raw.getData()) + 4) + size_t(9)
                : 0;
            const bool routeFixture = xml && h && node && componentBytes > 0 &&
                                      componentBytes <= raw.getSize();
            verify(routeFixture, "KKD sample-offset state fixture");
            if (routeFixture && drum->getTotalNumOutputChannels() == 26) {
              Session bank;
              auto pat = bank.addPattern("Offset probes", 64);
              ValueTree channels("Channels"), ch("Channel");
              pat.addChild(channels, -1, nullptr);
              channels.addChild(ch, -1, nullptr);
              ch.setProperty("instrument",back.lanes[0].rack->id,nullptr);
              const int notes[] = {36, 36, 38, 50, 42, 49, 36, 38, 51, 52};
              back.bpm = 120;
              back.patterns = bank.root.getChildWithName("Patterns");
              back.lanes[0].pattern = pat["id"].toString();
              back.lanes[0].trim = 5.0;
              Lane returnBus;
              returnBus.kind = "bus";
              for (int i = 0; i < 10; i++)
                bank.addNote(ch, notes[i], (i * 24000 + 177.) / 24000., .1, 113);
              for (int pair = 1; pair <= 12; ++pair) {
                Lane rtn;
                rtn.kind = "return";
                rtn.parent = back.lanes[0].rack->id;
                // Keep returns out of the host strip meter for this probe.
                rtn.bus = returnBus.rack->id;
                rtn.pair = pair;
                back.lanes.push_back(rtn);
              }
              back.lanes.push_back(returnBus);
              MixGraph graph;
              graph.build(back, media);
              Buffer out(2, 512);
              for (int i = 0; i < 10; i++) {
                // Put the direct and mic strips together on exactly one pair.
                // This proves timing independently of the factory mic allocation.
                for (auto *strip : xml->getChildWithTagNameIterator("strip")) {
                  strip->setAttribute("bus", i);
                  strip->setAttribute("group", -1);
                }
                MemoryBlock component, edited;
                AudioProcessor::copyXmlToBinary(*xml, component);
                component.append(static_cast<const char *>(raw.getData()) + componentBytes,
                                 raw.getSize() - componentBytes);
                node->deleteAllChildElements();
                node->addTextElement(component.toBase64Encoding());
                AudioProcessor::copyXmlToBinary(*h, edited);
                drum->setStateInformation(edited.getData(), int(edited.getSize()));
                graph.reset = true;
                float before = 0, after = 0, other = 0, master = 0;
                int onset = -1;
                for (int k = 0; k < 46; k++) {
                  graph.render(out, (i * 24000 + k * 512) / 48000., 48000, 120, 512, true, -1, nullptr,
                               nullptr, false);
                  auto &audio = graph.channels[i]->work;
                  for (int pair = 0; pair <= 12; ++pair)
                    if (pair != i) {
                      auto &otherPair = graph.channels[pair]->work;
                      for (int c = 0; c < 2; ++c)
                        other = jmax(other, otherPair.getMagnitude(c, 0, 512));
                    }
                  master = jmax(master, out.getMagnitude(0, 512));
                  if (k == 0)
                    before = jmax(audio.getMagnitude(0, 0, 177), audio.getMagnitude(1, 0, 177));
                  after = jmax(after, audio.getMagnitude(0, 0, 512), audio.getMagnitude(1, 0, 512));
                  if (onset < 0)
                    for (int j = 0; j < 512; j++)
                      if (std::abs(audio.getSample(0, j)) + std::abs(audio.getSample(1, j)) > 1e-6f) {
                        onset = k * 512 + j;
                        break;
                      }
                }
                verify(before < 1.e-6f && onset >= 177 && onset < 512 && after > .00001f && master > .00001f,
                       "MIDI " + String(notes[i]) + " pair " + String(i) + " scheduled 177 first " +
                           String(onset) + " peak " + String(after, 6));
                verify(other < 1.e-6f, "Pair " + String(i) + " isolated, other pairs peak " + String(other, 6));
              }
            }
          }
        }
        verify(ok, "drum session reinstantiation");
      }
    }
    if (!(peak > .0001f && peak < 20.f) || (fx->desc.isInstrument && aux < .00001f))
      errors++;
  }
  {
    Desk ui(false);
    auto d = isolate(standard("KingKDrums"));
    print("Scanner " + d.name);
    if (!d.isInstrument)
      errors++;
    else {
      ui.song.lanes.clear();
      ui.setMode(false);
      ui.insertFx(d);
      if (!ui.projectLoaded())
        errors++;
      else {
        // Use a compact, explicitly assigned parent bus for the split/export fixture.
        // The unassigned insertion path is covered by the KKD I/O check.
        if(ui.lane().hiddenInstrument){
          auto parent=ui.lane();parent.hiddenInstrument=false;
          ui.song.lanes.clear();ui.song.lanes.push_back(parent);
          ui.chosen=ui.bound=0;ui.masterSelected=false;ui.sync();
        }
        auto drumRow = ui.beat.channels().getChildWithProperty("instrument",ui.lane().rack->id);
        if(!drumRow.isValid()){print("FAIL missing instrument channel");return 1;}
        ui.beat.toggle(drumRow, 36, 0);
        ui.stamp(ui.beat.pattern, 0, 0);
        auto rack = ui.lane().rack;
        auto f = rack->slots.front();
        if(suiteProbe){
          Desk::DrumRoutes assign(ui,f);
          assign.boxes[1].setSelectedId(assign.boxes[0].getSelectedId(),sendNotificationSync);
          if(assign.confirm.isEnabled())errors++;
          assign.boxes[1].setSelectedId(3,sendNotificationSync);
          if(!assign.confirm.isEnabled())errors++;
          else assign.confirm.onClick();
        }else ui.splitDrums();
        ui.splitDrums();
        rack = ui.lane().rack;
        bool newKit = f->kit04 || rack->slots.front()->kit04;
        if (!rack->split || ui.song.lanes.size() != 13 ||
            ui.song.lanes[1].name != (newKit ? "Kick" : "Kick R") ||
            ui.song.lanes.back().name != (newKit ? "Group B" : "China"))
          errors++;
        else
          print("PASS Split Drum Outputs created 12 named returns plus main");
        if (suiteProbe) {
          auto splitFile = dir.getNonexistentChildFile("Split04", ".kks");
          ui.store(splitFile);
          Song loaded;
          if (!ui.lib.load(splitFile, loaded) || loaded.lanes.size() != 13)
            errors++;
          else {
            bool routes = true;
            for (int j = 1; j < 13; j++)
              routes &= loaded.lanes[j].pair == j &&
                        loaded.lanes[j].parent == loaded.lanes[0].rack->id &&
                        loaded.lanes[j].bus == loaded.lanes[0].rack->id;
            if (!routes)
              errors++;
            else
              print("PASS repeated split, return identities, parent bus routes and reopen");
          }
        }
        ui.song.lanes.resize(1);
        Lane aux;
        aux.name = "Kick";
        aux.parent = rack->id;
        aux.kind = "return";
        aux.pair = 1;
        Lane bus;
        bus.name = "Drum bus";
        bus.kind = "bus";
        aux.bus = bus.rack->id;
        ui.song.lanes.push_back(aux);
        ui.song.lanes.push_back(bus);
        auto folder = dir.getNonexistentChildFile("Drums", "");
        folder.createDirectory();
        auto file = folder.getChildFile("Test.kks");
        ui.store(file);
        ui.install(false, file);
        Export ex(ui.song, folder.getChildFile("WAV"), true, 48000, 24, .25);
        ex.startThread();
        ex.waitForThreadToExit(-1);
        print(ex.result);
        if (ui.song.lanes.size() != 3 || ex.progress < 1)
          errors++;
        for (auto name : {"00 Stereo mix", "02 Kick", "03 Drum bus"}) {
          Lane result;
          result.file = ex.dir.getChildFile(String(name) + ".wav");
          float v = ui.lib.read(result) ? result.data->getMagnitude(0, result.data->getNumSamples()) : 0;
          print(String(name) + " peak " + String(v, 5));
          if (v < .0001f)
            errors++;
        }
        if (suiteProbe) {
          Export twice(ui.song, folder.getChildFile("Repeat"), true, 48000, 24, .25);
          twice.run();
          bool same = twice.progress == 1;
          for (auto name : {"00 Stereo mix.wav", "02 Kick.wav", "03 Drum bus.wav"}) {
            Lane a, b;
            a.file = ex.dir.getChildFile(name);
            b.file = twice.dir.getChildFile(name);
            bool valid =
                ui.lib.read(a) && ui.lib.read(b) && a.data->getNumSamples() == b.data->getNumSamples();
            if (valid)
              for (int c = 0; c < 2; c++)
                valid &= !memcmp(a.data->getReadPointer(c), b.data->getReadPointer(c),
                                 sizeof(float) * a.data->getNumSamples());
            same &= valid;
          }
          if (!same)
            errors++;
          print(same ? "PASS identical repeated KKD mix, kick and bus PCM"
                     : "FAIL repeated KKD render differs");
        }
        ui.chosen = 0;
        ui.bind();
        ui.octave = 2;
        int key = ui.musical('Z');
        Buffer played(2, 512);
        float notePeak = 0;
        ui.pressNote(key);
        for (int i = 0; i < 24; i++) {
          ui.engine.audioDeviceIOCallbackWithContext(nullptr, 0, played.getArrayOfWritePointers(), 2,
                                                     512, {});
          notePeak = jmax(notePeak, played.getMagnitude(0, 512));
        }
        ui.releaseNote(key);
        ui.releaseKeys();
        print("Computer Z at octave 2 / KKD stopped transport peak " + String(notePeak, 6));
        if (key != 36 || notePeak < .0001f)
          errors++;
        auto id = ui.lane().rack->id;
        ui.openEditor(ui.lane().rack->slots.front());
        ui.requestRemoval(0, true);
        bool removed = ui.number(id) == 0 && ui.editors.empty() && ui.engine.midiTarget < 0 &&
                       ui.song.lanes.size() == 1;
        for (auto pat : ui.song.patterns)
          for (auto ch : pat.getChildWithName("Channels"))
            if (ch["instrument"].toString() == id)
              removed = false;
        ui.history(false);
        if (!removed || ui.song.lanes.size() != 3 || ui.number(id) != 1)
          errors++;
        else
          print("PASS instrument, editor, MIDI and return removal followed by undo");
      }
    }
  }
  print("Failures " + String(errors));
  return errors;
}
} // namespace kks
#pragma once
namespace kks {
inline int checks(String args) {
  auto path = File::getCurrentWorkingDirectory().getChildFile(
      args.contains("--devices") ? "Devices" : "Verification");
  path.createDirectory();
  String log;
  auto line = [&](String s) { log += s + "\n"; };
  int failures = 0;
  auto check = [&](bool ok, String test) {
    line((ok ? "PASS   " : "FAIL   ") + test);
    if (!ok)
      failures++;
  };
  if (args.contains("--devices")) {
    AudioDeviceManager manager;
    for (auto *t : manager.getAvailableDeviceTypes()) {
      t->scanForDevices();
      auto ins = t->getDeviceNames(true), outs = t->getDeviceNames(false);
      line(t->getTypeName() + " in " + ins.joinIntoString(", ") + " out " + outs.joinIntoString(", "));
      auto find = [](StringArray list) {
        for (auto d : list)
          if (d.containsIgnoreCase("Focusrite USB"))
            return d;
        return String();
      };
      String in = find(ins), out = find(outs);
      if (in.isEmpty() || out.isEmpty())
        continue;
      if (t->getTypeName() != "Windows Audio" && t->getTypeName() != "ASIO")
        continue;
      std::unique_ptr<AudioIODevice> d(t->createDevice(out, in));
      if (!d) {
        line("Unable to create device");
        continue;
      }
      line("Before open " + d->getLastError());
      BigInteger channels;
      channels.setBit(0);
      channels.setBit(1);
      auto rate = d->getCurrentSampleRate();
      auto frames = d->getDefaultBufferSize();
      auto error = d->open(channels, channels, rate > 0 ? rate : 44100, frames > 0 ? frames : 256);
      line("Device " + String(d->isOpen() ? "opened" : "failed") + " " + error + " " +
           String(d->getCurrentSampleRate()) + " Hz " + String(d->getCurrentBufferSizeSamples()) +
           " frames");
      line("Input " + d->getInputChannelNames().joinIntoString(", ") + " / Output " +
           d->getOutputChannelNames().joinIntoString(", "));
      line("Driver latency " + String(d->getInputLatencyInSamples()) + " in " +
           String(d->getOutputLatencyInSamples()) + " out");
      if (d->isOpen()) {
        Engine silent;
        silent.audioDeviceAboutToStart(d.get());
        d->start(&silent);
        Thread::sleep(300);
        line("Started with monitoring OFF " + String(int(d->isPlaying())));
        d->stop();
      }
      d->close();
      path.getChildFile("devices.txt").replaceWithText(log);
    }
    path.getChildFile("devices.txt").replaceWithText(log);
    return 0;
  }
  if (SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME", "").isEmpty())
    return 2;
  auto run = path.getNonexistentChildFile("Test", "");
  run.createDirectory();
  Library lib;
  Engine eng;
  auto block = [&](Buffer &in, Buffer &out, int n) {
    eng.audioDeviceIOCallbackWithContext(in.getArrayOfReadPointers(), in.getNumChannels(),
                                         out.getArrayOfWritePointers(), out.getNumChannels(), n, {});
  };
  Song empty;
  empty.master = 0;
  eng.publish(empty);
  Buffer in(2, 1024), out(2, 1024);
  for (int i = 0; i < 1024; i++) {
    in.setSample(0, i, .21f * std::sin(.03f * i));
    in.setSample(1, i, .37f * std::cos(.09f * i));
  }
  block(in, out, 1024);
  check(out.getMagnitude(0, 1024) == 0 && eng.inPeak > .2f, "input metered with silent monitor");
  eng.route(1, 0);
  eng.monitor = true;
  block(in, out, 256);
  check(std::abs(out.getSample(0, 0) - .37f) < 1.e-6 && out.getSample(1, 0) == out.getSample(0, 0),
        "mono input 2 to both outputs");
  eng.monitor = false;
  for (int hz : {44100, 48000, 96000})
    for (int size : {64, 256, 1024}) {
      for (int mode : {0, 1, 2}) {
        eng.publish(empty);
        eng.sr = hz;
        eng.route(1, mode);
        eng.seek(0);
        bool ok = eng.begin(run, "Synthetic", false, 0);
        for (int k = 0; k < 16; k++)
          block(in, out, size);
        auto takes = eng.finish(lib);
        Song s = empty;
        s.lanes = takes;
        ok &= takes.size() == (mode == 2 ? 2 : 1) && eng.drops == 0;
        for (size_t t = 0; t < takes.size(); ++t) {
          const auto &take = takes[t];
          const bool format = take.data && take.rate == hz && take.data->getNumSamples() == size * 16 &&
                              take.data->getNumChannels() == (mode == 1 ? 2 : 1);
          ok &= format;
          if (format)
            for (int c = 0; c < take.data->getNumChannels(); ++c)
              for (int j = 0; j < size * 16; ++j)
                ok &= std::abs(take.data->getSample(c, j) -
                               in.getSample(mode == 0 ? 1 : mode == 1 ? c : int(t), j % size)) < .00001f;
        }
        const auto label = String(hz) + " / " + String(size) + " / " +
                           StringArray{"mono", "stereo", "split"}[mode];
        check(ok, "WAV capture format and PCM " + label);
        const int bridge = roundToInt(hz * .003);
        float bridgeError = 0, steadyError = 0;
        if (ok) {
          if (mode == 2) {
            s.lanes[0].pan = -1;
            s.lanes[1].pan = 1;
          }
          eng.publish(s);
          eng.seek(0);
          const float previous[] = {eng.comparisonLast[0], eng.comparisonLast[1]};
          eng.play(true);
          for (int k = 0; k < 16; k++) {
            block(in, out, size);
            for (int c = 0; c < 2; c++)
              for (int j = 0; j < size; j++) {
                float expected = in.getSample(mode ? c : 1, j);
                const int frame = k * size + j;
                if (frame < bridge) {
                  const float u = float(bridge - frame) / bridge;
                  expected += u * u * (3 - 2 * u) * (previous[c] - expected);
                  bridgeError = jmax(bridgeError, std::abs(out.getSample(c, j) - expected));
                } else {
                  steadyError = jmax(steadyError, std::abs(out.getSample(c, j) - expected));
                }
              }
          }
        }
        check(ok && bridgeError < .00001f, "WAV playback transition " + label);
        check(ok && steadyError < .00001f, "WAV steady-state playback " + label);
      }
    }
  eng.sr = 48000;
  eng.seek(1);
  empty.bpm = 120;
  eng.publish(empty);
  eng.route(0, 0);
  eng.begin(run, "Count", true, 480);
  for (int i = 0; i < 96; i++)
    block(in, out, 1024);
  auto counted = eng.finish(lib);
  check(counted.size() == 1 && counted[0].data && counted[0].data->getNumSamples() == 2304 &&
            std::abs(counted[0].start - .99) < .0001,
        "four beat count-in and 480 frame offset");
  auto song = demo(lib);
  check(song.lanes.size() == 4 && song.end() == 20., "original four-track demo");
  if (song.lanes.size() != 4)
    return 3;
  song.lanes[0].mute = true;
  song.lanes[1].solo = true;
  song.lanes[1].gain = -6;
  song.lanes[2].start = 1.5;
  auto file = run.getChildFile("Recall.kks");
  Song back;
  bool saved = lib.save(song, file) && lib.save(song, file) && lib.load(file, back);
  check(saved && back.lanes.size() == 4 && back.lanes[0].mute && back.lanes[1].gain == -6 &&
            back.lanes[1].solo && back.lanes[2].start == 1.5 && back.loop && back.bpm == 96,
        "save and recall audio and mix");
  check(run.getChildFile("Backups").getNumberOfChildFiles(File::findFiles) == 1, "version backup");
  auto bad = run.getChildFile("Bad.kks");
  bad.replaceWithText("<KINGK_SESSION schema=\"99\"/>");
  check(!lib.load(bad, back) && back.lanes.size() == 4, "reject unknown schema without state loss");
  song.lanes[0].file = run.getChildFile("Missing.wav");
  lib.save(song, run.getChildFile("Missing.kks"));
  Song missing;
  check(lib.load(run.getChildFile("Missing.kks"), missing) && missing.lanes.size() == 4 &&
            !missing.lanes[0].data,
        "missing media remains visible");
  eng.publish(back);
  eng.play(true);
  eng.seek(.125);
  block(in, out, 1024);
  const int bridge = roundToInt(eng.sr * .003);
  auto level = out.getMagnitude(bridge, 1024 - bridge);
  check(level > .0001f, "Resampled steady-state playback");
  eng.play(false);
  const double pos = eng.cursor;
  block(in, out, 1024);
  check(eng.cursor == pos, "Paused transport retains position");
  check(out.getMagnitude(bridge, 1024 - bridge) == 0, "Paused output silent after transition");
  eng.play(true);
  eng.seek(back.end() - .001);
  block(in, out, 256);
  check(eng.cursor < .01, "loop wraps");
  for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++) {
      auto x = back.lanes[j];
      x.solo = false;
      x.mute = false;
      back.lanes.push_back(x);
    }
  for (auto &l : back.lanes) {
    l.solo = false;
    l.mute = false;
  }
  eng.publish(back);
  eng.seek(0);
  eng.play(true);
  auto begin = Time::getMillisecondCounterHiRes();
  for (int i = 0; i < 1875; i++)
    block(in, out, 256);
  line("20 lanes / 48 kHz / 256 frames / 10 seconds in " +
       String(Time::getMillisecondCounterHiRes() - begin, 2) + " ms");
  check(eng.cursor > 9.99 && eng.cursor < 10.01, "20-lane transport clock");
  Frame frame(false);
  auto &ui = frame.desk;
  ui.song = missing;
  ui.sync();
  ui.addFile(song.lanes[1].file, true);
  check(ui.song.lanes.front().data != nullptr, "relink missing track");
  ui.history(false);
  check(!ui.song.lanes.front().data, "undo");
  ui.history(true);
  check(ui.song.lanes.front().data != nullptr, "redo");
  ui.install(true, {});
  ui.chosen = 0;
  ui.sync();
  ui.engine.seek(5.4);
  for (int i = 0; i < 6; i++) {
    ui.palette.setSelectedItemIndex(i, dontSendNotification);
    ui.palette.onChange();
    check(Suite::read("KingKStudio DAW", -1) == i, "theme " + Suite::themes()[i]);
    for (int w : {960, 1280, 1600, 1920, 2560}) {
      frame.setSize(w, roundToInt(w * 720. / 1280));
      auto im = frame.createComponentSnapshot(frame.getLocalBounds());
      auto dest = path.getChildFile("Theme" + String(i) + "-" + String(w) + ".png");
      FileOutputStream stream(dest);
      stream.setPosition(0);
      stream.truncate();
      check(im.getWidth() == w && PNGImageFormat().writeImageToStream(im, stream),
            "render " + String(i) + " at " + String(w));
    }
  }
  ui.install(false, {});
  ui.page = 2;
  ui.drawPage();
  check(ui.song.lanes.size() == 10 && ui.song.clips.empty() &&
            ui.beat.channels().getNumChildren() == 4 && !ui.engine.monitor,
        "four silent starter channels");
  ui.song.lanes.clear();
  ui.ensureStrips(1);
  ui.beat.channels().removeAllChildren(nullptr);
  ui.beat.addChannel(song.lanes[1].file);
  check(ui.song.lanes.size()==1&&ui.beat.displayAssignment(ui.beat.active())==0,"new sample remains unassigned");
  ui.beat.toggle(ui.beat.channels().getChild(0), 60, 0);
  ui.place(ui.beat.pattern);
  auto beatfile = run.getChildFile("Beat.kks");
  ui.store(beatfile);
  ui.install(false, beatfile);
  for (int rate : {44100, 48000, 96000}) {
    Export ex(ui.song, run.getChildFile("Render" + String(rate)), true, rate, rate == 44100 ? 16 : 24,
              .2);
    ex.startThread();
    ex.waitForThreadToExit(-1);
    Lane wav;
    wav.file = ex.dir.getChildFile("00 Stereo mix.wav");
    check(ex.progress == 1 && lib.read(wav) && wav.rate == rate &&
              wav.data->getMagnitude(0, wav.data->getNumSamples()) > .0001f &&
              ex.dir.getNumberOfChildFiles(File::findFiles) == 2,
          "sample pattern recall, mix and stem " + String(rate) + " / " + ex.result);
  }
  ui.page = 2;
  ui.drawPage();
  auto pat = ui.beat.pattern;
  auto sample = ui.beat.channels().getChild(0);
  sample.setProperty("mute", true, nullptr);
  ui.changed();
  auto hitCount=[&]{int n=0;for(auto& ch:ui.engine.graph.channels)n+=int(ch->hits.size());return n;};
  check(hitCount()==0, "per-sample mute removes triggers");
  sample.setProperty("mute", false, nullptr);
  ui.bank.addNote(sample, 60, .25, .25, 100);
  pat.setProperty("swing", 80, nullptr);
  ui.changed();
  double lastHit=-1;
  for(auto& ch:ui.engine.graph.channels)for(auto& h:ch->hits)lastHit=jmax(lastHit,h.start);
  line("Scheduled sample hits " + String(hitCount()) + " / last " + String(lastHit,8));
  check(hitCount() == 2 && std::abs(lastHit - .35 * 60 / ui.song.bpm) < .00001,
        "swung offbeat placement");
  Lane dest;
  dest.name = "Sample return";
  ui.song.lanes.push_back(dest);
  sample.setProperty("dest", dest.rack->id, nullptr);
  ui.changed();
  check(ui.engine.graph.channels[1]->hits.size() == 2 && ui.engine.graph.channels.front()->hits.empty(),
        "sample routing without duplicate hits");
  ui.song.loop = true;
  ui.song.inPoint = .25;
  ui.song.outPoint = .75;
  ui.song.markers.push_back(.52);
  ui.song.lanes[0].ramp = -12;
  auto workspace = run.getChildFile("Region.kks");
  ui.store(workspace);
  ui.install(false, workspace);
  check(ui.song.markers.size() == 1 && ui.song.inPoint == .25 && ui.song.outPoint == .75 &&
            ui.song.lanes[0].ramp == -12,
        "loop points, markers and gain automation recall");
  eng.publish(ui.song);
  eng.seek(.749);
  eng.play(true);
  block(in, out, 256);
  check(eng.cursor >= .25 && eng.cursor < .26, "custom loop wrap");
  line("Failures " + String(failures));
  path.getChildFile("tests.txt").replaceWithText(log);
  return failures ? 1 : 0;
}
} // namespace kks
