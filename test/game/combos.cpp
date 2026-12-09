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

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

#include "reone/game/action/attackobject.h"
#include "reone/game/attack.h"
#include "reone/game/combat.h"
#include "reone/game/combos.h"
#include "reone/game/d20/class.h"
#include "reone/game/d20/classes.h"
#include "reone/game/effect/damage.h"
#include "reone/game/game.h"
#include "reone/game/object/area.h"
#include "reone/game/object/creature.h"
#include "reone/game/object/module.h"
#include "reone/game/party.h"
#include "reone/graphics/animation.h"
#include "reone/graphics/model.h"
#include "reone/resource/2da.h"
#include "reone/scene/node/model.h"
#include "reone/system/randomutil.h"

#include "../fixtures/engine.h"

using namespace reone;
using namespace reone::game;
using namespace reone::resource;
using namespace testing;

void reone::game::TestGameModule::setCharacterModel(Creature &creature) {
    creature._modelType = Creature::ModelType::Character;
}

void reone::game::TestGameModule::setSceneNode(Object &object, std::shared_ptr<scene::SceneNode> node) {
    object._sceneNode = std::move(node);
}

// Rules and registry

TEST(ComboMovesets, MapsWieldTypesToFamilies) {
    EXPECT_EQ(movesetWieldFor(CreatureWieldType::HandToHand), MovesetWield::Unarmed);
    EXPECT_EQ(movesetWieldFor(CreatureWieldType::HandToHandComplex), MovesetWield::Unarmed);
    EXPECT_EQ(movesetWieldFor(CreatureWieldType::SingleSword), MovesetWield::OneHanded);
    EXPECT_EQ(movesetWieldFor(CreatureWieldType::DualSwords), MovesetWield::DualWield);
    EXPECT_EQ(movesetWieldFor(CreatureWieldType::DoubleBladedSword), MovesetWield::DoubleBladed);
    EXPECT_EQ(movesetWieldFor(CreatureWieldType::None), std::nullopt);
    EXPECT_EQ(movesetWieldFor(CreatureWieldType::StunBaton), std::nullopt);
    EXPECT_EQ(movesetWieldFor(CreatureWieldType::BlasterPistol), std::nullopt);
    EXPECT_EQ(movesetWieldFor(CreatureWieldType::DualPistols), std::nullopt);
    EXPECT_EQ(movesetWieldFor(CreatureWieldType::HeavyWeapon), std::nullopt);
}

TEST(ComboMovesets, OnlySoresuAndJuyoHaveChains) {
    EXPECT_TRUE(ComboMovesets::hasForm(CombatForm::SaberIIISoresu));
    EXPECT_TRUE(ComboMovesets::hasForm(CombatForm::SaberVIIJuyo));
    EXPECT_FALSE(ComboMovesets::hasForm(CombatForm::SaberIShiiCho));
    EXPECT_FALSE(ComboMovesets::hasForm(CombatForm::SaberIIMakashi));
    EXPECT_FALSE(ComboMovesets::hasForm(CombatForm::SaberIVAtaru));
    EXPECT_FALSE(ComboMovesets::hasForm(CombatForm::None));

    for (auto wield : {MovesetWield::Unarmed, MovesetWield::OneHanded,
                       MovesetWield::DualWield, MovesetWield::DoubleBladed}) {
        EXPECT_NE(ComboMovesets::find(CombatForm::SaberIIISoresu, wield), nullptr);
        EXPECT_NE(ComboMovesets::find(CombatForm::SaberVIIJuyo, wield), nullptr);
        EXPECT_EQ(ComboMovesets::find(CombatForm::SaberIShiiCho, wield), nullptr);
    }
}

TEST(ComboMovesets, ChainsEndWithASingleFinisherAndHaveHeavyAndAreaRows) {
    for (auto form : {CombatForm::SaberIIISoresu, CombatForm::SaberVIIJuyo}) {
        for (auto wield : {MovesetWield::Unarmed, MovesetWield::OneHanded,
                           MovesetWield::DualWield, MovesetWield::DoubleBladed}) {
            const ComboChain *chain = ComboMovesets::find(form, wield);
            ASSERT_NE(chain, nullptr);
            ASSERT_GE(chain->steps.size(), 3u);
            EXPECT_TRUE(chain->steps.back().finisher);
            for (size_t i = 0; i + 1 < chain->steps.size(); ++i) {
                EXPECT_FALSE(chain->steps[i].finisher);
                EXPECT_FALSE(chain->steps[i].animRows.empty());
                EXPECT_FALSE(chain->steps[i].engagedAnimRows.empty());
            }
            EXPECT_GT(chain->heavyRow, 0);
            EXPECT_GT(chain->areaRow, 0);
            EXPECT_NE(chain->heavyRow, chain->areaRow);
        }
    }
}

namespace {

std::vector<int> lightRows(const ComboChain &chain, bool engaged = false) {
    std::vector<int> rows;
    for (const auto &step : chain.steps) {
        rows.push_back((engaged ? step.engagedAnimRows : step.animRows).front());
    }
    return rows;
}

} // namespace

