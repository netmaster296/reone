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

#include "reone/game/gamepad.h"

#include <algorithm>
#include <cmath>

#include <boost/algorithm/string.hpp>
#include <glm/geometric.hpp>

#include "reone/game/menupresentation.h"

namespace reone {

namespace game {

namespace {

struct ControlName {
    PadControl control;
    const char *name;
};

// The first name of each control is the one written; the rest are read too.
const std::vector<ControlName> kControlNames {
    {PadControl::None, "None"},
    {PadControl::A, "A"},
    {PadControl::A, "South"},
    {PadControl::B, "B"},
    {PadControl::B, "East"},
    {PadControl::X, "X"},
    {PadControl::X, "West"},
    {PadControl::Y, "Y"},
    {PadControl::Y, "North"},
    {PadControl::Back, "Back"},
    {PadControl::Back, "View"},
    {PadControl::Guide, "Guide"},
    {PadControl::Start, "Start"},
    {PadControl::Start, "Menu"},
    {PadControl::LeftStick, "LeftStick"},
    {PadControl::RightStick, "RightStick"},
    {PadControl::LeftShoulder, "LeftShoulder"},
    {PadControl::LeftShoulder, "LB"},
    {PadControl::RightShoulder, "RightShoulder"},
    {PadControl::RightShoulder, "RB"},
    {PadControl::DPadUp, "DPadUp"},
    {PadControl::DPadDown, "DPadDown"},
    {PadControl::DPadLeft, "DPadLeft"},
    {PadControl::DPadRight, "DPadRight"},
    {PadControl::LeftTrigger, "LeftTrigger"},
    {PadControl::LeftTrigger, "LT"},
    {PadControl::RightTrigger, "RightTrigger"},
    {PadControl::RightTrigger, "RT"},
};

const std::array<const char *, static_cast<size_t>(PadAction::Count)> kActionNames {
    "Default Action",
    "Heavy Attack",
    "Area Attack",
    "Clear One Action",
    "Pause",
    "Previous Target",
    "Next Target",
    "Next Leader",
    "Solo Mode",
    "Options Menu",
    "Map",
    "Stealth",
    "Camera Reset",
    "Pointer Click",
    "Pointer Back",
};

size_t index(PadControl control) {
    return static_cast<size_t>(control);
}

size_t index(PadAction action) {
    return static_cast<size_t>(action);
}

} // namespace

PadControl padControlFor(input::GamepadButton button) {
    const int value = static_cast<int>(button);
    if (value < static_cast<int>(input::GamepadButton::South) || value > static_cast<int>(input::GamepadButton::DPadRight)) {
        return PadControl::None;
    }
    // The buttons up to the D-pad keep SDL's order.
    return static_cast<PadControl>(value);
}

std::string padControlName(PadControl control) {
    for (const auto &entry : kControlNames) {
        if (entry.control == control) {
            return entry.name;
        }
    }
    return "None";
}

std::optional<PadControl> padControlFromName(const std::string &name) {
    const auto trimmed = boost::trim_copy(name);
    for (const auto &entry : kControlNames) {
        if (boost::iequals(trimmed, entry.name)) {
            return entry.control;
        }
    }
    return std::nullopt;
}

std::string padActionName(PadAction action) {
    return kActionNames.at(index(action));
}

bool isPointerAction(PadAction action) {
    return action == PadAction::PointerClick || action == PadAction::PointerBack;
}

std::string padBindingText(const PadBinding &binding) {
    if (binding.isChord()) {
        return padControlName(binding.first) + "+" + padControlName(binding.second);
    }
    return padControlName(binding.first);
}

std::optional<PadBinding> padBindingFromText(const std::string &text) {
    PadBinding binding;
    const auto plus = text.find('+');
    if (plus == std::string::npos) {
        auto control = padControlFromName(text);
        if (!control) {
            return std::nullopt;
        }
        binding.first = *control;
        return binding;
    }
    auto first = padControlFromName(text.substr(0, plus));
    auto second = padControlFromName(text.substr(plus + 1));
    // A chord is of two different controls.
    if (!first || !second || *first == PadControl::None || *second == PadControl::None || *first == *second) {
        return std::nullopt;
    }
    binding.first = *first;
    binding.second = *second;
    return binding;
}

GamepadBindings::GamepadBindings() {
    (*this)[PadAction::DefaultAction] = {PadControl::A};
    (*this)[PadAction::HeavyAttack] = {PadControl::X};
    (*this)[PadAction::AreaAttack] = {PadControl::A, PadControl::X};
    (*this)[PadAction::ClearOneAction] = {PadControl::B};
    (*this)[PadAction::Pause] = {PadControl::Y};
    (*this)[PadAction::PreviousTarget] = {PadControl::LeftShoulder};
    (*this)[PadAction::NextTarget] = {PadControl::RightShoulder};
    (*this)[PadAction::NextLeader] = {PadControl::RightTrigger};
    (*this)[PadAction::SoloMode] = {PadControl::LeftTrigger};
    (*this)[PadAction::OptionsMenu] = {PadControl::Start};
    (*this)[PadAction::Map] = {PadControl::Back};
    (*this)[PadAction::Stealth] = {PadControl::LeftStick};
    (*this)[PadAction::CameraReset] = {PadControl::RightStick};
    (*this)[PadAction::PointerClick] = {PadControl::A};
    (*this)[PadAction::PointerBack] = {PadControl::B};
}

GamepadBindings GamepadBindings::fromTexts(const std::map<std::string, std::string> &texts, std::vector<std::string> *problems) {
    GamepadBindings result;
    for (size_t i = 0; i < result.actions.size(); ++i) {
        const auto action = static_cast<PadAction>(i);
        auto text = texts.find(padActionName(action));
        if (text == texts.end()) {
            continue;
        }
        if (auto binding = padBindingFromText(text->second)) {
            result[action] = *binding;
        } else if (problems) {
            problems->push_back("gamepad: '" + padActionName(action) + "=" + text->second + "' names no control; it keeps " +
                                padBindingText(result[action]));
        }
    }
    return result;
}

GamepadBindings GamepadBindings::load(const std::filesystem::path &path, std::vector<std::string> *problems) {
    return fromTexts(loadConfigurationSection(path, kGamepadBindingsSection), problems);
}

glm::vec2 padDeadZoned(glm::vec2 raw) {
    const float length = glm::length(raw);
    if (length <= kPadStickDeadZone) {
        return glm::vec2(0.0f);
    }
    const float scale = std::min(1.0f, (length - kPadStickDeadZone) / (1.0f - kPadStickDeadZone));
    return raw / length * scale;
}

void GamepadMapper::setBindings(GamepadBindings bindings) {
    _bindings = std::move(bindings);
    _pending.reset();
}

void GamepadMapper::setMode(PadMode mode) {
    if (_mode == mode) {
        return;
    }
    _mode = mode;
    _pending.reset();
}

void GamepadMapper::buttonDown(input::GamepadButton button, double now) {
    const auto control = padControlFor(button);
    if (control != PadControl::None) {
        press(control, now);
    }
}

void GamepadMapper::buttonUp(input::GamepadButton button, double now) {
    const auto control = padControlFor(button);
    if (control != PadControl::None) {
        release(control);
    }
}

void GamepadMapper::axis(input::GamepadAxis axis, float value, double now) {
    switch (axis) {
    case input::GamepadAxis::LeftX:
        _leftRaw.x = value;
        break;
    case input::GamepadAxis::LeftY:
        _leftRaw.y = value;
        break;
    case input::GamepadAxis::RightX:
        _rightRaw.x = value;
        break;
    case input::GamepadAxis::RightY:
        _rightRaw.y = value;
        break;
    case input::GamepadAxis::LeftTrigger:
        triggerTravel(PadControl::LeftTrigger, value, _leftTriggerRaw, now);
        break;
    case input::GamepadAxis::RightTrigger:
        triggerTravel(PadControl::RightTrigger, value, _rightTriggerRaw, now);
        break;
    default:
        break;
    }
}

void GamepadMapper::triggerTravel(PadControl control, float value, float &raw, double now) {
    raw = value;
    if (!_held[index(control)] && value >= kPadTriggerPress) {
        press(control, now);
    } else if (_held[index(control)] && value < kPadTriggerRelease) {
        release(control);
    }
}

void GamepadMapper::deviceRemoved() {
    for (size_t i = 0; i < _pointerPressed.size(); ++i) {
        if (_pointerPressed[i]) {
            _orders.push_back({static_cast<PadAction>(i), false});
            _pointerPressed[i] = false;
        }
    }
    _held.fill(false);
    _leftRaw = glm::vec2(0.0f);
    _rightRaw = glm::vec2(0.0f);
    _leftTriggerRaw = 0.0f;
    _rightTriggerRaw = 0.0f;
    _pending.reset();
    _pointerCarry = glm::vec2(0.0f);
    _pointerSteps = glm::ivec2(0);
}

void GamepadMapper::press(PadControl control, double now) {
    // A held control does not repeat.
    if (_held[index(control)]) {
        return;
    }
    _held[index(control)] = true;

    if (_mode == PadMode::Pointer) {
        for (size_t i = 0; i < _bindings.actions.size(); ++i) {
            const auto action = static_cast<PadAction>(i);
            const auto &binding = _bindings.actions[i];
            if (isPointerAction(action) && !binding.isChord() && binding.first == control) {
                _orders.push_back({action, true});
                _pointerPressed[i] = true;
            }
        }
        switch (control) {
        case PadControl::DPadUp:
            _pointerSteps.y -= kPadPointerStep;
            break;
        case PadControl::DPadDown:
            _pointerSteps.y += kPadPointerStep;
            break;
        case PadControl::DPadLeft:
            _pointerSteps.x -= kPadPointerStep;
            break;
        case PadControl::DPadRight:
            _pointerSteps.x += kPadPointerStep;
            break;
        default:
            break;
        }
        return;
    }

    if (_pending) {
        const auto chord = chordOf(_pending->control);
        if (chord && chord->second == control && now - _pending->since <= kPadChordWindow) {
            _orders.push_back({chord->first, true});
            _pending.reset();
            return;
        }
        // Another control, or the same chord too late: the waiting press
        // goes alone first.
        orderLone(_pending->control);
        _pending.reset();
    }
    if (chordOf(control)) {
        _pending = PendingPress {control, now};
        return;
    }
    orderLone(control);
}

void GamepadMapper::release(PadControl control) {
    if (!_held[index(control)]) {
        return;
    }
    _held[index(control)] = false;
    // A pointer press is released whatever the mode is now.
    for (size_t i = 0; i < _bindings.actions.size(); ++i) {
        if (_pointerPressed[i] && _bindings.actions[i].first == control) {
            _orders.push_back({static_cast<PadAction>(i), false});
            _pointerPressed[i] = false;
        }
    }
    // Let go before its window ends, a waiting press goes alone at once.
    if (_pending && _pending->control == control) {
        orderLone(control);
        _pending.reset();
    }
}

void GamepadMapper::update(double now) {
    if (_pending && now - _pending->since > kPadChordWindow) {
        orderLone(_pending->control);
        _pending.reset();
    }
}

void GamepadMapper::orderLone(PadControl control) {
    if (auto action = loneAction(control)) {
        _orders.push_back({*action, true});
    }
}

std::optional<PadAction> GamepadMapper::loneAction(PadControl control) const {
    for (size_t i = 0; i < _bindings.actions.size(); ++i) {
        const auto action = static_cast<PadAction>(i);
        const auto &binding = _bindings.actions[i];
        if (!isPointerAction(action) && !binding.isChord() && binding.first == control) {
            return action;
        }
    }
    return std::nullopt;
}

std::optional<std::pair<PadAction, PadControl>> GamepadMapper::chordOf(PadControl control) const {
    for (size_t i = 0; i < _bindings.actions.size(); ++i) {
        const auto action = static_cast<PadAction>(i);
        const auto &binding = _bindings.actions[i];
        if (isPointerAction(action) || !binding.isChord()) {
            continue;
        }
        if (binding.first == control) {
            return std::make_pair(action, binding.second);
        }
        if (binding.second == control) {
            return std::make_pair(action, binding.first);
        }
    }
    return std::nullopt;
}

std::vector<PadOrder> GamepadMapper::takeOrders() {
    std::vector<PadOrder> orders;
    orders.swap(_orders);
    return orders;
}

glm::vec2 GamepadMapper::leftStick() const {
    return padDeadZoned(glm::vec2(_leftRaw.x, -_leftRaw.y));
}

glm::vec2 GamepadMapper::rightStick() const {
    return padDeadZoned(glm::vec2(_rightRaw.x, -_rightRaw.y));
}

PadMove GamepadMapper::move() const {
    const glm::vec2 stick = leftStick();
    const float deflection = glm::length(stick);
    if (deflection == 0.0f) {
        return PadMove();
    }
    PadMove move;
    move.direction = stick / deflection;
    move.walk = deflection < kPadRunDeflection;
    return move;
}

glm::ivec2 GamepadMapper::takePointerMotion(float dt) {
    const glm::vec2 stick = leftStick();
    // The screen's down is the stick's back.
    _pointerCarry += glm::vec2(stick.x, -stick.y) * kPadPointerSpeed * dt;
    const glm::ivec2 whole(static_cast<int>(std::trunc(_pointerCarry.x)), static_cast<int>(std::trunc(_pointerCarry.y)));
    _pointerCarry -= glm::vec2(whole);
    const glm::ivec2 result = whole + _pointerSteps;
    _pointerSteps = glm::ivec2(0);
    return result;
}

bool GamepadMapper::isHeld(PadControl control) const {
    return control != PadControl::None && _held[index(control)];
}

} // namespace game

} // namespace reone
