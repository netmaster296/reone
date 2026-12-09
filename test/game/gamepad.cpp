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

#include <gtest/gtest.h>

#include <cmath>
#include <map>
#include <string>
#include <vector>

#include <glm/geometric.hpp>

#include "reone/game/gamepad.h"

using namespace reone;
using namespace reone::game;
using input::GamepadAxis;
using input::GamepadButton;

namespace {

std::vector<PadOrder> pressed(std::initializer_list<PadAction> actions) {
    std::vector<PadOrder> orders;
    for (auto action : actions) {
        orders.push_back({action, true});
    }
    return orders;
}

// A press and its release, both at \p at.
void tap(GamepadMapper &pad, GamepadButton button, double at) {
    pad.buttonDown(button, at);
    pad.buttonUp(button, at);
}

} // namespace

// Dead zone and rescale

TEST(GamepadDeadZone, a_stick_within_the_dead_zone_is_at_rest) {
    EXPECT_EQ(glm::vec2(0.0f), padDeadZoned({0.1f, 0.0f}));
    EXPECT_EQ(glm::vec2(0.0f), padDeadZoned({0.0f, -kPadStickDeadZone}));
    // Radial: each axis under the edge, together past it.
    EXPECT_EQ(glm::vec2(0.0f), padDeadZoned({0.14f, 0.14f}));
    EXPECT_NE(glm::vec2(0.0f), padDeadZoned({0.15f, 0.15f}));
}

TEST(GamepadDeadZone, past_the_edge_the_travel_is_rescaled_to_the_full_range) {
    EXPECT_NEAR(0.5f, padDeadZoned({0.6f, 0.0f}).x, 1e-5f);
    EXPECT_NEAR(1.0f, padDeadZoned({1.0f, 0.0f}).x, 1e-5f);
    EXPECT_NEAR(-0.25f, padDeadZoned({0.0f, -0.4f}).y, 1e-5f);
    // A corner past the full travel stays at the full deflection.
    EXPECT_NEAR(1.0f, glm::length(padDeadZoned({1.0f, 1.0f})), 1e-5f);
}

TEST(GamepadDeadZone, the_rescale_keeps_the_stick_s_way) {
    const glm::vec2 out = padDeadZoned({0.5f, 0.5f});
    EXPECT_NEAR(out.x, out.y, 1e-6f);
    EXPECT_NEAR((std::sqrt(0.5f) - kPadStickDeadZone) / (1.0f - kPadStickDeadZone), glm::length(out), 1e-5f);
}

TEST(GamepadDeadZone, the_sticks_read_ahead_and_up_as_positive) {
    GamepadMapper pad;
    // SDL gives a stick pushed away as negative.
    pad.axis(GamepadAxis::LeftY, -1.0f, 0.0);
    pad.axis(GamepadAxis::RightY, -1.0f, 0.0);
    EXPECT_NEAR(1.0f, pad.leftStick().y, 1e-5f);
    EXPECT_NEAR(1.0f, pad.rightStick().y, 1e-5f);
    pad.axis(GamepadAxis::RightY, 0.0f, 0.0);
    pad.axis(GamepadAxis::RightX, 1.0f, 0.0);
    EXPECT_NEAR(1.0f, pad.rightStick().x, 1e-5f);
}

// Walk and run

TEST(GamepadMove, a_small_deflection_walks_and_a_large_one_runs) {
    GamepadMapper pad;
    pad.axis(GamepadAxis::LeftY, -0.5f, 0.0);
    PadMove move = pad.move();
    EXPECT_TRUE(move.walk);
    EXPECT_NEAR(1.0f, move.direction.y, 1e-5f);

    pad.axis(GamepadAxis::LeftY, -0.9f, 0.0);
    move = pad.move();
    EXPECT_FALSE(move.walk);
    EXPECT_NEAR(1.0f, glm::length(move.direction), 1e-5f);
}

TEST(GamepadMove, the_run_threshold_is_measured_after_the_rescale) {
    GamepadMapper pad;
    const float atThreshold = kPadStickDeadZone + kPadRunDeflection * (1.0f - kPadStickDeadZone);
    pad.axis(GamepadAxis::LeftX, atThreshold - 0.01f, 0.0);
    EXPECT_TRUE(pad.move().walk);
    pad.axis(GamepadAxis::LeftX, atThreshold + 0.01f, 0.0);
    EXPECT_FALSE(pad.move().walk);
    EXPECT_NEAR(1.0f, pad.move().direction.x, 1e-5f);
}