// The rows of animation-grounding.md section 6 (section 12 for the
// double-bladed family).
TEST(ComboMovesets, FormMovesetsUseTheGroundedRows) {
    struct Expected {
        CombatForm form;
        MovesetWield wield;
        std::vector<int> light;
        std::vector<int> engaged;
        int heavy;
        int area;
    };
    const std::vector<Expected> expected {
        {CombatForm::SaberIIISoresu, MovesetWield::OneHanded, {122, 410, 123}, {126, 126, 125}, 395, 123},
        {CombatForm::SaberIIISoresu, MovesetWield::DualWield, {454, 205, 204}, {208, 208, 207}, 436, 452},
        {CombatForm::SaberIIISoresu, MovesetWield::DoubleBladed, {431, 164, 163}, {167, 167, 166}, 417, 432},
        {CombatForm::SaberIIISoresu, MovesetWield::Unarmed, {522, 524, 521}, {528, 528, 527}, 480, 497},
        {CombatForm::SaberVIIJuyo, MovesetWield::OneHanded, {123, 410, 412, 411}, {125, 126, 125, 126}, 397, 412},
        {CombatForm::SaberVIIJuyo, MovesetWield::DualWield, {205, 452, 454, 453}, {207, 208, 207, 208}, 197, 453},
        {CombatForm::SaberVIIJuyo, MovesetWield::DoubleBladed, {163, 432, 431, 433}, {166, 167, 166, 167}, 418, 432},
        {CombatForm::SaberVIIJuyo, MovesetWield::Unarmed, {522, 524, 525, 521}, {527, 528, 527, 528}, 501, 497},
    };
    for (const auto &row : expected) {
        const ComboChain *chain = ComboMovesets::find(row.form, row.wield);
        ASSERT_NE(chain, nullptr);
        EXPECT_EQ(lightRows(*chain), row.light);
        EXPECT_EQ(lightRows(*chain, true), row.engaged);
        EXPECT_EQ(chain->heavyRow, row.heavy);
        EXPECT_EQ(chain->areaRow, row.area);
    }
}

TEST(ComboMovesets, BaseMovesetsUseRowsBothGamesHave) {
    const ComboChain &oneHanded = ComboMovesets::base(MovesetWield::OneHanded, false);
    EXPECT_EQ(lightRows(oneHanded), (std::vector<int> {122, 123, 122}));
    EXPECT_EQ(lightRows(oneHanded, true), (std::vector<int> {125, 126, 125}));
    EXPECT_EQ(oneHanded.heavyRow, 115);
    EXPECT_EQ(oneHanded.areaRow, 114);

    const ComboChain &doubleBladed = ComboMovesets::base(MovesetWield::DoubleBladed, false);
    EXPECT_EQ(lightRows(doubleBladed), (std::vector<int> {163, 164, 163}));
    EXPECT_EQ(lightRows(doubleBladed, true), (std::vector<int> {166, 167, 166}));
    EXPECT_EQ(doubleBladed.heavyRow, 156);
    EXPECT_EQ(doubleBladed.areaRow, 155);

    const ComboChain &dual = ComboMovesets::base(MovesetWield::DualWield, false);
    EXPECT_EQ(lightRows(dual), (std::vector<int> {204, 205, 204}));
    EXPECT_EQ(lightRows(dual, true), (std::vector<int> {207, 208, 207}));
    EXPECT_EQ(dual.heavyRow, 197);
    EXPECT_EQ(dual.areaRow, 196);

    // The armed families do not depend on the complex unarmed animations.
    EXPECT_EQ(&ComboMovesets::base(MovesetWield::OneHanded, true), &oneHanded);

    const ComboChain &simpleUnarmed = ComboMovesets::base(MovesetWield::Unarmed, false);
    EXPECT_EQ(lightRows(simpleUnarmed), (std::vector<int> {248, 247, 248, 247}));
    EXPECT_EQ(lightRows(simpleUnarmed, true), (std::vector<int> {248, 247, 248, 247}));
    EXPECT_EQ(simpleUnarmed.heavyRow, 247);
    EXPECT_EQ(simpleUnarmed.areaRow, -1);

    const ComboChain &complexUnarmed = ComboMovesets::base(MovesetWield::Unarmed, true);
    EXPECT_EQ(lightRows(complexUnarmed), (std::vector<int> {524, 522, 521}));
    EXPECT_EQ(lightRows(complexUnarmed, true), (std::vector<int> {527, 528, 527}));
    EXPECT_EQ(complexUnarmed.heavyRow, 500);
    EXPECT_EQ(complexUnarmed.areaRow, 497);

    for (const ComboChain *chain : {&oneHanded, &doubleBladed, &dual, &simpleUnarmed, &complexUnarmed}) {
        ASSERT_FALSE(chain->steps.empty());
        EXPECT_TRUE(chain->steps.back().finisher);
    }
}

TEST(ComboMovesets, LookupTakesTheFormMovesetElseTheBase) {
    for (auto wield : {MovesetWield::OneHanded, MovesetWield::DualWield, MovesetWield::DoubleBladed, MovesetWield::Unarmed}) {
        // A form with a moveset.
        EXPECT_EQ(&ComboMovesets::forAttacker(CombatForm::SaberIIISoresu, wield, true),
                  ComboMovesets::find(CombatForm::SaberIIISoresu, wield));
        EXPECT_EQ(&ComboMovesets::forAttacker(CombatForm::SaberVIIJuyo, wield, true),
                  ComboMovesets::find(CombatForm::SaberVIIJuyo, wield));
        // No form, and a form without a moveset.
        EXPECT_EQ(&ComboMovesets::forAttacker(CombatForm::None, wield, true), &ComboMovesets::base(wield, true));
        EXPECT_EQ(&ComboMovesets::forAttacker(CombatForm::SaberIShiiCho, wield, true), &ComboMovesets::base(wield, true));
    }
    // Unarmed without the complex unarmed animations: the base moveset even with a form.
    EXPECT_EQ(&ComboMovesets::forAttacker(CombatForm::SaberIIISoresu, MovesetWield::Unarmed, false),
              &ComboMovesets::base(MovesetWield::Unarmed, false));
    // Armed, the complex unarmed animations do not matter.
    EXPECT_EQ(&ComboMovesets::forAttacker(CombatForm::SaberIIISoresu, MovesetWield::OneHanded, false),
              ComboMovesets::find(CombatForm::SaberIIISoresu, MovesetWield::OneHanded));
}

TEST(ComboRules, VerbNamesRoundTrip) {
    for (auto verb : {ComboVerb::Light, ComboVerb::Heavy, ComboVerb::Area}) {
        EXPECT_EQ(parseComboVerb(comboVerbName(verb)), verb);
    }
    EXPECT_EQ(parseComboVerb("light"), ComboVerb::Light);
    EXPECT_EQ(parseComboVerb("heavy"), ComboVerb::Heavy);
    EXPECT_EQ(parseComboVerb("area"), ComboVerb::Area);
    EXPECT_EQ(parseComboVerb("power"), std::nullopt);
}

