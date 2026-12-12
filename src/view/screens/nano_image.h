#pragma once

#include "lvgl.h"

namespace view {

constexpr int kNanoWidth  = 110;
constexpr int kNanoHeight = 164;
// Centre of the LEFT button inside the picture, in picture pixels.
constexpr int kNanoLeftButtonX = 27;
constexpr int kNanoLeftButtonY = 84;

const lv_image_dsc_t* nano_image();

} // namespace view