TEST(GamepadMove, a_stick_at_rest_asks_nothing) {
    GamepadMapper pad;
    pad.axis(GamepadAxis::LeftX, 0.1f, 0.0);
    EXPECT_EQ(glm::vec2(0.0f), pad.move().direction);
    EXPECT_FALSE(pad.move().walk);
}

// Lone presses

TEST(GamepadChord, a_alone_waits_out_the_window_then_orders_the_default_action) {
    GamepadMapper pad;
    pad.buttonDown(GamepadButton::South, 0.0);
    pad.update(0.1);
    EXPECT_TRUE(pad.takeOrders().empty());
    pad.update(kPadChordWindow + 0.01);
    EXPECT_EQ(pressed({PadAction::DefaultAction}), pad.takeOrders());
    // Letting go afterwards orders nothing more.
    pad.buttonUp(GamepadButton::South, 0.5);
    pad.update(0.6);
    EXPECT_TRUE(pad.takeOrders().empty());
}

TEST(GamepadChord, x_alone_orders_the_heavy_attack) {
    GamepadMapper pad;
    pad.buttonDown(GamepadButton::West, 1.0);
    pad.update(1.0 + kPadChordWindow + 0.01);
    EXPECT_EQ(pressed({PadAction::HeavyAttack}), pad.takeOrders());
}

TEST(GamepadChord, a_released_before_the_window_ends_is_ordered_at_once) {
    GamepadMapper pad;
    pad.buttonDown(GamepadButton::South, 0.0);
    pad.buttonUp(GamepadButton::South, 0.05);
    EXPECT_EQ(pressed({PadAction::DefaultAction}), pad.takeOrders());
    pad.update(1.0);
    EXPECT_TRUE(pad.takeOrders().empty());
}

// Chords

TEST(GamepadChord, a_then_x_inside_the_window_is_the_area_attack_alone) {
    GamepadMapper pad;
    pad.buttonDown(GamepadButton::South, 0.0);
    pad.buttonDown(GamepadButton::West, 0.1);
    EXPECT_EQ(pressed({PadAction::AreaAttack}), pad.takeOrders());
    pad.update(1.0);
    pad.buttonUp(GamepadButton::South, 1.0);
    pad.buttonUp(GamepadButton::West, 1.0);
    EXPECT_TRUE(pad.takeOrders().empty());
}

TEST(GamepadChord, x_then_a_inside_the_window_is_the_area_attack_alone) {
    GamepadMapper pad;
    pad.buttonDown(GamepadButton::West, 0.0);
    pad.buttonDown(GamepadButton::South, kPadChordWindow);
    EXPECT_EQ(pressed({PadAction::AreaAttack}), pad.takeOrders());
    pad.buttonUp(GamepadButton::West, 0.2);
    pad.buttonUp(GamepadButton::South, 0.2);
    pad.update(1.0);
    EXPECT_TRUE(pad.takeOrders().empty());
}

TEST(GamepadChord, a_then_x_outside_the_window_are_two_orders) {
    GamepadMapper pad;
    pad.buttonDown(GamepadButton::South, 0.0);
    // No update between: the second press itself sees the window passed.
    pad.buttonDown(GamepadButton::West, kPadChordWindow + 0.03);
    EXPECT_EQ(pressed({PadAction::DefaultAction}), pad.takeOrders());
    pad.update(2 * kPadChordWindow + 0.05);
    EXPECT_EQ(pressed({PadAction::HeavyAttack}), pad.takeOrders());
}

TEST(GamepadChord, x_then_a_outside_the_window_are_two_orders) {
    GamepadMapper pad;
    pad.buttonDown(GamepadButton::West, 0.0);
    pad.update(kPadChordWindow + 0.01);
    EXPECT_EQ(pressed({PadAction::HeavyAttack}), pad.takeOrders());
    pad.buttonDown(GamepadButton::South, 0.2);
    pad.buttonUp(GamepadButton::South, 0.25);
    EXPECT_EQ(pressed({PadAction::DefaultAction}), pad.takeOrders());
}

