#pragma once
#include "Project.h"
namespace kks {
struct RecordingState {
  struct Take {
    using Writer = AudioFormatWriter::ThreadedWriter;
    std::unique_ptr<Writer> writer;
    Lane lane;
    int first = 0, channels = 1;
  };
  struct Capture {
    std::vector<Take> takes;
    int64 remaining = 0, frames = 0;
    double rate = 0;
  };
};
} // namespace kks