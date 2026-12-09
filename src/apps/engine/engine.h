/*
 * Copyright (c) 2020-2023 The reone project contributors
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

#include "reone/audio/di/module.h"
#include "reone/game/di/module.h"
#include "reone/game/game.h"
#include "reone/graphics/di/module.h"
#include "reone/graphics/window.h"
#include "reone/gui/di/module.h"
#include "reone/input/event.h"
#include "reone/movie/di/module.h"
#include "reone/resource/di/module.h"
#include "reone/scene/di/module.h"
#include "reone/script/di/module.h"
#include "reone/system/di/module.h"

#include "console.h"
#include "options.h"
#include "profiler.h"

namespace reone {

class Engine : boost::noncopyable {
public:
    Engine(Options &options) :
        _options(options) {
    }

    ~Engine() {
        deinit();
    }

    void init();
    void deinit();

    /**
     * @return exit code
     */
    int run();

private:
    struct CaptureRequest {
        std::filesystem::path path;
        int count {1};
        int index {0};
    };

    struct FrameStates {
        static constexpr int rendered = 0;
        static constexpr int updating = 1;
        static constexpr int updated = 2;
        static constexpr int rendering = 3;
    };

    Options &_options;

    std::unique_ptr<game::OptionsView> _optionsView;
    std::unique_ptr<graphics::Window> _window;

    std::unique_ptr<Clock> _clock;
    std::unique_ptr<SystemModule> _systemModule;
    std::unique_ptr<resource::ResourceModule> _resourceModule;
    std::unique_ptr<graphics::GraphicsModule> _graphicsModule;
    std::unique_ptr<audio::AudioModule> _audioModule;
    std::unique_ptr<movie::MovieModule> _movieModule;
    std::unique_ptr<scene::SceneModule> _sceneModule;
    std::unique_ptr<gui::GUIModule> _guiModule;
    std::unique_ptr<script::ScriptModule> _scriptModule;
    std::unique_ptr<game::GameModule> _gameModule;

    std::unique_ptr<game::ServicesView> _services;
    std::shared_ptr<game::PresentationPointer> _pointer;
    std::unique_ptr<game::Game> _game;
    std::unique_ptr<Profiler> _profiler;
    std::unique_ptr<Console> _console;

    std::queue<input::Event> _events;

    uint64_t _ticks {0};
    std::deque<std::string> _scriptedCommands;
    int _scriptPauseFrames {0};
    std::optional<CaptureRequest> _captureRequest;
    bool _scriptQuitRequested {false};

    bool _showCursor {true};
    bool _relativeMouseMode {false};
    /** Whether the developer overlay holds the mouse while the game's cursor is shown as the system's. */
    bool _overlayHoldsMouse {false};
    /** The system cursors made for the developer overlay's cursors, by ImGui's cursor. */
    std::unordered_map<int, SDL_Cursor *> _overlayCursors;
    /** The mouse buttons pressed over a black bar, by bit, whose releases are not passed on. */
    uint32_t _barPresses {0};

    /** The one pad open, whose events alone are passed on; none while no pad is open. */
    SDL_Gamepad *_gamepad {nullptr};
    SDL_JoystickID _gamepadId {0};
    /** Whether the gamepad subsystem was started at all. */
    bool _gamepadSubsystem {false};
    /** Under --gamepad-virtual, the virtual pad this run attached: the only pad it may open. */
    SDL_JoystickID _virtualPadId {0};

    void processEvents(bool &quit);
    /**
     * Starts the gamepad subsystem only when the Gamepad option is on and the
     * run shows its window, or for a virtual-only test run; says in the log
     * which, or why none.
     */
    void initGamepads();
    /** Whether this run may open the pad: under --gamepad-virtual only its own virtual pad. */
    bool mayOpenGamepad(SDL_JoystickID id) const;
    /** Opens the pad plugged in, in place of any open one: the newest is followed. */
    void openGamepad(SDL_JoystickID id);
    /** Closes the pad removed, if it is the open one, and opens the newest still there. */
    void closeGamepad(SDL_JoystickID id);
    void deinitGamepads();
    /** The console commands that drive the virtual pad: padbutton, padaxis, padremove. */
    void initVirtualPadCommands();
    void initAutomationCommands();
    void processScriptedCommands(bool &quit);
    void captureIfRequested(bool &quit);
    void captureFrame(const std::filesystem::path &path);
    std::filesystem::path numberedCapturePath(const CaptureRequest &request) const;

    void showCursor(bool show);
    void updateSystemCursor();
    void setRelativeMouseMode(bool relative);

    std::optional<input::Event> eventFromSDLEvent(const SDL_Event &sdlEvent) const;
    glm::ivec2 screenFromWindow(float x, float y) const;
    glm::vec2 windowFromScreen(int x, int y) const;
    glm::vec2 windowUnitsPerScreenUnit(const glm::vec4 &area) const;
    glm::vec4 screenAreaInWindow() const;
    bool isOverScreen(float x, float y) const;
};

} // namespace reone
