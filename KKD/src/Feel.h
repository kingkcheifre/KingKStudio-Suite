#pragma once
struct Feel {
  enum {
    Velocity,
    Timing,
    Swing,
    Intensity,
    Ghosts,
    Accent,
    Hands,
    Fills,
    Open,
    Tightness,
    Amount,
    RR,
    Count
  };
  int v[Count] = {35, 38, 0, 65, 42, 48, 65, 48, 20, 68, 65, 100};
  int seed = 4301;
  static float rand01(unsigned n) {
    n ^= n >> 16;
    n *= 0x7feb352dU;
    n ^= n >> 15;
    n *= 0x846ca68bU;
    n ^= n >> 16;
    return float(n & 65535) / 65536.f;
  }
  Hit shape(Hit h, double length) const {
    int key = h.key < 0 ? -h.key - 1 : h.key, cell = int(std::round(h.beat * 4));
    unsigned tick = unsigned(jmax(0, int(std::round(h.beat * 960)))) + unsigned(seed) * 65537u;
    float amount = v[Amount] * .01f;
    bool ghost = h.vel < 57;
    bool core = !ghost && (key == 36 || key == 35 || key == 38 || key == 40);
    bool hat = key == 42 || key == 46 || key == 23;
    if (ghost && v[Ghosts] == 0) {
      h.vel = 0;
      return h;
    }
    float drift = rand01(tick) * 2 - 1;
    double swing = (cell % 4 == 2 || cell % 4 == 3) ? v[Swing] / 650. : 0;
    double push = (core ? .008 : .044) * drift * v[Timing] * .01 * (1 - v[Tightness] * .01) * amount;
    h.beat = jlimit(0., length - .00001, h.beat + swing + push);
    float accent = (cell % 4 == 0 ? 1.f : cell % 2 == 0 ? -.35f : -1.f) * v[Accent] * .14f;
    h.vel =
        jlimit(1, 127,
               int(std::round(h.vel + (v[Intensity] - 65) * .38 + (ghost ? (v[Ghosts] - 42) * .5 : 0) +
                              amount * (accent + (rand01(tick + key) - .5) * v[Velocity] * .52))));
    if (h.key >= 0) {
      if (hat && cell % 4 >= 2 && rand01(tick + 18) < v[Open] * .01f)
        h.key = v[Open] > 60 ? 46 : 23;
      if (key == 38 && !ghost && cell % 8 == 4 && rand01(tick + 40) < v[Hands] * .005f)
        h.key = 40;
      if (key == 36 && cell % 2 && rand01(tick + 22) < v[Hands] * .01f)
        h.key = 35;
      if ((key == 50 || key == 48 || key == 45 || key == 43 || key == 41) && h.beat >= length - 2 &&
          rand01(tick + 51) < v[Fills] * .01f)
        h.key = gm[9 + int(rand01(tick + 54) * 5)];
    }
    return h;
  }
  void save(XmlElement &x) const {
    auto *e = x.createNewChildElement("Feel");
    e->setAttribute("seed", seed);
    for (int i = 0; i < Count; i++)
      e->setAttribute("v" + String(i), v[i]);
  }
  void load(XmlElement &x) {
    *this = Feel{};
    if (auto *e = x.getChildByName("Feel")) {
      seed = jlimit(1, 999999, e->getIntAttribute("seed", 4301));
      for (int i = 0; i < Count; i++)
        v[i] = jlimit(0, 100, e->getIntAttribute("v" + String(i), v[i]));
    }
  }
};
inline void modern(std::vector<Clip> &clips) {
  StringArray genres = {"Metal", "Metalcore", "Hardcore", "Rock", "Pop", "R&B"},
              sections = {"Intro", "Verse", "Chorus", "Breakdown", "Fill", "Outro"};
  const int tempos[] = {172, 150, 184, 112, 105, 82};
  for (int style = 0; style < 6; style++)
    for (int part = 0; part < 6; part++) {
      Clip c;
      c.bpm = tempos[style];
      c.expressive = true;
      c.length = part == 4 ? 4 : 8;
      c.name = genres[style] + "  /  " + sections[part] + "    " + String(c.bpm) + " BPM   4/4   " +
               (part == 0 || part == 1   ? "Light"
                : part == 2 || part == 4 ? "Heavy"
                                         : "Medium");
      static constexpr unsigned masks[] = {0x5555, 0x4349, 0x4141, 0x0541, 0x1111, 0x2481};
      for (int i = 0; i < int(c.length * 4); i++) {
        int x = i % 16, b = i / 16;
        auto add = [&](int d, int velocity) { c.notes.push_back({i * .25, gm[d], velocity}); };
        if (part == 5 && i >= 24) {
          if (i == 24) {
            add(0, 125);
            add(14, 118);
          }
          continue;
        }
        bool fill = part == 4 || b == 1 && x >= (part == 2 ? 12 : 14);
        if (fill) {
          if (x % 4 == 0)
            add(0, 116);
          if (x % 2 == 0 || style < 3 || part == 4)
            add(x < 4 ? 2 : x < 8 ? 9 : x < 12 ? 10 : x < 14 ? 12 : 13, 85 + (x * 9) % 34);
          continue;
        }
        if (!i && (part == 0 || part == 2 || part == 3))
          add(style < 3 ? 18 : 14, 119);
        else if (!(x % (part == 3 ? 4 : style == 5 ? 1 : 2)))
          add(part == 2   ? (style < 3 ? 14 : 16)
              : part == 3 ? 18
                          : (x == 14 && b == 0 ? 6 : 5),
              x % 4 == 0 ? 96
              : x % 2    ? 49
                         : 72);
        if (part == 3 ? x == 8 : x == 4 || x == 12)
          add(part == 0 && style >= 3 ? 4 : 2, part == 2 ? 123 : 109);
        else if ((x == 7 && style >= 3) || (b && x == 3) || (x == 11 && style == 5))
          add(2, 33 + (i % 4) * 4);
        bool foot = (masks[style] >> x) & 1;
        if (part == 0)
          foot = x == 0 || x == 10;
        else if (part == 3)
          foot = x == 0 || x == 3 || x == 6 || x == 11 || b && x == 12;
        else if (part == 2)
          foot |= x == 8 || x == 10 || style < 2 && x % 2 == 1;
        if (foot || b && x == 9)
          add(0, x % 4 ? 101 : 118);
      }
      clips.push_back(std::move(c));
    }
}
