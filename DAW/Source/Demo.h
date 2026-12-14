#pragma once
#include "Engine.h"
namespace kks {
// Original eight-bar study. All voices are generated from oscillators and
// seeded noise.
inline Song demo(Library &lib) {
  Song s;
  s.title = "After Hours";
  s.bpm = 96;
  s.loop = true;
  StringArray names = {"Glass keys", "Sub bass", "Pocket drums", "Air & echoes"};
  auto dir = sub("Demo/After Hours");
  for (int k = 0; k < 4; k++) {
    Lane l;
    l.name = names[k];
    l.colour = k;
    l.file = dir.getChildFile(String(k) + "-01.wav");
    if (!l.file.existsAsFile()) {
      const int rate = 44100, n = rate * 20;
      Buffer audio(2, n);
      Random rand(471);
      double hiss = 0;
      int rootNotes[] = {45, 41, 48, 43, 45, 41, 48, 43}, arp[] = {0, 7, 15, 12, 7, 14, 12, 7};
      for (int i = 0; i < n; i++) {
        double t = double(i) / rate, beat = t * 1.6;
        int bar = int(beat / 4), step = int(beat * 2);
        double u = std::fmod(t, .3125), pi = 6.283185307;
        int note = rootNotes[bar];
        auto hz = [](int m) { return 440. * std::exp2((m - 69) / 12.); };
        double a = 0, pan = 0;
        if (k == 0) {
          double q =
              pi *
              hz(note + 12 + arp[step % 8] + ((bar % 4 == 1 || bar % 4 == 2) && step % 8 == 2 ? 1 : 0)) *
              u;
          a = (std::sin(q) + .24 * std::sin(2.002 * q)) * std::exp(-6 * u) * .22;
          pan = .35 * std::sin(step * 2.);
        } else if (k == 1) {
          if (step % 8 != 5) {
            double q = pi * hz(note - 12 + (step % 8 == 7 ? 7 : 0)) * u;
            a = (std::sin(q) + .35 * std::sin(q * 2)) * std::exp(-4 * u) * .26;
          }
        } else if (k == 2) {
          double noise = rand.nextDouble() * 2 - 1;
          a = (noise - hiss) * .075 * std::exp(-u * 44);
          hiss = noise;
          if (step % 8 == 0 || step % 8 == 3 || step % 8 == 4 || step % 8 == 7)
            a += .62 * std::exp(-17 * u) * std::sin(pi * (48 * u + 2 * (1 - std::exp(-75 * u))));
          if (step % 4 == 2)
            a += .29 * (noise + .6 * std::sin(pi * 184 * u)) * std::exp(-18 * u);
        } else {
          double w = std::fmod(t, 2.5);
          for (int m : {0, 7, 14})
            a += .065 * std::sin(pi * hz(note + 12 + m) * w) * std::sin(3.14159 * w / 2.5);
          pan = .65 * std::sin(t * 1.5);
        }
        a *= jmin(1., (20. - t) * 24, k == 3 ? 1. : jmin(u * 480, (.3125 - u) * 190));
        audio.setSample(0, i, float(a * (1 - pan)));
        audio.setSample(1, i, float(a * (1 + pan)));
      }
      TemporaryFile temp(l.file);
      auto stream = temp.getFile().createOutputStream();
      if (stream && stream->openedOk()) {
        std::unique_ptr<AudioFormatWriter> w(
            WavAudioFormat().createWriterFor(stream.get(), rate, 2, 24, {}, 0));
        if (w) {
          stream.release();
          bool ok = w->writeFromAudioSampleBuffer(audio, 0, n);
          w.reset();
          if (ok)
            temp.overwriteTargetFileWithTemporary();
        }
      }
    }
    if (lib.read(l))
      s.lanes.push_back(std::move(l));
  }
  return s;
}
} // namespace kks