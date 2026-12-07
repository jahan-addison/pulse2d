/*****************************************************************************
 * Copyright (c) 2026 Jahan Addison
 * License: MIT
 *
 * See the LICENSE file in the project root for the full text.
 ****************************************************************************/

#pragma once

#include "math.h"      // for Vec2
#include <thud/body.h> // for Body, k_immovable

/****************************************************************************
 * Body
 *
 * A thud body with a descriptor and setters, for the scene and game API.
 *
 *  Example:
 *
 *   graphics::Body box;
 *   box.set({ .position = { 0.0f, 3.0f }, .mass = 10.0f });
 *   box.set_velocity({ 3.0f, 0.0f }).set_width({ 2.0f, 1.0f });
 *
 ****************************************************************************/

#define BODY_FIELD_BUILDER(NAME, type)      \
    inline Body& set_##NAME(type const& to) \
    {                                       \
        this->NAME = to;                    \
        return *this;                       \
    }

namespace pulse2d::graphics {

namespace detail {

/**
 * @brief
 *  The descriptor pattern
 */
struct Body_Descriptor
{
    math::Vec2 position = { 0.0f, 0.0f };
    float rotation = 0.0f;
    math::Vec2 velocity = { 0.0f, 0.0f };
    float angular_velocity = 0.0f;
    math::Vec2 force = { 0.0f, 0.0f };
    float torque = 0.0f;
    math::Vec2 width = { 1.0f, 1.0f };
    float friction = 0.2f;
    float mass = thud::k_immovable;
    bool is_sensor = false;
};

} // namespace detail

/**
 * @brief
 * Rigid box with the descriptor pattern
 */
struct Body : thud::Body
{
    using thud::Body::Body;

    /**
     * @brief
     * Set the body's fields using the descriptor pattern
     *
     * Note: a body without a mass is immovable
     */
    void set(detail::Body_Descriptor const& desc)
    {
        shape = { desc.width, desc.mass };
        position = desc.position;
        rotation = desc.rotation;
        velocity = desc.velocity;
        angular_velocity = desc.angular_velocity;
        force = desc.force;
        torque = desc.torque;
        friction = desc.friction;
        is_sensor = desc.is_sensor;
    }

    BODY_FIELD_BUILDER(position, math::Vec2)
    BODY_FIELD_BUILDER(rotation, float)
    BODY_FIELD_BUILDER(velocity, math::Vec2)
    BODY_FIELD_BUILDER(angular_velocity, float)
    BODY_FIELD_BUILDER(force, math::Vec2)
    BODY_FIELD_BUILDER(torque, float)
    BODY_FIELD_BUILDER(friction, float)
    BODY_FIELD_BUILDER(is_sensor, bool)
    BODY_FIELD_BUILDER(is_kinematic, bool)

    Body& set_width(math::Vec2 const& to)
    {
        shape = { to, shape.mass() };
        return *this;
    }

    Body& set_mass(float to)
    {
        shape = { shape.width(), to };
        return *this;
    }
};

} // namespace pulse2d::graphics
