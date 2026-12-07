/*****************************************************************************
 * Copyright (c) 2026 Jahan Addison
 * License: MIT
 *
 * See the LICENSE file in the project root for the full text.
 ****************************************************************************/

#pragma once

/****************************************************************************
 * Scene
 *
 * A scene is the organizational unit for a game level, menu, or state.
 * Each scene owns fixed-size pools for bodies, sprites, joints, kinematic
 * objects, animations, and parallax backgrounds. Pool capacities are set
 * at declaration time via PULSE_DEFINE_SCENE and checked at compile time
 * against the limits in config.h.
 *
 * Scenes are not constructed or managed directly:
 * - PULSE_DEFINE_SCENE declares a scene struct
 * - PULSE_INIT_GAME holds them in a std::variant inside Runtime
 * - PULSE_SET_SCENE transitions between them
 *
 *   PULSE_DEFINE_SCENE(Main_Menu, 2, 4);
 *   PULSE_DEFINE_SCENE(Level_One, 10, 8);
 *   PULSE_INIT_GAME(my_game, Main_Menu, Level_One);
 *
 *   PULSE_ON_GAMESTART() {
 *       my_game.init(0.0f, -10.0f, 10);
 *       PULSE_SET_SCENE(my_game, Main_Menu);
 *   }
 *
 * This file defines the internal building blocks:
 *
 *   Sprite_Animator              - persistent per-object spritesheet animator
 *   Pulse2d_Scene_Animation      - VFX animation manager (one-shot instances)
 *   Pulse2d_Scene_Kinematic_Pool - named pre-allocated object pools
 *   Pulse2d_Scene_Background     - parallax layer manager
 *   Pulse2d_Scene_Base           - aggregate type and body, sprite pools
 *   Pulse2d_Scene                - Scene type with compile-time guards
 *
 * You do not use any of these types directly in game code.
 *
 ****************************************************************************/

#include <algorithm>
#include <cmath>
#include <etl/array.h>
#include <etl/error_handler.h>
#include <etl/map.h>
#include <etl/vector.h>
#include <pulse2d/config.h>
#include <pulse2d/graphics/body.h>
#include <pulse2d/graphics/world.h>
#include <pulse2d/renderer.h>
#include <pulse2d/sprite.h>
#include <pulse2d/storage.h>
#include <pulse2d/util.h>
#include <string>

namespace pulse2d {

namespace detail {
struct scene_base
{};

} // namespace detail

/**
 * Satisfied by any scene struct declared with PULSE_DEFINE_SCENE.
 * Use as a constraint on template functions that accept Runtime<Scenes...>&
 * without being tied to a specific scene type.
 *
 *   PULSE_SCENE_FN void setup(pulse2d::runtime::Runtime<Scenes...>& game) { ...
 * }
 */
template<typename T>
concept Scene = std::derived_from<T, detail::scene_base>;

template<typename... Ts>
concept Scenes = (std::derived_from<Ts, detail::scene_base> && ...);

// template<typename... T>
// concept Scenes = std::derived_from<T..., detail::scene_base>;

namespace assets {
struct Background_Layer
{
    char const* sprite_name;
    float width;
    float scroll_speed;
    float current_offset = 0.0f;
};

struct Animation_Def
{
    uint16_t const* flash_data;
    uint16_t frame_w;
    uint16_t frame_h;
    uint16_t total_frames;
    float time_per_frame; // e.g., 0.066f for 15 FPS
};

struct Animation_Instance
{
    Animation_Def const* def;
    int16_t x;
    int16_t y;
    float accumulator = 0.0f;
    uint16_t current_frame = 0;
    pulse2d::Sprite spr{};
};

} // namespace assets

#if defined(PULSE2D_TEENSY)
struct CStrLess
{
    bool operator()(const char* a, const char* b) const noexcept
    {
        return __builtin_strcmp(a, b) < 0;
    }
};
#endif

struct Sprite_Animator
{
    Sprite_Animator() = default;

    // change states (e.g., from idle to walk)
    void set_state(const pulse2d::assets::Animation_Def* new_def)
    {
        if (def !=
            new_def) { // only reset if the animation is actually changing
            def = new_def;
            accumulator = 0.0f;
            current_frame = 0;
        }
    }

    // advance the loop and update the Sprite every frame
    void tick(pulse2d::Sprite& target_sprite, float dt)
    {
        if (def == nullptr)
            return;

        accumulator += dt;
        if (accumulator >= def->time_per_frame) {
            accumulator -= def->time_per_frame;
            current_frame = (uint16_t)(current_frame + 1) % def->total_frames;
        }

        // Overwrite the target sprite's data pointer with the new frame
        uint32_t pixels_per_frame = def->frame_w * def->frame_h;
        target_sprite.data =
            def->flash_data + (current_frame * pixels_per_frame);
    }

