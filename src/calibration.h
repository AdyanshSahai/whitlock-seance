#pragma once
#include "presence.h"
#include "sensors.h"

// on-site threshold calibration. the board is its own wifi access point; join it and open
// http://192.168.4.1 to see the live distance and set where someone counts as arrived and as gone.
// the two distances are kept in flash, so they survive power cycles.
namespace calibration {

// loads the saved distances into `presence` and starts the access point and web page.
void begin(Presence& presence, const Ultrasonic& ultrasonic);
void handle();   // call often from loop(): serves one waiting request

}  // namespace calibration