TEST(ComboRules, HeavyBonusGrowsWithChainStepsUpToTheCap) {
    EXPECT_EQ(ComboRules::heavyDamageBonus(0), 2);
    EXPECT_EQ(ComboRules::heavyDamageBonus(1), 4);
    EXPECT_EQ(ComboRules::heavyDamageBonus(2), 6);
    EXPECT_EQ(ComboRules::heavyDamageBonus(3), 6);
    EXPECT_EQ(ComboRules::heavyDamageBonus(10), 6);
    EXPECT_EQ(ComboRules::heavyDamageBonus(-1), 2);
}

TEST(ComboRules, AreaDamageIsHalfRoundedDownAndAtLeastOne) {
    EXPECT_EQ(ComboRules::areaDamage(10), 5);
    EXPECT_EQ(ComboRules::areaDamage(9), 4);
    EXPECT_EQ(ComboRules::areaDamage(2), 1);
    EXPECT_EQ(ComboRules::areaDamage(1), 1);
    EXPECT_EQ(ComboRules::areaDamage(0), 0);
}

TEST(ComboRules, WindowAndCooldownComeFromTheRoundLength) {
    EXPECT_FLOAT_EQ(ComboTracker::windowSeconds(), ComboRules::kChainWindowRounds * CombatRound::kDuration);
    EXPECT_FLOAT_EQ(ComboTracker::areaCooldownSeconds(), ComboRules::kAreaCooldownRounds * CombatRound::kDuration);
    // A chain must survive one swing a round, and a round held by an engaged
    // partner's swing pause.
    EXPECT_GT(ComboTracker::windowSeconds(), CombatRound::kDuration + 1.5f);
}

TEST(DamagePacketScale, ScalesComponentsToTheTotal) {
    DamagePacket packet;
    packet.addPhysicalBase(7, DamageType::Bludgeoning);
    packet.addBonus(3, DamageType::Bludgeoning);
    ASSERT_EQ(10, packet.total());

    packet.scaleTotalTo(5);
    EXPECT_EQ(5, packet.total());

    DamagePacket odd;
    odd.addPhysicalBase(5, DamageType::Bludgeoning);
    odd.addBonus(2, DamageType::Fire);
    odd.scaleTotalTo(ComboRules::areaDamage(odd.total()));
    EXPECT_EQ(3, odd.total());

    DamagePacket small;
    small.addPhysicalBase(1, DamageType::Bludgeoning);
    small.scaleTotalTo(ComboRules::areaDamage(small.total()));
    EXPECT_EQ(1, small.total());
}

// The tracker

namespace {

ComboChain threeStepChain() {
    ComboChain chain;
    chain.steps = {ComboStep {{1}}, ComboStep {{2}}, ComboStep {{3}, {}, true}};
    return chain;
}

} // namespace

TEST(ComboTracker, AdvancesLightChainAndWrapsAtFinisher) {
    ComboTracker tracker;
    const auto chain = threeStepChain();

    EXPECT_FALSE(tracker.active());
    EXPECT_EQ(tracker.step(), -1);
    EXPECT_EQ(tracker.stepsCompleted(), 0);

    EXPECT_EQ(tracker.advanceLight(chain), 0);
    EXPECT_EQ(tracker.stepsCompleted(), 1);
    tracker.tick(CombatRound::kDuration);
    EXPECT_EQ(tracker.advanceLight(chain), 1);
    tracker.tick(CombatRound::kDuration);
    EXPECT_EQ(tracker.advanceLight(chain), 2);
    EXPECT_EQ(tracker.stepsCompleted(), 3);
    tracker.tick(CombatRound::kDuration);
    // The finisher ends the chain; the next light attack restarts at step 0.
    EXPECT_EQ(tracker.advanceLight(chain), 0);
}

TEST(ComboTracker, EmptyChainPlaysNothing) {
    ComboTracker tracker;
    ComboChain chain;
    EXPECT_EQ(tracker.advanceLight(chain), -1);
    EXPECT_FALSE(tracker.active());
}

// Fault 1: the window was the round length and compared with '>', so a swing
// a full round after the last one could lapse the chain.
TEST(ComboTracker, ChainSurvivesOneSwingARound) {
    ComboTracker tracker;
    const auto chain = threeStepChain();

    tracker.advanceLight(chain);
    tracker.tick(CombatRound::kDuration);
    EXPECT_FALSE(tracker.expired());
    EXPECT_EQ(tracker.advanceLight(chain), 1);
}

TEST(ComboTracker, ChainSurvivesARoundHeldByAPartnersSwing) {
    ComboTracker tracker;
    const auto chain = threeStepChain();

    tracker.advanceLight(chain);
    // A round, plus an engaged partner's swing pause holding it.
    tracker.tick(CombatRound::kDuration + 1.5f);
    EXPECT_FALSE(tracker.expired());
    EXPECT_EQ(tracker.advanceLight(chain), 1);
}

TEST(ComboTracker, ChainLapsesAfterAFullIdleRound) {
    ComboTracker tracker;
    const auto chain = threeStepChain();

    tracker.advanceLight(chain);
    tracker.tick(CombatRound::kDuration);
    tracker.advanceLight(chain);
    EXPECT_EQ(tracker.step(), 1);

    tracker.tick(ComboTracker::windowSeconds());
    EXPECT_FALSE(tracker.expired());
    tracker.tick(0.05f);
    EXPECT_TRUE(tracker.expired());
    EXPECT_EQ(tracker.stepsCompleted(), 0);
    // Past the window the chain restarts instead of continuing.
    EXPECT_EQ(tracker.advanceLight(chain), 0);
}

TEST(ComboTracker, ClockIgnoresNegativeTime) {
    ComboTracker tracker;
    tracker.tick(1.0f);
    tracker.tick(-5.0f);
    EXPECT_DOUBLE_EQ(tracker.clock(), 1.0);
}