    const assets::Animation_Def* def = nullptr;
    float accumulator = 0.0f;
    uint16_t current_frame = 0;
};

struct Pulse2d_Scene_Animation
{
    void tick_and_draw_animations(pulse2d::Renderer& renderer, float dt)
    {
        auto it = active_animations.begin();

        while (it != active_animations.end()) {
            it->accumulator += dt;
            // advance frame if enough time has passed
            if (it->accumulator >= it->def->time_per_frame) {
                it->accumulator -= it->def->time_per_frame;
                it->current_frame++;
            }

            // check if the animation is finished (Queue is empty)
            if (it->current_frame >= it->def->total_frames) {
                it = active_animations.erase(it);
            } else {
                uint32_t pixels_per_frame = it->def->frame_w * it->def->frame_h;
                it->spr.data = it->def->flash_data +
                               (it->current_frame * pixels_per_frame);
                it->spr.width = it->def->frame_w;
                it->spr.height = it->def->frame_h;

                renderer.add_sprite(&it->spr, it->x, it->y);

                ++it;
            }
        }
    }

#if defined(PULSE2D_TEENSY)
    etl::map<const char*,
        pulse2d::assets::Animation_Def,
        MAX_ANIMATION_DEFINITION,
        CStrLess>
        anim_defs;
#else
    etl::map<std::string,
        pulse2d::assets::Animation_Def,
        MAX_ANIMATION_DEFINITION>
        anim_defs;
#endif
    etl::vector<pulse2d::assets::Animation_Instance, MAX_ACTIVE_ANIMATION>
        active_animations;
};

class Pulse2d_Scene_Kinematic_Object
{
  public:
    Pulse2d_Scene_Kinematic_Object() = default;

    Pulse2d_Scene_Kinematic_Object(
        const Pulse2d_Scene_Kinematic_Object&) = delete;
    Pulse2d_Scene_Kinematic_Object& operator=(
        const Pulse2d_Scene_Kinematic_Object&) = delete;

    explicit Pulse2d_Scene_Kinematic_Object(
        graphics::detail::Body_Descriptor const& desc)
        : descriptor_(desc)
    {
        descriptor_.mass = 0.0f;
    }

  public:
    void set_descriptor(graphics::detail::Body_Descriptor const& desc)
    {
        descriptor_ = desc;
        descriptor_.mass = 0.0f;
    }

    void deploy(
#if defined(PULSE2D_TEENSY)
        Static_Inplace_T<pulse2d::graphics::World>* world,
#else
        pulse2d::graphics::World* world,
#endif
        float x,
        float y,
        float vx,
        float vy)
    {
        auto* obj = memory_.allocate();
        if (obj != nullptr) {
            obj->set(descriptor_);
            obj->is_kinematic = true;
            obj->position = { x, y };
            obj->velocity = { vx, vy };

#if defined(PULSE2D_TEENSY)
            world->get()->add(*obj);
#else
            world->add(*obj);
#endif
            active_list_.emplace_back(obj);
        }
    }

    void retract(
#if defined(PULSE2D_TEENSY)
        Static_Inplace_T<pulse2d::graphics::World>* world,
#else
        pulse2d::graphics::World* world,
#endif
        pulse2d::graphics::Body* obj)
    {
        auto it = std::ranges::find(active_list_, obj);
        if (it != active_list_.end()) {
            // O(1) swap-and-pop
#if defined(PULSE2D_TEENSY)
            world->get()->remove(*obj);
#else
            world->remove(*obj);
#endif

            std::iter_swap(it, active_list_.end() - 1);
            active_list_.pop_back();

            obj->is_kinematic = false;
            memory_.release(obj);
        }
    }

    etl::vector<pulse2d::graphics::Body*, config::max_pooled_objects>&
    active_objects()
    {
        return active_list_;
    }

