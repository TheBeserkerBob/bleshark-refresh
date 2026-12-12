#pragma once

#include <string>

namespace platform {

// Full path of the infishark program, or "" if it cannot be found.
// Looks in: the copy bundled with this app, any user's ~/.local/bin, /usr/local/bin, /usr/bin, $PATH.
std::string find_infishark();

// Serial port of a BLEShark Nano in setup mode (e.g. /dev/ttyACM0), or "" if none is plugged in.
std::string find_nano_port();

} // namespace platform