TEST(ComboTracker, HeavyOrAreaAttackEndsChain) {
    ComboTracker tracker;
    const auto chain = threeStepChain();

    tracker.advanceLight(chain);
    tracker.advanceLight(chain);
    tracker.endChain();
    EXPECT_FALSE(tracker.active());
    EXPECT_EQ(tracker.stepsCompleted(), 0);
    EXPECT_EQ(tracker.advanceLight(chain), 0);
}

TEST(ComboTracker, ForcePowerBreaksChainUntilItsAnimationEnds) {
    ComboTracker tracker;
    const auto chain = threeStepChain();

    tracker.advanceLight(chain);
    tracker.advanceLight(chain);
    tracker.breakByForcePower();
    EXPECT_TRUE(tracker.breakPending());
    // While the power runs the chain gives nothing.
    EXPECT_EQ(tracker.stepsCompleted(), 0);
    EXPECT_EQ(ComboRules::heavyDamageBonus(tracker.stepsCompleted()), ComboRules::kHeavyDamageBonus);

    tracker.concludeBreak();
    EXPECT_FALSE(tracker.breakPending());
    EXPECT_FALSE(tracker.active());
    // The next attack starts fresh.
    EXPECT_EQ(tracker.advanceLight(chain), 0);
}

TEST(ComboTracker, LightAttackDuringABreakRestartsTheChain) {
    ComboTracker tracker;
    const auto chain = threeStepChain();

    tracker.advanceLight(chain);
    tracker.advanceLight(chain);
    tracker.breakByForcePower();
    EXPECT_EQ(tracker.advanceLight(chain), 0);
    EXPECT_FALSE(tracker.breakPending());
}

TEST(ComboTracker, ForcePowerWithoutActiveChainIsNoOp) {
    ComboTracker tracker;
    tracker.breakByForcePower();
    EXPECT_FALSE(tracker.breakPending());
    tracker.concludeBreak();
    EXPECT_FALSE(tracker.active());
}

TEST(ComboTracker, FormChangeResetsChain) {
    ComboTracker tracker;
    const auto chain = threeStepChain();

    tracker.setForm(CombatForm::SaberIIISoresu);
    tracker.advanceLight(chain);
    tracker.advanceLight(chain);
    tracker.setForm(CombatForm::SaberVIIJuyo);
    EXPECT_FALSE(tracker.active());
    EXPECT_EQ(tracker.form(), CombatForm::SaberVIIJuyo);
    // The same form again keeps the chain.
    tracker.advanceLight(chain);
    tracker.setForm(CombatForm::SaberVIIJuyo);
    EXPECT_TRUE(tracker.active());
}

TEST(ComboTracker, AreaCooldownRunsForThreeRounds) {
    ComboTracker tracker;
    EXPECT_FALSE(tracker.areaCoolingDown());
    tracker.startAreaCooldown();
    EXPECT_TRUE(tracker.areaCoolingDown());
    EXPECT_FLOAT_EQ(tracker.areaCooldownLeft(), ComboTracker::areaCooldownSeconds());
    tracker.tick(2 * CombatRound::kDuration);
    EXPECT_TRUE(tracker.areaCoolingDown());
    tracker.tick(CombatRound::kDuration);
    EXPECT_FALSE(tracker.areaCoolingDown());
    EXPECT_EQ(tracker.areaCooldownLeft(), 0.0f);
}

// Through the attack path: a TSL game, combo combat on, an unarmed attacker
// with complex unarmed animations and a character model in Soresu.

namespace {

// A Jedi Guardian class whose tables carry only what loading a class reads.
struct JediClass {
    NiceMock<MockStrings> strings;
    NiceMock<MockTwoDAs> twoDas;
    Classes classes {strings, twoDas};
    std::shared_ptr<CreatureClass> clazz;

    JediClass() {
        auto empty = std::shared_ptr<TwoDA>(TwoDA::Builder().build());
        TwoDA::Builder saves;
        saves.columns({"level", "fortsave", "refsave", "willsave"}).row({"1", "0", "0", "0"});
        TwoDA::Builder attacks;
        attacks.columns({"bab"}).row({"0"});
        TwoDA::Builder defenses;
        defenses.columns({"def"}).row({"2"}).row({"2"});
        ON_CALL(twoDas, get("skills")).WillByDefault(Return(empty));
        ON_CALL(twoDas, get("save")).WillByDefault(Return(std::shared_ptr<TwoDA>(saves.build())));
        ON_CALL(twoDas, get("attack")).WillByDefault(Return(std::shared_ptr<TwoDA>(attacks.build())));
        ON_CALL(twoDas, get("acbonus")).WillByDefault(Return(std::shared_ptr<TwoDA>(defenses.build())));

        TwoDA::Builder table;
        table.columns({"name", "description", "hitdie", "skillpointbase",
                       "str", "dex", "con", "int", "wis", "cha",
                       "skillstable", "savingthrowtable", "attackbonustable",
                       "armorclasscolumn", "featstable", "featgain", "spellgaintable"})
            .row({"0", "0", "12", "0",
                  "10", "10", "10", "10", "10", "10",
                  "unused", "save", "attack", "def", "", "", ""});
        clazz = std::make_shared<CreatureClass>(ClassType::JediGuardian, classes, strings, twoDas);
        clazz->load(*table.build(), 0);
    }
};

struct ComboAttackFixture : Test {
    void SetUp() override {
        setUp(GameID::TSL);
    }