  private:
    etl::pool<pulse2d::graphics::Body, config::max_pooled_objects> memory_;
    etl::vector<pulse2d::graphics::Body*, config::max_pooled_objects>
        active_list_;
    pulse2d::graphics::detail::Body_Descriptor descriptor_{};
};

struct Pulse2d_Scene_Kinematic_Pool
{
    Pulse2d_Scene_Kinematic_Pool() = default;

#if defined(PULSE2D_TEENSY)
    etl::
        map<const char*, elapsedMillis, MAX_ACTIVE_KINEMATIC_INSTANCE, CStrLess>
            instance_timer;
    etl::map<const char*,
        Pulse2d_Scene_Kinematic_Object,
        MAX_ACTIVE_KINEMATIC_INSTANCE,
        CStrLess>
        instances;
#else
    etl::map<std::string,
        Pulse2d_Scene_Kinematic_Object,
        MAX_ACTIVE_KINEMATIC_INSTANCE>
        instances;
#endif
};

template<std::size_t T_Sprite>
struct Pulse2d_Scene_Background
{

#if defined(PULSE2D_TEENSY)
    using Sprite_Pool = etl::map<const char*, std::size_t, T_Sprite, CStrLess>;
    using Embedded_Pool =
        etl::map<const char*, std::size_t, MAX_EMBEDDED_SPRITES, CStrLess>;
#else
    using Sprite_Pool = etl::map<std::string, std::size_t, T_Sprite>;
    using Embedded_Pool =
        etl::map<std::string, std::size_t, MAX_EMBEDDED_SPRITES>;
#endif

    Pulse2d_Scene_Background() = delete;

    explicit Pulse2d_Scene_Background(Sprite_Pool& sprite_pool,
        etl::array<pulse2d::Sprite, T_Sprite>& sprites,
        Embedded_Pool& embedded_pool,
        etl::array<pulse2d::Sprite, MAX_EMBEDDED_SPRITES>& embedded_sprites)
        : sprite_pool_(sprite_pool)
        , sprites_(sprites)
        , embedded_pool_(embedded_pool)
        , embedded_sprites_(embedded_sprites)
    {
    }

    void update_and_draw_layers(pulse2d::Renderer& renderer, float delta_time)
    {
        for (auto& layer : background_layers) {
            layer.current_offset += layer.scroll_speed * delta_time;
            layer.current_offset = std::fmod(layer.current_offset, layer.width);

            float draw_x = -layer.current_offset;

            const pulse2d::Sprite* _spr = nullptr;
            auto it = sprite_pool_.find(layer.sprite_name);
            if (it != sprite_pool_.end()) {
                _spr = &sprites_.at(it->second);
            } else {
                auto eit = embedded_pool_.find(layer.sprite_name);
                if (eit != embedded_pool_.end()) {
                    _spr = &embedded_sprites_.at(eit->second);
                } else {
                    PULSE2D_DEBUG_SERIAL(
                        "[WARN] parallax: sprite '%s' not found, skipping\n",
                        layer.sprite_name);
                    continue;
                }
            }

            renderer.add_sprite(_spr, static_cast<int16_t>(draw_x), 0);
            renderer.add_sprite(
                _spr, static_cast<int16_t>(draw_x + layer.width), 0);
        }
    }

    etl::vector<assets::Background_Layer, MAX_BACKGROUND_LAYERS>
        background_layers;

  private:
    Sprite_Pool& sprite_pool_;
    etl::array<pulse2d::Sprite, T_Sprite>& sprites_;
    Embedded_Pool& embedded_pool_;
    etl::array<pulse2d::Sprite, MAX_EMBEDDED_SPRITES>& embedded_sprites_;
};

template<std::size_t T_Body, std::size_t T_Sprite, std::size_t T_Joint = 0>
struct Pulse2d_Scene_Base : detail::scene_base
{
    Pulse2d_Scene_Base() = default;

    etl::array<pulse2d::graphics::Body, T_Body> bodies;
    etl::vector<pulse2d::graphics::Joint, (T_Joint > 0 ? T_Joint : 1)> joints;
    etl::array<pulse2d::Sprite, T_Sprite> sprites;
    etl::array<pulse2d::Sprite, MAX_EMBEDDED_SPRITES> embedded_sprites;

    std::size_t active_bodies = 0;
    std::size_t active_sprites = 0;
    std::size_t active_embedded = 0;

  public:
#if defined(PULSE2D_TEENSY)
    etl::map<const char*, std::size_t, T_Body, CStrLess> body_pool;
    etl::map<const char*, std::size_t, T_Sprite, CStrLess> sprite_pool;
    etl::map<const char*, std::size_t, MAX_EMBEDDED_SPRITES, CStrLess>
        embedded_pool;
#else
    etl::map<std::string, std::size_t, T_Body> body_pool;
    etl::map<std::string, std::size_t, T_Sprite> sprite_pool;
    etl::map<std::string, std::size_t, MAX_EMBEDDED_SPRITES> embedded_pool;
#endif
    Pulse2d_Scene_Kinematic_Pool pool_manager;
    Pulse2d_Scene_Animation animation_manager;
    Pulse2d_Scene_Background<T_Sprite> background_manager{ sprite_pool,
        sprites,
        embedded_pool,
        embedded_sprites };
};

template<std::size_t T_Body, std::size_t T_Sprite, std::size_t T_Joint = 0>
class Pulse2d_Scene : public Pulse2d_Scene_Base<T_Body, T_Sprite, T_Joint>
{
  public:
    Pulse2d_Scene() = default;