TEST(GamepadChord, another_button_inside_the_window_sends_the_waiting_press_first) {
    GamepadMapper pad;
    pad.buttonDown(GamepadButton::South, 0.0);
    pad.buttonDown(GamepadButton::North, 0.05);
    EXPECT_EQ(pressed({PadAction::DefaultAction, PadAction::Pause}), pad.takeOrders());
}

// Queueing and repeats

TEST(GamepadChord, each_press_of_a_is_one_order) {
    GamepadMapper pad;
    tap(pad, GamepadButton::South, 0.0);
    tap(pad, GamepadButton::South, 0.2);
    tap(pad, GamepadButton::South, 0.4);
    EXPECT_EQ(pressed({PadAction::DefaultAction, PadAction::DefaultAction, PadAction::DefaultAction}), pad.takeOrders());
}

TEST(GamepadChord, holding_a_button_does_not_repeat) {
    GamepadMapper pad;
    pad.buttonDown(GamepadButton::North, 0.0);
    pad.buttonDown(GamepadButton::North, 0.5);
    pad.buttonDown(GamepadButton::North, 1.0);
    pad.update(2.0);
    EXPECT_EQ(pressed({PadAction::Pause}), pad.takeOrders());
}

// Every named action

TEST(GamepadActions, every_button_orders_its_action) {
    const std::vector<std::pair<GamepadButton, PadAction>> buttons {
        {GamepadButton::East, PadAction::ClearOneAction},
        {GamepadButton::North, PadAction::Pause},
        {GamepadButton::LeftShoulder, PadAction::PreviousTarget},
        {GamepadButton::RightShoulder, PadAction::NextTarget},
        {GamepadButton::Start, PadAction::OptionsMenu},
        {GamepadButton::Back, PadAction::Map},
        {GamepadButton::LeftStick, PadAction::Stealth},
        {GamepadButton::RightStick, PadAction::CameraReset},
    };
    for (const auto &[button, action] : buttons) {
        GamepadMapper pad;
        pad.buttonDown(button, 0.0);
        EXPECT_EQ(pressed({action}), pad.takeOrders()) << padActionName(action);
        pad.buttonUp(button, 0.1);
        pad.update(1.0);
        EXPECT_TRUE(pad.takeOrders().empty()) << padActionName(action);
    }
}

TEST(GamepadActions, the_triggers_press_at_half_travel) {
    GamepadMapper pad;
    pad.axis(GamepadAxis::RightTrigger, kPadTriggerPress - 0.01f, 0.0);
    EXPECT_TRUE(pad.takeOrders().empty());
    pad.axis(GamepadAxis::RightTrigger, kPadTriggerPress, 0.0);
    EXPECT_EQ(pressed({PadAction::NextLeader}), pad.takeOrders());
    // Held near the mark it does not chatter.
    pad.axis(GamepadAxis::RightTrigger, kPadTriggerPress - 0.05f, 0.1);
    pad.axis(GamepadAxis::RightTrigger, kPadTriggerPress + 0.05f, 0.2);
    EXPECT_TRUE(pad.takeOrders().empty());
    pad.axis(GamepadAxis::RightTrigger, 0.0f, 0.3);
    pad.axis(GamepadAxis::RightTrigger, 1.0f, 0.4);
    EXPECT_EQ(pressed({PadAction::NextLeader}), pad.takeOrders());

    pad.axis(GamepadAxis::LeftTrigger, 1.0f, 0.5);
    EXPECT_EQ(pressed({PadAction::SoloMode}), pad.takeOrders());
}

TEST(GamepadActions, each_action_has_its_configuration_key) {
    std::vector<std::string> names;
    for (int i = 0; i < static_cast<int>(PadAction::Count); ++i) {
        names.push_back(padActionName(static_cast<PadAction>(i)));
    }
    const std::vector<std::string> expected {"Default Action", "Heavy Attack", "Area Attack", "Clear One Action", "Pause",
                                             "Previous Target", "Next Target", "Next Leader", "Solo Mode", "Options Menu",
                                             "Map", "Stealth", "Camera Reset", "Pointer Click", "Pointer Back"};
    EXPECT_EQ(expected, names);
}