    // KOTOR II: a Soresu attacker with the complex unarmed animations. The
    // first KOTOR: no form and no complex unarmed animations, as there.
    void setUp(GameID gameId) {
        engine.init();
        // Creatures added to the area reach for the scene graph.
        ON_CALL(engine.sceneModule().graphs(), get(_)).WillByDefault(ReturnRef(sceneGraph));
        // Attack and defense include the racial ability adjustments.
        ON_CALL(engine.resourceModule().twoDas(), get("racialtypes"))
            .WillByDefault(Return(std::shared_ptr<TwoDA>(TwoDA::Builder()
                                                             .columns({"stradjust", "dexadjust", "conadjust", "intadjust", "wisadjust", "chaadjust"})
                                                             .row({"0", "0", "0", "0", "0", "0"})
                                                             .build())));
        engine.initCombatTables();
        ON_CALL(engine.gameModule().reputes(), getIsEnemy(_, _)).WillByDefault(Return(true));
        game = std::make_unique<Game>(gameId, "", engine.options(), engine.services(), console);
        area = game->newArea();
        TestGameModule::setActiveModuleArea(*game, area);
        game->setComboCombat(true);

        attacker = game->newCreature();
        setAbilities(*attacker);
        area->add(attacker);
        // The attacker leads the party, so its rolls are told in the combat feedback.
        game->party().addMember(kNpcPlayer, attacker);
        game->party().setPlayer(attacker);
        TestGameModule::setCharacterModel(*attacker);
        if (gameId == GameID::TSL) {
            attacker->attributes().addFeat(FeatType::ComplexUnarmedAnims);
            attacker->setCurrentForm(CombatForm::SaberIIISoresu);
        }
        attacker->setPosition(glm::vec3(0.0f));

        target = newTarget(glm::vec3(1.0f, 0.0f, 0.0f));

        ON_CALL(animations, getNameById(_)).WillByDefault([](uint32_t id) {
            return "row" + std::to_string(id);
        });
    }

    std::shared_ptr<Creature> newTarget(const glm::vec3 &position) {
        auto creature = game->newCreature();
        setAbilities(*creature);
        area->add(creature);
        creature->setMaxHitPoints(1000);
        creature->setCurrentHitPoints(1000);
        creature->setPosition(position);
        return creature;
    }

    // Give the attacker a model whose only clips are the rows \p rows (named
    // "row<N>", as the mocked animations table names them).
    void setAttackerModelClips(const std::vector<int> &rows) {
        auto rootNode = std::make_shared<graphics::ModelNode>(
            0, "root_node", glm::vec3(0.0f), glm::quat(1.0f, 0.0f, 0.0f, 0.0f), true, nullptr);
        std::vector<std::shared_ptr<graphics::Animation>> clips;
        for (int row : rows) {
            auto animRoot = std::make_shared<graphics::ModelNode>(
                0, "root_node", glm::vec3(0.0f), glm::quat(1.0f, 0.0f, 0.0f, 0.0f), false, nullptr);
            clips.push_back(std::make_shared<graphics::Animation>(
                "row" + std::to_string(row), 1.5f, 0.25f, "root_node", animRoot, std::vector<graphics::Animation::Event>()));
        }
        auto model = std::make_shared<graphics::Model>("attacker", 0, rootNode, clips, "", 1.0f);
        TestGameModule::setSceneNode(*attacker, std::make_shared<scene::ModelSceneNode>(
                                                    model, scene::ModelUsage::Creature, sceneGraph, engine.services().graphics,
                                                    engine.services().audio, engine.services().resource));
    }

    // Ability scores of 10: no ability modifier on the rolls.
    static void setAbilities(Creature &creature) {
        for (auto ability : {Ability::Strength, Ability::Dexterity, Ability::Constitution,
                             Ability::Intelligence, Ability::Wisdom, Ability::Charisma}) {
            creature.attributes().setAbilityScore(ability, 10);
        }
    }

    // One swing through the attack path: rolled, resolved and every hit
    // released and dispatched. The swing's random draws come from \p seed.
    std::optional<PhysicalAttackSwing> swing(ComboVerb verb, uint32_t seed = 7) {
        attacks = std::make_unique<AttackBuffer>();
        attacker->applyAssuredHit();
        setRandomSeed(seed);
        auto result = beginPhysicalAttack(*attacker, *target, animations, *attacks, FeatType::Invalid, true, true, verb);
        if (!result) {
            return result;
        }
        attacks->resolve(*attacker, *target);
        attacks->prepareMeleeSequence(animations, result->animations);
        attacks->signalReadyMelee(1500, true, *game, engine.services(), *attacker, *target);
        attacks->signalReadyAreaVictims(1500, true, *game, engine.services(), *attacker);
        game->module()->dispatchDueSavedEvents();
        return result;
    }

    // The damage a swing deals its target, from a full target.
    int swingDamage(ComboVerb verb, uint32_t seed = 7) {
        target->setCurrentHitPoints(1000);
        swing(verb, seed);
        return 1000 - target->currentHitPoints();
    }

    // The next round: the tracker's clock moves on by a round.
    void nextRound() {
        attacker->comboTracker().tick(CombatRound::kDuration);
    }

    bool combatFeedbackContains(const std::string &text) const {
        for (const auto &entry : game->messageLog().entries()) {
            if (entry.text.find(text) != std::string::npos) {
                return true;
            }
        }
        return false;
    }

    TestEngine engine;
    NiceMock<scene::MockSceneGraph> sceneGraph;
    StubConsole console;
    std::unique_ptr<Game> game;
    std::shared_ptr<Area> area;
    NiceMock<MockAnimations> animations;
    std::unique_ptr<AttackBuffer> attacks;
    std::shared_ptr<Creature> attacker;
    std::shared_ptr<Creature> target;
};

struct K1ComboAttackFixture : ComboAttackFixture {
    void SetUp() override {
        setUp(GameID::KotOR);
    }
};

} // namespace

TEST_F(ComboAttackFixture, LightSwingsWalkTheChainRoundByRoundAndWrap) {
    const auto *chain = ComboMovesets::find(CombatForm::SaberIIISoresu, MovesetWield::Unarmed);
    ASSERT_NE(chain, nullptr);
    ASSERT_EQ(chain->steps.size(), 3u);

    for (int expected : {0, 1, 2, 0}) {
        auto result = swing(ComboVerb::Light);
        ASSERT_TRUE(result);
        EXPECT_EQ(result->comboStep, expected);
        EXPECT_EQ(result->verb, ComboVerb::Light);
        const int row = result->engagedPlaceholder ? chain->steps[expected].engagedAnimRows.front()
                                                   : chain->steps[expected].animRows.front();
        EXPECT_EQ(result->clip, "row" + std::to_string(row));
        nextRound();
    }
}

