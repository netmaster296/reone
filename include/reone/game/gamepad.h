/*
 * Copyright (c) 2026 The reone project contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <array>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec2.hpp>

#include "reone/input/event.h"

namespace reone {

namespace game {

/** A stick's deflection, as a fraction of its travel from the centre, under which the stick counts as at rest. */
inline constexpr float kPadStickDeadZone = 0.2f;
/** A trigger's travel at which it counts as pressed. */
inline constexpr float kPadTriggerPress = 0.5f;
/** A pressed trigger's travel under which it counts as let go again, so that a trigger held near the mark does not chatter. */
inline constexpr float kPadTriggerRelease = 0.4f;
/** The left stick's deflection, past the dead zone and rescaled, from which the leader runs; under it the leader walks. */
inline constexpr float kPadRunDeflection = 0.6f;
/** Seconds within which the second of two chorded buttons must go down after the first for both to count as together. */
inline constexpr double kPadChordWindow = 0.120;
/** The pointer's speed at the stick's full deflection, in screen units a second. */
inline constexpr float kPadPointerSpeed = 900.0f;
/** How far one press of the D-pad steps the pointer, in screen units. */
inline constexpr int kPadPointerStep = 16;
/** The right stick held fully up or down zooms the follow camera by this many wheel notches a second. */
inline constexpr float kPadZoomNotchesPerSecond = 4.0f;

/**
 * A control on the pad that a binding names: the buttons, in SDL's order,
 * and the triggers taken as buttons.
 */
enum class PadControl {
    None = -1,
    A, // South
    B, // East
    X, // West
    Y, // North
    Back,
    Guide,
    Start,
    LeftStick,
    RightStick,
    LeftShoulder,
    RightShoulder,
    DPadUp,
    DPadDown,
    DPadLeft,
    DPadRight,
    LeftTrigger,
    RightTrigger,
    Count
};

/** The control a pad button is; None for the buttons no binding names. */
PadControl padControlFor(input::GamepadButton button);
/** The name a binding uses for a control. */
std::string padControlName(PadControl control);
/** The control a name stands for, whatever its case; the face buttons answer to their positions (South, East, West, North) too. */
std::optional<PadControl> padControlFromName(const std::string &name);

/** What a pad press orders. */
enum class PadAction {
    // In play
    DefaultAction,
    HeavyAttack,
    AreaAttack,
    ClearOneAction,
    Pause,
    PreviousTarget,
    NextTarget,
    NextLeader,
    SoloMode,
    OptionsMenu,
    Map,
    Stealth,
    CameraReset,
    // On menus and other screens: the pointer
    PointerClick,
    PointerBack,
    Count
};

/** The key that binds an action in the configuration's gamepad section. */
std::string padActionName(PadAction action);
/** Whether an action acts on menus and other screens (the pointer's) rather than in play. */
bool isPointerAction(PadAction action);

/** One control, or two pressed together. */
struct PadBinding {
    PadControl first {PadControl::None};
    PadControl second {PadControl::None};

    bool isChord() const { return first != PadControl::None && second != PadControl::None; }
    bool operator==(const PadBinding &other) const { return first == other.first && second == other.second; }
};

/** A binding as the configuration writes it: "A", "A+X" or "None". */
std::string padBindingText(const PadBinding &binding);
/** The binding a configuration text names; none when it names no control. */
std::optional<PadBinding> padBindingFromText(const std::string &text);

/** The action each control orders. */
struct GamepadBindings {
    std::array<PadBinding, static_cast<size_t>(PadAction::Count)> actions;

    GamepadBindings();

    PadBinding &operator[](PadAction action) { return actions[static_cast<size_t>(action)]; }
    const PadBinding &operator[](PadAction action) const { return actions[static_cast<size_t>(action)]; }

    /**
     * The bindings the texts name, by action key; a key absent keeps its
     * default, and a text that names no control keeps it too and is told in
     * \p problems.
     */
    static GamepadBindings fromTexts(const std::map<std::string, std::string> &texts, std::vector<std::string> *problems = nullptr);
    /** The bindings of the configuration's gamepad section. */
    static GamepadBindings load(const std::filesystem::path &path, std::vector<std::string> *problems = nullptr);
};

/** The section of the configuration that holds the gamepad bindings. */
inline constexpr char kGamepadBindingsSection[] = "Gamepad Bindings";

