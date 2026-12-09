/*****************************************************************************
 * Copyright (c) 2026 Jahan Addison
 * License: MIT
 *
 * See the LICENSE file in the project root for the full text.
 ****************************************************************************/

#pragma once

#include <mote/mote.h>      // for World, Arbiter, Joint
#include <pulse2d/config.h> // for MAX_PHYSICS_BODIES, ...

/****************************************************************************
 * World
 *
 * Mote's world, sized by the limits in config.h. See:
 * https://github.com/jahan-addison/mote
 *
 ****************************************************************************/

namespace pulse2d::graphics {

using World =
    mote::World<MAX_PHYSICS_BODIES, MAX_PHYSICS_JOINTS, MAX_ARBITER_PAIRS>;
using Arbiter = mote::Arbiter;
using Joint = mote::Joint;

} // namespace pulse2d::graphics
