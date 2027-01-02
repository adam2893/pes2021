// The sun over a stadium and the original's programs that light a picture with it (docs/formats/light.md): where it stands by the calendar and the place on earth,
// what the air leaves of it, and the boxes from which its shadows are drawn.
#pragma once
#include <array>
#include <memory>

#include "scene/light.h"

namespace pes::scene {

struct Moment {                          // degrees; east and north count up; hours as the clock there shows them
  double latitude = 0, longitude = 0, north = 0;  // north: how far the stadium is turned
  int ahead = 0, year = 2000, month = 1, day = 1;  // ahead: hours before the time of Greenwich
  double hour = 12;
};
// The direction to the sun in the axes of the stadium, of length 1. Within one degree of the original's own almanac.
Point sun_at(const Moment& when);

// Of the sun's 150,000 lux, as a light in the original's numbers: what is left of each colour after the way through the air.
std::array<float, 3> sun_through_air(const Point& to_sun, float lux);

// What the sun sees: three numbers of a place on the pitch, across and up from -1 to 1 within the box, and a depth from 0 to 1 that grows towards the sun.
// The near ones follow the camera, for what moves: 1 to 36, 36 to 68 and 68 to 128 metres from it. The far one holds the stadium, for what stands still.
std::array<Affine, 3> near_sun(const Camera& camera, float shape, const Point& to_sun, uint32_t points);
Affine far_sun(const Point& to_sun);

// Null when the game files at hand have no such light, lack a program of it, or the sun is down.
std::shared_ptr<const Lighting> lighting_of(Assets& assets, const std::string& stadium, const Occasion& occasion);

}  // namespace pes::scene