/** Where the pad's input goes: play on the module screen, or the pointer on every other screen. */
enum class PadMode {
    Play,
    Pointer
};

/** A press or a release of an action. Play actions are only ever pressed. */
struct PadOrder {
    PadAction action;
    bool pressed {true};

    bool operator==(const PadOrder &other) const { return action == other.action && pressed == other.pressed; }
};

/** The left stick's ask of the leader: the way, as a unit vector with ahead up, and whether to walk. */
struct PadMove {
    glm::vec2 direction {0.0f};
    bool walk {false};
};

/**
 * The pad's events and a clock in; the orders, the left stick's move, the
 * right stick's camera turn and zoom, and the pointer's motion out. It knows
 * nothing of the game: the game routes what comes out to the functions the
 * keys and the mouse call.
 *
 * Sticks are at rest within kPadStickDeadZone of the centre, radially, and
 * rescaled from the dead zone's edge to the full travel. Triggers press at
 * kPadTriggerPress. Two controls bound together as a chord count as together
 * when the second goes down within kPadChordWindow of the first; a lone press
 * of either is ordered once the window passes, or at once when it is let go
 * sooner. A held control does not repeat: each press is one order.
 */
class GamepadMapper {
public:
    explicit GamepadMapper(GamepadBindings bindings = GamepadBindings()) :
        _bindings(std::move(bindings)) {
    }

    void setBindings(GamepadBindings bindings);
    const GamepadBindings &bindings() const { return _bindings; }

    /** Changing the mode drops a press still waiting for its chord. */
    void setMode(PadMode mode);
    PadMode mode() const { return _mode; }

    void buttonDown(input::GamepadButton button, double now);
    void buttonUp(input::GamepadButton button, double now);
    /** \p value runs from -1 to 1 for a stick, with down and right positive as SDL gives them, and from 0 to 1 for a trigger. */
    void axis(input::GamepadAxis axis, float value, double now);
    /** The pad is gone: every stick is at rest and every control let go, and a held pointer press is released. */
    void deviceRemoved();

    /** Orders a lone press whose chord window has passed. */
    void update(double now);

    /** The orders since the last call, oldest first. */
    std::vector<PadOrder> takeOrders();

    /** The left stick, past the dead zone and rescaled, with ahead and right positive. */
    glm::vec2 leftStick() const;
    /** The right stick, past the dead zone and rescaled, with up and right positive. */
    glm::vec2 rightStick() const;
    /** In play, the leader's move from the left stick. */
    PadMove move() const;
    /**
     * On the pointer's screens, the pointer's motion over \p dt seconds in
     * whole screen units, the stick's at kPadPointerSpeed scaled by its
     * deflection and the D-pad's steps; what is left of a unit is kept for
     * the next call. Down is positive, as on the screen.
     */
    glm::ivec2 takePointerMotion(float dt);

    /** Whether a control is held. */
    bool isHeld(PadControl control) const;

private:
    struct PendingPress {
        PadControl control {PadControl::None};
        double since {0.0};
    };

    GamepadBindings _bindings;
    PadMode _mode {PadMode::Play};
    std::array<bool, static_cast<size_t>(PadControl::Count)> _held {};
    glm::vec2 _leftRaw {0.0f};
    glm::vec2 _rightRaw {0.0f};
    float _leftTriggerRaw {0.0f};
    float _rightTriggerRaw {0.0f};
    std::optional<PendingPress> _pending;
    /** The pointer actions whose press was ordered and whose release is owed. */
    std::array<bool, static_cast<size_t>(PadAction::Count)> _pointerPressed {};
    glm::vec2 _pointerCarry {0.0f};
    glm::ivec2 _pointerSteps {0};
    std::vector<PadOrder> _orders;

    void press(PadControl control, double now);
    void release(PadControl control);
    void orderLone(PadControl control);
    /** The play action a lone control orders, if any. */
    std::optional<PadAction> loneAction(PadControl control) const;
    /** The chord action a control is part of, and the other control of it. */
    std::optional<std::pair<PadAction, PadControl>> chordOf(PadControl control) const;
    void triggerTravel(PadControl control, float value, float &raw, double now);
};

/** A stick's deflection past the radial dead zone, rescaled from the dead zone's edge to the full travel. */
glm::vec2 padDeadZoned(glm::vec2 raw);

} // namespace game

} // namespace reone
