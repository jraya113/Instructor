#pragma once

#include "instructor/core/project.hpp"

#include <cstddef>
#include <map>
#include <string>

namespace instructor::motion {

/// From which side each part of a step comes to its place, by the ID of the part. The length is 1, or 0 for
/// a part that is just there. The parts of an assembly that the step adds as a whole move together.
///
/// It is what the author chose in Step::arrivals. A plug that goes through its hole comes along its axis, with its narrow
/// end first. Parts that a cable carries come with the cable. For the others, it is a side from which the part moves
/// through as little as possible of the parts that are there already. Parts of the same step do not count.
[[nodiscard]] std::map<std::string, core::Vec3> SidesOfArrival(const core::Project& project, std::size_t step);

/// Whether this plug goes through its hole in the step. It does not when it comes as a piece of an assembly with other
/// parts, because then it is in its hole already.
[[nodiscard]] bool GoesThroughItsHole(const core::Project& project, std::size_t step, const std::string& plug);

} // namespace instructor::motion
