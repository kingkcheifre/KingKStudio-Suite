#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace kks {
// Change the editor's drag scale only. Parameter ranges and host gestures stay intact.
inline void useFrequencyKnobDrag(juce::Slider& slider) {
  auto original = slider.getNormalisableRange();
  const double lo = original.start, hi = original.end;
  if (lo <= 0 || hi / lo < 20) {
    slider.setMouseDragSensitivity(650);
    return;
  }
  juce::NormalisableRange<double> logarithmic {
    lo, hi,
    [](double a, double b, double p) { return a * std::pow(b / a, p); },
    [](double a, double b, double v) { return std::log(v / a) / std::log(b / a); },
    [original](double, double, double v) { return original.snapToLegalValue(v); }
  };
  slider.setNormalisableRange(logarithmic);
  slider.setMouseDragSensitivity(600);
}
}