// The pointer

TEST(GamepadPointer, the_pointer_speed_follows_deflection_and_frame_time) {
    GamepadMapper pad;
    pad.setMode(PadMode::Pointer);
    pad.axis(GamepadAxis::LeftX, 1.0f, 0.0);
    EXPECT_EQ(glm::ivec2(static_cast<int>(kPadPointerSpeed / 2), 0), pad.takePointerMotion(0.5f));

    // Half the rescaled travel, over a second of 60 frames, goes half as far:
    // the fractions are carried from frame to frame.
    pad.axis(GamepadAxis::LeftX, 0.0f, 0.0);
    pad.axis(GamepadAxis::LeftY, 0.6f, 0.0);
    glm::ivec2 total(0);
    for (int frame = 0; frame < 60; ++frame) {
        total += pad.takePointerMotion(1.0f / 60.0f);
    }
    EXPECT_EQ(0, total.x);
    EXPECT_NEAR(kPadPointerSpeed / 2, total.y, 1.0f);
}

TEST(GamepadPointer, the_d_pad_steps_the_pointer) {
    GamepadMapper pad;
    pad.setMode(PadMode::Pointer);
    tap(pad, GamepadButton::DPadRight, 0.0);
    tap(pad, GamepadButton::DPadRight, 0.1);
    tap(pad, GamepadButton::DPadUp, 0.2);
    EXPECT_EQ(glm::ivec2(2 * kPadPointerStep, -kPadPointerStep), pad.takePointerMotion(0.0f));
    EXPECT_EQ(glm::ivec2(0), pad.takePointerMotion(0.0f));
}

TEST(GamepadPointer, a_is_a_click_and_b_goes_back_with_no_chord_wait) {
    GamepadMapper pad;
    pad.setMode(PadMode::Pointer);
    pad.buttonDown(GamepadButton::South, 0.0);
    EXPECT_EQ((std::vector<PadOrder> {{PadAction::PointerClick, true}}), pad.takeOrders());
    pad.buttonUp(GamepadButton::South, 0.05);
    EXPECT_EQ((std::vector<PadOrder> {{PadAction::PointerClick, false}}), pad.takeOrders());
    tap(pad, GamepadButton::East, 0.1);
    EXPECT_EQ((std::vector<PadOrder> {{PadAction::PointerBack, true}, {PadAction::PointerBack, false}}), pad.takeOrders());
    // The play actions do not act on the pointer's screens.
    tap(pad, GamepadButton::North, 0.2);
    pad.update(1.0);
    EXPECT_TRUE(pad.takeOrders().empty());
}

TEST(GamepadPointer, a_click_held_across_the_change_to_play_is_still_released) {
    GamepadMapper pad;
    pad.setMode(PadMode::Pointer);
    pad.buttonDown(GamepadButton::South, 0.0);
    pad.setMode(PadMode::Play);
    pad.buttonUp(GamepadButton::South, 0.1);
    EXPECT_EQ((std::vector<PadOrder> {{PadAction::PointerClick, true}, {PadAction::PointerClick, false}}), pad.takeOrders());
}

TEST(GamepadPointer, changing_the_mode_drops_a_press_waiting_for_its_chord) {
    GamepadMapper pad;
    pad.buttonDown(GamepadButton::South, 0.0);
    pad.setMode(PadMode::Pointer);
    pad.update(1.0);
    pad.buttonUp(GamepadButton::South, 1.0);
    EXPECT_TRUE(pad.takeOrders().empty());
}

// The device removed

TEST(GamepadDevice, a_pad_removed_while_a_stick_is_held_stops_the_motion) {
    GamepadMapper pad;
    pad.axis(GamepadAxis::LeftY, -1.0f, 0.0);
    pad.axis(GamepadAxis::RightX, 1.0f, 0.0);
    ASSERT_NE(glm::vec2(0.0f), pad.move().direction);
    pad.deviceRemoved();
    EXPECT_EQ(glm::vec2(0.0f), pad.move().direction);
    EXPECT_EQ(glm::vec2(0.0f), pad.rightStick());

    pad.setMode(PadMode::Pointer);
    EXPECT_EQ(glm::ivec2(0), pad.takePointerMotion(1.0f));
}

