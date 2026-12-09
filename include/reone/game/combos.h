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

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "reone/game/types.h"

namespace reone {

namespace game {

/** The weapon family a combo moveset is defined for. Wield types without a
 *  family (blasters, heavy weapons, stun batons) keep vanilla attack animation
 *  selection. */
enum class MovesetWield {
    Unarmed,
    OneHanded,
    DualWield,
    DoubleBladed,
};

/** Maps a creature's wield type to a combo moveset family. */
std::optional<MovesetWield> movesetWieldFor(CreatureWieldType wield);

/**
 * The three verbs of combo combat. A light attack is the ordinary attack
 * command and advances the chain; heavy and area attacks are attack commands
 * that carry their verb, and each ends the chain.
 */
enum class ComboVerb {
    Light,
    Heavy,
    Area,
};

/** The verb's name as the log and the console write it: light, heavy or area. */
const char *comboVerbName(ComboVerb verb);
/** The verb a name stands for, or none. */
std::optional<ComboVerb> parseComboVerb(const std::string &name);

/**
 * The rules of the heavy and area attacks and of the chain's timing. Every
 * value here is a provisional design value of this feature, not a value of the
 * original games; tune them here.
 */
struct ComboRules {
    /** A light attack continues the chain when it comes within this many
     *  combat rounds of the last one: one swing a round fits with a round to
     *  spare, so a chain survives a round held by an engaged partner's swing
     *  but lapses once the attacker has gone a whole round without attacking. */
    static constexpr int kChainWindowRounds = 2;

    /** Heavy: the attack roll's modifier. */
    static constexpr int kHeavyAttackModifier = -2;
    /** Heavy: the damage bonus with no chain behind it. */
    static constexpr int kHeavyDamageBonus = 2;
    /** Heavy: the further damage bonus for each chain step completed just before it. */
    static constexpr int kHeavyDamagePerStep = 2;
    /** Heavy: the largest damage bonus. */
    static constexpr int kHeavyDamageMax = 6;

    /** Area: hostiles within this many metres of the attacker are struck. */
    static constexpr float kAreaRadius = 3.0f;
    /** Area: each target's attack roll modifier. */
    static constexpr int kAreaAttackModifier = -2;
    /** Area: the Force points an attacker with a Force pool pays. */
    static constexpr int kAreaForceCost = 10;
    /** Area: the rounds an attacker without a Force pool waits to use it again. */
    static constexpr int kAreaCooldownRounds = 3;

    /** The heavy attack's damage bonus after \p stepsCompleted chain steps. */
    static int heavyDamageBonus(int stepsCompleted);
    /** An area hit's damage: half, rounded down, at least 1; no damage stays none. */
    static int areaDamage(int damage);
};

/** One step of a light-attack chain. */
struct ComboStep {
    /** animations.2da rows the step plays on a swing that is not an engaged
     *  placeholder. Empty means the swing keeps its vanilla row. */
    std::vector<int> animRows;
    /** Rows for an engaged creature-combat placeholder swing; empty means the
     *  swing keeps its vanilla engaged rows. */
    std::vector<int> engagedAnimRows;
    /** The step ends the chain; the next light attack restarts at step 0. */
    bool finisher {false};
};

/** A combat form's moveset for one weapon family: its light-attack chain and
 *  the clips of its heavy and area attacks. */
struct ComboChain {
    std::vector<ComboStep> steps;
    /** The animations.2da row the heavy attack plays; -1 for none. */
    int heavyRow {-1};
    /** The animations.2da row the area attack plays; -1 for none. */
    int areaRow {-1};
};

/**
 * The combo moveset registry.
 *
 * Form movesets: KOTOR II's Soresu and Juyo have one per wield family, chosen
 * from existing clips in the grounding document "Animation grounding for the
 * forms combat layer" (animation-grounding.md). Their unarmed movesets use the
 * complex unarmed clips, which only KOTOR II has.
 *
 * Base movesets: an attacker with no form, with a form that has no moveset,
 * or fighting unarmed without the complex unarmed animations uses the base
 * moveset of its wield family. These rows exist in both games, so the first
 * KOTOR uses them too: three free-swing steps, heavy = the family's first
 * Power Attack row, area = its first Flurry row. Unarmed without the complex
 * animations has two clips only (g8a1, g8a2): a four-step chain, heavy g8a1,
 * and no area attack.
 *
 * Every row is a provisional design choice.
 */
class ComboMovesets {
public:
    /** The form's moveset for a wield family, or nullptr. */
    static const ComboChain *find(CombatForm form, MovesetWield wield);