TEST_F(ComboAttackFixture, ChainKeepsVanillaRowsWithComboCombatOff) {
    game->setComboCombat(false);
    auto result = swing(ComboVerb::Light);
    ASSERT_TRUE(result);
    EXPECT_EQ(result->comboStep, -1);
    EXPECT_FALSE(attacker->comboTracker().active());
}

TEST_F(ComboAttackFixture, FormWithoutAMovesetUsesTheBaseMoveset) {
    const ComboChain &base = ComboMovesets::base(MovesetWield::Unarmed, true);
    for (auto form : {CombatForm::SaberIShiiCho, CombatForm::None}) {
        attacker->setCurrentForm(form);
        bool isBase = false;
        EXPECT_EQ(comboMovesetFor(*attacker, &isBase), &base);
        EXPECT_TRUE(isBase);
        auto light = swing(ComboVerb::Light);
        ASSERT_TRUE(light);
        EXPECT_EQ(light->comboStep, 0);
        const int row = light->engagedPlaceholder ? base.steps[0].engagedAnimRows.front() : base.steps[0].animRows.front();
        EXPECT_EQ(light->clip, "row" + std::to_string(row));
        nextRound();
        auto heavy = swing(ComboVerb::Heavy);
        ASSERT_TRUE(heavy);
        EXPECT_EQ(heavy->verb, ComboVerb::Heavy);
        EXPECT_EQ(heavy->clip, "row" + std::to_string(base.heavyRow));
        nextRound();
    }
}

TEST_F(ComboAttackFixture, VerbsFallBackToAPlainAttackWithoutAMovesetRow) {
    // Unarmed without the complex unarmed animations: no area row.
    attacker->attributes().removeFeat(FeatType::ComplexUnarmedAnims);
    EXPECT_EQ(comboMovesetFor(*attacker), &ComboMovesets::base(MovesetWield::Unarmed, false));
    EXPECT_EQ(availableComboVerb(*attacker, ComboVerb::Heavy), ComboVerb::Heavy);
    EXPECT_EQ(availableComboVerb(*attacker, ComboVerb::Area), ComboVerb::Light);
    auto result = swing(ComboVerb::Area);
    ASSERT_TRUE(result);
    EXPECT_EQ(result->verb, ComboVerb::Light);
    EXPECT_EQ(attacks->comboTerms().verb, ComboVerb::Light);

    // Combo combat off: no moveset at all.
    attacker->attributes().addFeat(FeatType::ComplexUnarmedAnims);
    game->setComboCombat(false);
    EXPECT_EQ(comboMovesetFor(*attacker), nullptr);
    EXPECT_EQ(availableComboVerb(*attacker, ComboVerb::Heavy), ComboVerb::Light);
    EXPECT_EQ(availableComboVerb(*attacker, ComboVerb::Area), ComboVerb::Light);
}

// A moveset clip the attacker's model lacks: the swing plays the vanilla row
// and the verb's rules still apply.
TEST_F(ComboAttackFixture, ClipTheModelLacksPlaysTheVanillaRow) {
    const auto *chain = ComboMovesets::find(CombatForm::SaberIIISoresu, MovesetWield::Unarmed);
    ASSERT_NE(chain, nullptr);
    auto expectFallback = [](const PhysicalAttackSwing &result) {
        EXPECT_GE(result.comboFallbackRow, 0);
        EXPECT_EQ(result.clip, "row" + std::to_string(result.comboFallbackRow));
    };

    // A model without any of the moveset's clips.
    setAttackerModelClips({0});
    auto light = swing(ComboVerb::Light);
    ASSERT_TRUE(light);
    EXPECT_EQ(light->comboStep, 0);
    expectFallback(*light);
    nextRound();
    light = swing(ComboVerb::Light);
    ASSERT_TRUE(light);
    EXPECT_EQ(light->comboStep, 1);
    expectFallback(*light);
    EXPECT_EQ(attacker->comboTracker().stepsCompleted(), 2);
    nextRound();

    auto heavy = swing(ComboVerb::Heavy);
    ASSERT_TRUE(heavy);
    EXPECT_EQ(heavy->verb, ComboVerb::Heavy);
    expectFallback(*heavy);
    EXPECT_EQ(attacks->comboTerms().damageBonus, ComboRules::heavyDamageBonus(2));
    nextRound();

    auto other = newTarget(glm::vec3(0.0f, 1.0f, 0.0f));
    auto area = swing(ComboVerb::Area);
    ASSERT_TRUE(area);
    EXPECT_EQ(area->verb, ComboVerb::Area);
    expectFallback(*area);
    EXPECT_TRUE(attacks->comboTerms().halfDamage);
    ASSERT_EQ(attacks->areaVictimCount(), 1u);
    EXPECT_EQ(attacks->areaVictim(0), other);

    // A model with the moveset's clips plays them.
    std::vector<int> rows {chain->heavyRow, chain->areaRow};
    for (const auto &step : chain->steps) {
        rows.push_back(step.animRows.front());
        rows.push_back(step.engagedAnimRows.front());
    }
    setAttackerModelClips(rows);
    attacker->comboTracker().endChain();
    light = swing(ComboVerb::Light);
    ASSERT_TRUE(light);
    EXPECT_EQ(light->comboStep, 0);
    EXPECT_EQ(light->comboFallbackRow, -1);
    const int row = light->engagedPlaceholder ? chain->steps[0].engagedAnimRows.front() : chain->steps[0].animRows.front();
    EXPECT_EQ(light->clip, "row" + std::to_string(row));
}

