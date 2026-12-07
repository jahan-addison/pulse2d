/*****************************************************************************
 * Copyright (c) 2026 Jahan Addison
 * License: MIT
 *
 * See the LICENSE file in the project root for the full text.
 ****************************************************************************/

#pragma once

#include <pulse2d/config.h> // for MAX_PHYSICS_BODIES, ...
#include <thud/thud.h>      // for World, Arbiter, Joint

/****************************************************************************
 * World
 *
 * thud's world, sized by the limits in config.h. See:
 * https://github.com/jahan-addison/thud
 *
 ****************************************************************************/

namespace pulse2d::graphics {

using World =
    thud::World<MAX_PHYSICS_BODIES, MAX_PHYSICS_JOINTS, MAX_ARBITER_PAIRS>;
using Arbiter = thud::Arbiter;
using Joint = thud::Joint;

} // namespace pulse2d::graphics