  public:
    static_assert(T_Body <= MAX_PHYSICS_BODIES,
        "T_Body exceeds MAX_PHYSICS_BODIES");
    static_assert(T_Sprite <= MAX_LOADED_SPRITES,
        "T_Sprite exceeds MAX_LOADED_SPRITES");
    static_assert(T_Joint <= MAX_PHYSICS_JOINTS,
        "T_Joint exceeds MAX_PHYSICS_JOINTS");

  public:
    inline graphics::Body& get_body(const char* name)
    {
        return this->bodies.at(this->body_pool.at(name));
    }

    inline Sprite& get_sprite(const char* name)
    {
        auto it = this->sprite_pool.find(name);
        if (it != this->sprite_pool.end())
            return this->sprites.at(it->second);
        return this->embedded_sprites.at(this->embedded_pool.at(name));
    }

  public:
    void set(const char* name, pulse2d::graphics::detail::Body_Descriptor& body)
    {
        if (this->active_bodies >= T_Body) {
            PULSE2D_DEBUG_SERIAL(
                "[WARN] body pool full, cannot spawn '%s'\n", name);
            return;
        }
        this->body_pool[name] = this->active_bodies;
        this->bodies.at(this->active_bodies++).set(body);
        PULSE2D_DEBUG_SERIAL(
            "body '%s' ready: pos(%.2f, %.2f) width(%.2f, %.2f) at slot %u\n",
            name,
            (double)body.position.x,
            (double)body.position.y,
            (double)body.width.x,
            (double)body.width.y,
            (unsigned)(this->active_bodies - 1));
    }

    void set(const char* name,
        pulse2d::Storage& storage,
        const char* path,
        uint16_t x,
        uint16_t y)
    {
        if (this->active_sprites >= T_Sprite) {
            PULSE2D_DEBUG_SERIAL(
                "[WARN] sprite pool full, cannot load '%s'\n", path);
            return;
        }
        this->sprite_pool[name] = this->active_sprites;
        this->sprites.at(this->active_sprites++) =
            storage.load_sprite(path, x, y);
        if (this->sprites[this->active_sprites - 1].data == nullptr) {
            PULSE2D_DEBUG_SERIAL(
                "[WARN] sprite load failed: '%s' -> '%s'\n", name, path);
        } else {
            PULSE2D_DEBUG_SERIAL("sprite '%s' ready: %ux%u\n",
                name,
                this->sprites[this->active_sprites - 1].width,
                this->sprites[this->active_sprites - 1].height);
        }
    }

    void set_embedded(const char* name,
        uint16_t const* flash_data,
        uint16_t w,
        uint16_t h)
    {
        if (this->active_embedded >= MAX_EMBEDDED_SPRITES) {
            PULSE2D_DEBUG_SERIAL(
                "[WARN] embedded sprite pool full, cannot load '%s'\n", name);
            return;
        }
        this->embedded_pool[name] = this->active_embedded;
        this->embedded_sprites.at(this->active_embedded).data = flash_data;
        this->embedded_sprites.at(this->active_embedded).width = w;
        this->embedded_sprites.at(this->active_embedded).height = h;
        this->active_embedded++;
        PULSE2D_DEBUG_SERIAL("embedded sprite '%s' ready: %ux%u\n", name, w, h);
    }
};

template<std::size_t T_Body, std::size_t T_Sprite, std::size_t T_Joint = 0>
using Pulse2d_Level = Pulse2d_Scene<T_Body, T_Sprite, T_Joint>;

#if defined(PULSE2D_TEENSY)
extern "C" uint32_t _ebss;
extern "C" uint32_t _estack;

uint32_t inline stack_used()
{
    const uint32_t* p = (const uint32_t*)&_ebss;
    uint32_t count = 0;
    while (*p++ == 0xA5A5A5A5)
        count += 4;
    return (uint32_t)&_estack - (uint32_t)&_ebss - count; // bytes consumed
}
#endif

} // namespace teensy
