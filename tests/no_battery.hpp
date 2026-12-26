#pragma once
// For tests that use kernel/settings.inc without kernel/battery.inc: a computer without a battery
#include "../include/battery.hpp"
namespace power_watch{inline unsigned bright(){return 0;}inline bool bright_set(unsigned){return false;}}