    /**
     * The base moveset of a wield family. \p complexUnarmed picks KOTOR II's
     * complex unarmed rows for the unarmed family.
     */
    static const ComboChain &base(MovesetWield wield, bool complexUnarmed);

    /**
     * The moveset an attacker uses: its form's moveset for the wield family,
     * else the family's base moveset. An unarmed attacker without the
     * complex unarmed animations always uses the base moveset, whose rows
     * are the ones its model has.
     */
    static const ComboChain &forAttacker(CombatForm form, MovesetWield wield, bool complexUnarmed);

    /** Whether the form has a moveset for any wield family. */
    static bool hasForm(CombatForm form);
};

/**
 * Per-creature combo state: chain position, active form, the force-power
 * break, and the area attack's cooldown. Pure logic; the attack flow reads it
 * and the action flow writes it. It keeps its own clock, advanced by the
 * creature's updates, which run on the same frame time as combat rounds and
 * stand still while play is paused.
 */
class ComboTracker {
public:
    /** Seconds of the tracker's clock within which the next light attack
     *  continues the chain: ComboRules::kChainWindowRounds combat rounds. */
    static float windowSeconds();
    /** Seconds an attacker without a Force pool waits between area attacks:
     *  ComboRules::kAreaCooldownRounds combat rounds. */
    static float areaCooldownSeconds();

    /** Advances the tracker's clock by \p dt seconds. */
    void tick(float dt);
    /** The tracker's clock, in seconds. */
    double clock() const { return _clock; }

    /** Clears the chain, the break and the cooldown; the clock runs on. */
    void reset();

    /** A form change resets the chain. */
    void setForm(CombatForm form);
    CombatForm form() const { return _form; }

    /** Whether a chain is recorded, lapsed or not. */
    bool active() const { return _step >= 0; }
    /** The current step index, -1 when no chain is recorded. */
    int step() const { return _step; }
    /** Whether the recorded chain has gone a full window without a light attack. */
    bool expired() const;
    /** Seconds since the last light attack; none without a chain. */
    std::optional<double> sinceLastAttack() const;
    /**
     * The chain steps completed just before now: the steps played so far while
     * the chain is live, none once it has lapsed or a force power broke it.
     */
    int stepsCompleted() const;

    /** Records a light attack and returns the step to play, or -1 when the
     *  chain is empty. Starts at step 0 when no chain is live: none recorded,
     *  lapsed, broken, or finished. */
    int advanceLight(const ComboChain &chain);
    /** A heavy or area attack was made: the chain ends. */
    void endChain();
    /** A force power started: the chain is broken. The break is concluded when
     *  the power's animation completes; meanwhile the chain gives nothing. */
    void breakByForcePower();
    /** Whether a force power's break waits for its animation to complete. */
    bool breakPending() const { return _breakPending; }
    /** The breaking power's animation completed: the chain is reset and the
     *  next light attack starts at step 0. */
    void concludeBreak();

    /** Whether an attacker without a Force pool must still wait to use the area attack. */
    bool areaCoolingDown() const;
    /** The seconds of that wait left; zero when none. */
    float areaCooldownLeft() const;
    /** An attacker without a Force pool made an area attack: its wait starts. */
    void startAreaCooldown();

private:
    CombatForm _form {CombatForm::None};
    int _step {-1};
    double _clock {0.0};
    double _lastAttack {0.0};
    std::optional<double> _areaReadyAt;
    bool _breakPending {false};
};

} // namespace game

} // namespace reone
