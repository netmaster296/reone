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

#include "reone/game/combos.h"

#include <algorithm>
#include <map>
#include <utility>

#include "reone/game/combat.h"

namespace reone {

namespace game {

std::optional<MovesetWield> movesetWieldFor(CreatureWieldType wield) {
    switch (wield) {
    case CreatureWieldType::HandToHand:
    case CreatureWieldType::HandToHandComplex:
        return MovesetWield::Unarmed;
    case CreatureWieldType::SingleSword:
        return MovesetWield::OneHanded;
    case CreatureWieldType::DualSwords:
        return MovesetWield::DualWield;
    case CreatureWieldType::DoubleBladedSword:
        return MovesetWield::DoubleBladed;
    default:
        return std::nullopt;
    }
}

const char *comboVerbName(ComboVerb verb) {
    switch (verb) {
    case ComboVerb::Heavy:
        return "heavy";
    case ComboVerb::Area:
        return "area";
    default:
        return "light";
    }
}

std::optional<ComboVerb> parseComboVerb(const std::string &name) {
    for (auto verb : {ComboVerb::Light, ComboVerb::Heavy, ComboVerb::Area}) {
        if (name == comboVerbName(verb)) {
            return verb;
        }
    }
    return std::nullopt;
}

int ComboRules::heavyDamageBonus(int stepsCompleted) {
    const int bonus = kHeavyDamageBonus + kHeavyDamagePerStep * std::max(0, stepsCompleted);
    return std::min(bonus, kHeavyDamageMax);
}

int ComboRules::areaDamage(int damage) {
    if (damage <= 0) {
        return damage;
    }
    return std::max(1, damage / 2);
}

namespace {

ComboStep step(std::vector<int> animRows, std::vector<int> engagedAnimRows, bool finisher = false) {
    return ComboStep {std::move(animRows), std::move(engagedAnimRows), finisher};
}

ComboChain moveset(std::vector<ComboStep> steps, int heavyRow, int areaRow) {
    return ComboChain {std::move(steps), heavyRow, areaRow};
}

// The form movesets (KOTOR II) come from the grounding document "Animation
// grounding for the forms combat layer" (animation-grounding.md, 2026-12-09):
// its section 6.1 one-handed, 6.2 dual and 6.4 unarmed, and its section 12,
// which overrides 6.3 for the double-bladed family. Each light step lists its
// free-swing row and the row it plays when engaged against a creature model.
// Soresu: three compact steps that keep the body facing the target. Juyo: four
// wide, committed steps that change direction each step. The document chose
// the rows by reading rendered frames of each clip, a reading it marks as
// likely, not certain. The engaged rows of the dual and unarmed families are
// not given per form there and follow the pattern of the other families.

constexpr uint32_t soresuForm = static_cast<uint32_t>(CombatForm::SaberIIISoresu);
constexpr uint32_t juyoForm = static_cast<uint32_t>(CombatForm::SaberVIIJuyo);

using RegistryKey = std::pair<uint32_t, MovesetWield>;

const std::map<RegistryKey, ComboChain> &registry() {
    static const std::map<RegistryKey, ComboChain> kRegistry = {
        // Soresu one-handed: g2a1, g2a3, finisher g2a2; heavy f2a2c (a Flurry
        // row, the one compact strike); engaged m2a2, m2a2, m2a1.
        // Area 123 g2a2 is a placeholder: wants an authored clip (no
        // one-handed clip is an area strike; g2a2 is the widest arc).
        { {soresuForm, MovesetWield::OneHanded},
          moveset({step({122}, {126}), step({410}, {126}), step({123}, {125}, true)}, 395, 123) },
        // Soresu dual: g4a5, g4a2, finisher g4a1; heavy f4a2b; area g4a3;
        // engaged m4a2, m4a2, m4a1.
        { {soresuForm, MovesetWield::DualWield},
          moveset({step({454}, {208}), step({205}, {208}), step({204}, {207}, true)}, 436, 452) },
        // Soresu double-bladed (section 12): g3a3, g3a2, finisher g3a1; heavy
        // f3a3b; area g3a4; engaged m3a2, m3a2, m3a1.
        { {soresuForm, MovesetWield::DoubleBladed},
          moveset({step({431}, {167}), step({164}, {167}), step({163}, {166}, true)}, 417, 432) },
        // Soresu unarmed: g10a2, g10a4, finisher g10a1; heavy c10a4; engaged
        // m10a2, m10a2, m10a1.
        // Area 497 f10a2a is a placeholder: wants an authored clip (no unarmed
        // area clip exists; it is Juyo unarmed's area row).
        { {soresuForm, MovesetWield::Unarmed},
          moveset({step({522}, {528}), step({524}, {528}), step({521}, {527}, true)}, 480, 497) },
        // Juyo one-handed: g2a2, g2a3, g2a5, finisher g2a4; heavy f2a3c; area
        // g2a5 (the spin); engaged m2a1, m2a2, m2a1, m2a2.
        { {juyoForm, MovesetWield::OneHanded},
          moveset({step({123}, {125}), step({410}, {126}), step({412}, {125}), step({411}, {126}, true)}, 397, 412) },
        // Juyo dual: g4a2, g4a3, g4a5, finisher g4a4; heavy f4a3a; area g4a4;
        // engaged m4a1, m4a2, m4a1, m4a2.
        { {juyoForm, MovesetWield::DualWield},
          moveset({step({205}, {207}), step({452}, {208}), step({454}, {207}), step({453}, {208}, true)}, 197, 453) },
        // Juyo double-bladed (section 12): g3a1, g3a4, g3a3, finisher g3a5;
        // heavy f3a3c; area g3a4; engaged m3a1, m3a2, m3a1, m3a2.
        { {juyoForm, MovesetWield::DoubleBladed},
          moveset({step({163}, {166}), step({432}, {167}), step({431}, {166}), step({433}, {167}, true)}, 418, 432) },
        // Juyo unarmed: g10a2, g10a4, g10a5, finisher g10a1; heavy f10a3b;
        // area f10a2a; engaged m10a1, m10a2, m10a1, m10a2.
        { {juyoForm, MovesetWield::Unarmed},
          moveset({step({522}, {527}), step({524}, {528}), step({525}, {527}), step({521}, {528}, true)}, 501, 497) },
    };
    return kRegistry;
}

// The base movesets, for an attacker without a form moveset. The free-swing,
// creature-engaged, Power Attack and Flurry rows below exist under the same
// row and clip name in the animations.2da of both games and on both player
// bodies (the grounding document's tables), so the first KOTOR uses them too.
// The first KOTOR has only the first Power Attack and Flurry variant, so both
// games take it.
const ComboChain &baseOneHanded() {
    // g2a1, g2a2, finisher g2a1; heavy f2a3(a), area f2a2(a).
    static const ComboChain kChain = moveset({step({122}, {125}), step({123}, {126}), step({122}, {125}, true)}, 115, 114);
    return kChain;
}

const ComboChain &baseDoubleBladed() {
    // g3a1, g3a2, finisher g3a1; heavy f3a3(a), area f3a2(a).
    static const ComboChain kChain = moveset({step({163}, {166}), step({164}, {167}), step({163}, {166}, true)}, 156, 155);
    return kChain;
}

const ComboChain &baseDualWield() {
    // g4a1, g4a2, finisher g4a1; heavy f4a3(a), area f4a2(a).
    static const ComboChain kChain = moveset({step({204}, {207}), step({205}, {208}), step({204}, {207}, true)}, 197, 196);
    return kChain;
}

const ComboChain &baseComplexUnarmed() {
    // KOTOR II with the complex unarmed animations: g10a4 (step-in elbow),
    // g10a2 (palm strike), finisher g10a1 (spinning side kick); the dive
    // (g10a5) and the flying knee (g10a3) are left out. Engaged m10a1, m10a2,
    // m10a1. Heavy f10a3a (Power Attack 1), area f10a2a (Flurry 1).
    static const ComboChain kChain = moveset({step({524}, {527}), step({522}, {528}), step({521}, {527}, true)}, 500, 497);
    return kChain;
}

const ComboChain &baseSimpleUnarmed() {
    // The two unarmed clips every player body has, section 6.5 of the
    // grounding document: g8a2 (punch), g8a1 (kick), g8a2, finisher g8a1;
    // the same rows when engaged against a creature. Heavy g8a1. No area
    // clip exists, so the area attack is a plain attack.
    static const ComboChain kChain = moveset(
        {step({248}, {248}), step({247}, {247}), step({248}, {248}), step({247}, {247}, true)}, 247, -1);
    return kChain;
}

} // namespace

const ComboChain &ComboMovesets::base(MovesetWield wield, bool complexUnarmed) {
    switch (wield) {
    case MovesetWield::OneHanded:
        return baseOneHanded();
    case MovesetWield::DoubleBladed:
        return baseDoubleBladed();
    case MovesetWield::DualWield:
        return baseDualWield();
    default:
        return complexUnarmed ? baseComplexUnarmed() : baseSimpleUnarmed();
    }
}

const ComboChain &ComboMovesets::forAttacker(CombatForm form, MovesetWield wield, bool complexUnarmed) {
    // The form movesets' unarmed rows are complex unarmed clips.
    if (wield != MovesetWield::Unarmed || complexUnarmed) {
        if (const ComboChain *chain = find(form, wield)) {
            return *chain;
        }
    }
    return base(wield, complexUnarmed);
}

const ComboChain *ComboMovesets::find(CombatForm form, MovesetWield wield) {
    auto it = registry().find({static_cast<uint32_t>(form), wield});
    return it != registry().end() ? &it->second : nullptr;
}

bool ComboMovesets::hasForm(CombatForm form) {
    uint32_t formId = static_cast<uint32_t>(form);
    for (const auto &[key, chain] : registry()) {
        if (key.first == formId) {
            return true;
        }
    }
    return false;
}

float ComboTracker::windowSeconds() {
    return ComboRules::kChainWindowRounds * CombatRound::kDuration;
}

float ComboTracker::areaCooldownSeconds() {
    return ComboRules::kAreaCooldownRounds * CombatRound::kDuration;
}

void ComboTracker::tick(float dt) {
    if (dt > 0.0f) {
        _clock += dt;
    }
}

void ComboTracker::reset() {
    _form = CombatForm::None;
    _step = -1;
    _lastAttack = 0.0;
    _areaReadyAt.reset();
    _breakPending = false;
}

void ComboTracker::setForm(CombatForm form) {
    if (form == _form) {
        return;
    }
    _form = form;
    _step = -1;
    _breakPending = false;
}

bool ComboTracker::expired() const {
    return _step >= 0 && _clock - _lastAttack > windowSeconds();
}

std::optional<double> ComboTracker::sinceLastAttack() const {
    if (_step < 0) {
        return std::nullopt;
    }
    return _clock - _lastAttack;
}

int ComboTracker::stepsCompleted() const {
    if (_step < 0 || _breakPending || expired()) {
        return 0;
    }
    return _step + 1;
}

int ComboTracker::advanceLight(const ComboChain &chain) {
    if (chain.steps.empty()) {
        return -1;
    }
    const int last = static_cast<int>(chain.steps.size()) - 1;
    if (_step < 0 || _step > last || _breakPending || expired() || chain.steps[_step].finisher) {
        _step = 0;
    } else {
        _step = std::min(_step + 1, last);
    }
    _breakPending = false;
    _lastAttack = _clock;
    return _step;
}

void ComboTracker::endChain() {
    _step = -1;
    _breakPending = false;
}

void ComboTracker::breakByForcePower() {
    if (active()) {
        _breakPending = true;
    }
}

void ComboTracker::concludeBreak() {
    if (!_breakPending) {
        return;
    }
    _breakPending = false;
    _step = -1;
}

bool ComboTracker::areaCoolingDown() const {
    return _areaReadyAt && _clock < *_areaReadyAt;
}

float ComboTracker::areaCooldownLeft() const {
    if (!areaCoolingDown()) {
        return 0.0f;
    }
    return static_cast<float>(*_areaReadyAt - _clock);
}

void ComboTracker::startAreaCooldown() {
    _areaReadyAt = _clock + areaCooldownSeconds();
}

} // namespace game

} // namespace reone