// The first KOTOR has no forms: an attacker there walks the base chain.
TEST_F(K1ComboAttackFixture, AttackerWithoutAFormWalksTheBaseChain) {
    const ComboChain &base = ComboMovesets::base(MovesetWield::Unarmed, false);
    ASSERT_EQ(comboMovesetFor(*attacker), &base);
    ASSERT_EQ(base.steps.size(), 4u);

    for (int expected : {0, 1, 2, 3, 0}) {
        auto result = swing(ComboVerb::Light);
        ASSERT_TRUE(result);
        EXPECT_EQ(result->comboStep, expected);
        const int row = result->engagedPlaceholder ? base.steps[expected].engagedAnimRows.front()
                                                   : base.steps[expected].animRows.front();
        EXPECT_EQ(result->clip, "row" + std::to_string(row));
        nextRound();
    }

    // A light step, then a heavy: the heavy row and the bonus for the steps before it.
    swing(ComboVerb::Light);
    nextRound();
    const int stepsBefore = attacker->comboTracker().stepsCompleted();
    EXPECT_GT(stepsBefore, 0);
    auto heavy = swing(ComboVerb::Heavy);
    ASSERT_TRUE(heavy);
    EXPECT_EQ(heavy->verb, ComboVerb::Heavy);
    EXPECT_EQ(heavy->clip, "row" + std::to_string(base.heavyRow));
    EXPECT_EQ(attacks->comboTerms().damageBonus, ComboRules::heavyDamageBonus(stepsBefore));

    // No area clip: the area attack is a plain light attack.
    EXPECT_EQ(availableComboVerb(*attacker, ComboVerb::Area), ComboVerb::Light);
}

TEST_F(ComboAttackFixture, HeavyBonusGrowsWithTheChainBeforeIt) {
    const auto *chain = ComboMovesets::find(CombatForm::SaberIIISoresu, MovesetWield::Unarmed);

    // No chain: the base bonus, the heavy clip, one strike, and the chain stays ended.
    auto heavy = swing(ComboVerb::Heavy);
    ASSERT_TRUE(heavy);
    EXPECT_EQ(heavy->verb, ComboVerb::Heavy);
    EXPECT_EQ(heavy->clip, "row" + std::to_string(chain->heavyRow));
    EXPECT_EQ(attacks->attackCount(), 1u);
    EXPECT_EQ(attacks->comboTerms().attackModifier, ComboRules::kHeavyAttackModifier);
    EXPECT_EQ(attacks->comboTerms().damageBonus, 2);
    EXPECT_FALSE(attacker->comboTracker().active());

    // After step 0: +4.
    nextRound();
    swing(ComboVerb::Light);
    nextRound();
    swing(ComboVerb::Heavy);
    EXPECT_EQ(attacks->comboTerms().damageBonus, 4);

    // After steps 0 and 1: +6.
    nextRound();
    swing(ComboVerb::Light);
    nextRound();
    swing(ComboVerb::Light);
    nextRound();
    swing(ComboVerb::Heavy);
    EXPECT_EQ(attacks->comboTerms().damageBonus, 6);

    // After the whole chain: still +6, the cap.
    for (int i = 0; i < 3; ++i) {
        nextRound();
        swing(ComboVerb::Light);
    }
    nextRound();
    swing(ComboVerb::Heavy);
    EXPECT_EQ(attacks->comboTerms().damageBonus, 6);

    // The heavy attack ended the chain: the next light attack is step 0.
    nextRound();
    auto light = swing(ComboVerb::Light);
    EXPECT_EQ(light->comboStep, 0);
}

TEST_F(ComboAttackFixture, HeavyBonusReachesTheDamageDealt) {
    // The same dice, the same hit: the heavy strike deals its bonus more.
    const int light = swingDamage(ComboVerb::Light, 11);
    attacker->comboTracker().endChain();
    const int heavyAlone = swingDamage(ComboVerb::Heavy, 11);
    EXPECT_EQ(heavyAlone, light + 2);

    nextRound();
    swing(ComboVerb::Light, 3);
    nextRound();
    swing(ComboVerb::Light, 3);
    nextRound();
    const int heavyAfterTwo = swingDamage(ComboVerb::Heavy, 11);
    EXPECT_EQ(heavyAfterTwo, light + 6);
}

TEST_F(ComboAttackFixture, HeavyRollNamesItsModifierInTheCombatFeedback) {
    // The talk table's named attack term, "name: value" (strref 42318).
    ON_CALL(engine.resourceModule().strings(), getText(42318)).WillByDefault(Return(" <CUSTOM0>: <CUSTOM1>"));
    // A roll that is neither a natural 1 nor a natural 20 tells its terms.
    for (uint32_t seed = 1; seed < 40 && !combatFeedbackContains("Heavy attack: -2"); ++seed) {
        attacker->comboTracker().endChain();
        swing(ComboVerb::Heavy, seed);
    }
    EXPECT_TRUE(combatFeedbackContains("Heavy attack: -2"));
}

TEST_F(ComboAttackFixture, AreaStrikesEveryHostileInReachAtHalfDamage) {
    auto near = newTarget(glm::vec3(0.0f, 2.5f, 0.0f));
    auto far = newTarget(glm::vec3(0.0f, 3.5f, 0.0f));
    auto friendly = newTarget(glm::vec3(-1.0f, 0.0f, 0.0f));
    ON_CALL(engine.gameModule().reputes(), getIsEnemy(_, _)).WillByDefault([&](const Creature &, const Creature &other) {
        return &other != friendly.get();
    });

    const int light = swingDamage(ComboVerb::Light, 11);
    attacker->comboTracker().endChain();
    near->setCurrentHitPoints(1000);

    const auto *chain = ComboMovesets::find(CombatForm::SaberIIISoresu, MovesetWield::Unarmed);
    target->setCurrentHitPoints(1000);
    auto area = swing(ComboVerb::Area, 11);
    ASSERT_TRUE(area);
    EXPECT_EQ(area->verb, ComboVerb::Area);
    EXPECT_EQ(area->clip, "row" + std::to_string(chain->areaRow));
    EXPECT_EQ(attacks->comboTerms().attackModifier, ComboRules::kAreaAttackModifier);
    EXPECT_TRUE(attacks->comboTerms().halfDamage);

    // The main target takes half the damage the same dice dealt in a light swing.
    EXPECT_EQ(1000 - target->currentHitPoints(), ComboRules::areaDamage(light));
    // The hostile in reach has a roll of its own and is struck; the one out of
    // reach and the friend are not.
    ASSERT_EQ(attacks->areaVictimCount(), 1u);
    EXPECT_EQ(attacks->areaVictim(0), near);
    EXPECT_LT(near->currentHitPoints(), 1000);
    EXPECT_EQ(far->currentHitPoints(), 1000);
    EXPECT_EQ(friendly->currentHitPoints(), 1000);
    EXPECT_FALSE(attacker->comboTracker().active());
}

