#pragma once
#include <string>

namespace Tools{

class StreamRecorder {
public:
    StreamRecorder(const std::string& rtspUrl);
    ~StreamRecorder();

    std::string buildPipeline() const;
    std::string currentFilename() const;

private:
    std::string rtspUrl_;
    std::string filename_;
    static void remuxToMp4(const char* src);
};

}
