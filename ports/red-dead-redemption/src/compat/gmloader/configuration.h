// Stand-in for gmloader-next's gmloader/configuration.h (which pulls nlohmann/json).
// The shared bridges only read gmloader_config.apk_path (thunks/zlib/zlib.cpp).
#pragma once
#include <string>

struct gml_config {
    std::string save_dir;
    std::string apk_path;
};

extern gml_config gmloader_config;