TEST_F(ComboAttackFixture, AreaWithoutAForcePoolWaitsThreeRounds) {
    ASSERT_EQ(attacker->maxForcePoints(), 0);

    auto first = swing(ComboVerb::Area);
    ASSERT_TRUE(first);
    EXPECT_EQ(first->verb, ComboVerb::Area);
    EXPECT_TRUE(attacker->comboTracker().areaCoolingDown());

    // Refused: a plain attack, and the combat feedback says why.
    nextRound();
    auto refused = swing(ComboVerb::Area);
    ASSERT_TRUE(refused);
    EXPECT_EQ(refused->verb, ComboVerb::Light);
    EXPECT_EQ(refused->comboStep, 0);
    EXPECT_TRUE(combatFeedbackContains("Area attack is ready again in 2 rounds"));

    nextRound();
    nextRound();
    auto again = swing(ComboVerb::Area);
    ASSERT_TRUE(again);
    EXPECT_EQ(again->verb, ComboVerb::Area);
}

TEST_F(ComboAttackFixture, AreaWithAForcePoolCostsForcePoints) {
    JediClass jedi;
    attacker->attributes().addClassLevels(jedi.clazz.get(), 1);
    attacker->attributes().addFeat(FeatType::ForceSensitive);
    ASSERT_GT(attacker->maxForcePoints(), ComboRules::kAreaForceCost);
    attacker->setCurrentForcePoints(15);

    auto paid = swing(ComboVerb::Area);
    ASSERT_TRUE(paid);
    EXPECT_EQ(paid->verb, ComboVerb::Area);
    EXPECT_EQ(attacker->currentForce(), 5);
    // An attacker with a Force pool has no cooldown.
    EXPECT_FALSE(attacker->comboTracker().areaCoolingDown());

    nextRound();
    auto refused = swing(ComboVerb::Area);
    ASSERT_TRUE(refused);
    EXPECT_EQ(refused->verb, ComboVerb::Light);
    EXPECT_EQ(attacker->currentForce(), 5);
    EXPECT_TRUE(combatFeedbackContains("Area attack needs 10 Force points (5 left)"));
}

TEST_F(ComboAttackFixture, ForcePowerMidChainRestartsTheChainWithNoBonus) {
    swing(ComboVerb::Light);
    nextRound();
    auto second = swing(ComboVerb::Light);
    EXPECT_EQ(second->comboStep, 1);

    // A power starts in the attacker's next round and runs to its end.
    attacker->comboTracker().breakByForcePower();
    EXPECT_EQ(attacker->comboTracker().stepsCompleted(), 0);
    nextRound();
    attacker->comboTracker().concludeBreak();

    // The next attack starts at step 0; a heavy attack gains nothing from the
    // chain the power broke.
    nextRound();
    auto after = swing(ComboVerb::Light);
    EXPECT_EQ(after->comboStep, 0);
    attacker->comboTracker().breakByForcePower();
    attacker->comboTracker().concludeBreak();
    swing(ComboVerb::Heavy);
    EXPECT_EQ(attacks->comboTerms().damageBonus, ComboRules::kHeavyDamageBonus);
}

TEST_F(ComboAttackFixture, SwingHoldsTheAttackerSoACastWaitsForTheRoundToEnd) {
    // The attack command on its round, as the action queue runs it: the swing
    // is rolled and the command completes at it.
    auto attack = game->newAction<AttackObjectAction>(target);
    game->combat().addAction(attack, *attacker);
    game->combat().update(0.0f);
    EXPECT_FALSE(game->combat().awaitsRoundEnd(*attacker, std::nullopt));
    swing(ComboVerb::Light);
    attack->complete();

    // A power commanded during the swing waits: CastSpellAction checks this
    // before it starts, so the swing is never cut short.
    EXPECT_TRUE(game->combat().awaitsRoundEnd(*attacker, std::nullopt));
    game->combat().update(1.0f);
    EXPECT_TRUE(game->combat().awaitsRoundEnd(*attacker, std::nullopt));
    game->combat().update(CombatRound::kDuration);
    EXPECT_FALSE(game->combat().awaitsRoundEnd(*attacker, std::nullopt));
}

TEST_F(ComboAttackFixture, CreatureUpdatesRunTheTrackerClock) {
    const double before = attacker->comboTracker().clock();
    attacker->update(0.5f);
    EXPECT_NEAR(attacker->comboTracker().clock() - before, 0.5, 1e-6);
}

TEST_F(ComboAttackFixture, ConsoleTurnsComboCombatOnAndOffAndTellsTheState) {
    TestGameModule::initConsole(*game);

    console.execute("combocombat", {"off"});
    EXPECT_FALSE(game->comboCombat());
    EXPECT_EQ(console.lines.back(), "combocombat: off");
    console.execute("combocombat", {"on"});
    EXPECT_TRUE(game->comboCombat());
    EXPECT_THROW(console.execute("combocombat", {"maybe"}), std::runtime_error);

    swing(ComboVerb::Light);
    console.execute("combostate");
    const auto &line = console.lines.back();
    EXPECT_NE(line.find("comboCombat=1"), std::string::npos) << line;
    EXPECT_NE(line.find("form=260"), std::string::npos) << line;
    EXPECT_NE(line.find("moveset=form step=0/3"), std::string::npos) << line;
    EXPECT_NE(line.find("heavy=heavy area=area"), std::string::npos) << line;

    console.execute("setform", {"264"});
    EXPECT_EQ(attacker->currentForm(), CombatForm::SaberVIIJuyo);
    EXPECT_FALSE(attacker->comboTracker().active());
}
