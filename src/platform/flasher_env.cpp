#include "flasher_env.h"

#include <algorithm>
#include <cstdlib>
#include <dirent.h>
#include <string>
#include <unistd.h>
#include <vector>

namespace platform {
namespace {

bool is_executable_file(const std::string& path) {
    return !path.empty() && access(path.c_str(), X_OK) == 0;
}

std::vector<std::string> list_dir(const std::string& directory) {
    std::vector<std::string> names;
    DIR* dir = opendir(directory.c_str());
    if (!dir) {
        return names;
    }
    while (const dirent* entry = readdir(dir)) {
        names.emplace_back(entry->d_name);
    }
    closedir(dir);
    std::sort(names.begin(), names.end());
    return names;
}

} // namespace

std::string find_infishark() {
    std::vector<std::string> candidates;
    candidates.emplace_back("/usr/share/bleshark-refresh/bin/infishark"); // bundled with this app

    if (const char* home = std::getenv("HOME")) {
        if (home[0] == '/') {
            candidates.emplace_back(std::string(home) + "/.local/bin/infishark");
        }
    }
    for (const auto& name : list_dir("/home")) {
        if (name == "." || name == "..") {
            continue;
        }
        candidates.emplace_back("/home/" + name + "/.local/bin/infishark");
    }
    candidates.emplace_back("/usr/local/bin/infishark");
    candidates.emplace_back("/usr/bin/infishark");

    if (const char* path_env = std::getenv("PATH")) {
        std::string path_list = path_env;
        size_t start = 0;
        while (start <= path_list.size()) {
            const size_t end = path_list.find(':', start);
            const std::string dir = path_list.substr(start, end == std::string::npos ? std::string::npos : end - start);
            if (!dir.empty()) {
                candidates.push_back(dir + "/infishark");
            }
            if (end == std::string::npos) {
                break;
            }
            start = end + 1;
        }
    }

    for (const auto& candidate : candidates) {
        if (is_executable_file(candidate)) {
            return candidate;
        }
    }
    return "";
}

std::string find_nano_port() {
    for (const auto& name : list_dir("/dev")) {
        if (name.rfind("ttyACM", 0) == 0) {
            return "/dev/" + name;
        }
    }
    return "";
}

} // namespace platform