TEST(GamepadDevice, a_pad_removed_mid_click_releases_it_and_forgets_held_buttons) {
    GamepadMapper pad;
    pad.setMode(PadMode::Pointer);
    pad.buttonDown(GamepadButton::South, 0.0);
    pad.takeOrders();
    pad.deviceRemoved();
    EXPECT_EQ((std::vector<PadOrder> {{PadAction::PointerClick, false}}), pad.takeOrders());
    EXPECT_FALSE(pad.isHeld(PadControl::A));
    // A pad plugged in again presses afresh.
    pad.buttonDown(GamepadButton::South, 1.0);
    EXPECT_EQ((std::vector<PadOrder> {{PadAction::PointerClick, true}}), pad.takeOrders());
}

TEST(GamepadDevice, a_pad_removed_mid_chord_orders_nothing) {
    GamepadMapper pad;
    pad.buttonDown(GamepadButton::South, 0.0);
    pad.deviceRemoved();
    pad.update(1.0);
    EXPECT_TRUE(pad.takeOrders().empty());
}

// Bindings

TEST(GamepadBindingsTest, controls_are_named_by_their_letters_or_positions) {
    EXPECT_EQ(PadControl::A, padControlFor(GamepadButton::South));
    EXPECT_EQ(PadControl::X, padControlFor(GamepadButton::West));
    EXPECT_EQ(PadControl::DPadRight, padControlFor(GamepadButton::DPadRight));
    EXPECT_EQ(PadControl::None, padControlFor(GamepadButton::Misc1));
    EXPECT_EQ(PadControl::A, padControlFromName("south"));
    EXPECT_EQ(PadControl::LeftShoulder, padControlFromName("LB"));
    EXPECT_EQ(PadControl::RightTrigger, padControlFromName(" righttrigger "));
    EXPECT_EQ(std::nullopt, padControlFromName("Z"));
    EXPECT_EQ("A+X", padBindingText(PadBinding {PadControl::A, PadControl::X}));
}

TEST(GamepadBindingsTest, the_configuration_rebinds_by_name_and_keeps_what_it_does_not_name) {
    std::vector<std::string> problems;
    const auto bindings = GamepadBindings::fromTexts({{"Heavy Attack", "Y"},
                                                      {"Pause", "X"},
                                                      {"Area Attack", "LB+RB"},
                                                      {"Stealth", "None"},
                                                      {"Map", "Q"},
                                                      {"Next Target", "A+A"}},
                                                     &problems);
    EXPECT_EQ((PadBinding {PadControl::Y}), bindings[PadAction::HeavyAttack]);
    EXPECT_EQ((PadBinding {PadControl::X}), bindings[PadAction::Pause]);
    EXPECT_EQ((PadBinding {PadControl::LeftShoulder, PadControl::RightShoulder}), bindings[PadAction::AreaAttack]);
    EXPECT_EQ((PadBinding {PadControl::None}), bindings[PadAction::Stealth]);
    EXPECT_EQ((PadBinding {PadControl::Back}), bindings[PadAction::Map]);
    EXPECT_EQ((PadBinding {PadControl::RightShoulder}), bindings[PadAction::NextTarget]);
    EXPECT_EQ((PadBinding {PadControl::A}), bindings[PadAction::DefaultAction]);
    EXPECT_EQ(2u, problems.size());
}

TEST(GamepadBindingsTest, a_rebound_chord_is_timed_like_the_default) {
    GamepadBindings bindings;
    bindings[PadAction::AreaAttack] = {PadControl::LeftShoulder, PadControl::RightShoulder};
    GamepadMapper pad(bindings);
    pad.buttonDown(GamepadButton::RightShoulder, 0.0);
    pad.buttonDown(GamepadButton::LeftShoulder, 0.05);
    EXPECT_EQ(pressed({PadAction::AreaAttack}), pad.takeOrders());
    // A and X are lone presses now, ordered at once.
    pad.buttonDown(GamepadButton::West, 0.5);
    EXPECT_EQ(pressed({PadAction::HeavyAttack}), pad.takeOrders());
}
