#pragma once

#include <Windows.h>
#include <SFML/Graphics.hpp>

#include <array>
#include <cmath>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "ControllerInput.h"
#include "MenuFont.h"
#include "SettingsStore.h"

// Applies window options directly; the caller is responsible for saving them.
class SettingsMenu
{
public:
	enum class Action { None, SettingsChanged, MainMenu, Close };

	// Copies persisted values into the menu state and applies window-level options immediately.
	void ApplySettings(const GameSettings& settings, sf::RenderWindow& window)
	{
		verticalSync = settings.verticalSync;
		showFps = settings.showFps;
		controllerEnabled = settings.controllerEnabled;
		controllerDevice = settings.controllerDevice;
		controllerButtons = settings.controllerButtons;
		controllerAxes = settings.controllerAxes;
#if defined(MYRPG_MAP_EDITOR) && !defined(_DEBUG)
		mapEditorEnabled = settings.mapEditorEnabled;
#endif
		const auto found = std::find(GameSettings::fpsLimits.begin(), GameSettings::fpsLimits.end(), settings.fpsLimit);
		fpsLimitIndex = static_cast<std::size_t>(std::distance(GameSettings::fpsLimits.begin(), found));
		window.setVerticalSyncEnabled(verticalSync);
		// VSync disables only the active frame limit; the selected level remains saved.
		window.setFramerateLimit(verticalSync ? 0u : settings.fpsLimit);
	}

	// Returns a snapshot of the current menu settings for persistence or application.
	GameSettings GetSettings() const
	{
		GameSettings settings;
		settings.verticalSync = verticalSync;
		settings.fpsLimit = GameSettings::fpsLimits[fpsLimitIndex];
		settings.showFps = showFps;
		settings.controllerEnabled = controllerEnabled;
		settings.controllerDevice = controllerDevice;
		settings.controllerButtons = controllerButtons;
		settings.controllerAxes = controllerAxes;
#if defined(MYRPG_MAP_EDITOR) && !defined(_DEBUG)
		settings.mapEditorEnabled = mapEditorEnabled;
#endif
		return settings;
	}

	// Opens the settings screen and remembers which parent screen should be restored.
	bool Open(bool fromMainMenu = false, bool fromPauseMenu = false)
	{
		if (!fontLoaded)
		{
			fontLoaded = LoadMenuFont(font);
			if (!fontLoaded)
			{
				return false;
			}
		}

		openedFromMainMenu = fromMainMenu;
		openedFromPauseMenu = fromPauseMenu;
		open = true;
		return true;
	}

	// Closes the screen and cancels any in-progress controller binding.
	void Close() { open = false; binding = false; controllerMenu = false; selected = 0; }

	// Returns whether the settings screen is active.
	bool IsOpen() const { return open; }

	// Returns whether the menu is waiting for controller input.
	bool IsBinding() const { return binding; }

	// Cancels controller binding without changing the existing assignment.
	void CancelBinding() { binding = false; }

	// Returns to general settings and restores the controller-menu entry selection.
	bool BackFromControllerMenu()
	{
		if (!controllerMenu) return false;
		controllerMenu = false;
		selected = 3;
		return true;
	}

	// Assigns a controller button to the selected action, replacing duplicate assignments.
	Action BindButton(unsigned int button)
	{
		if (!binding || button >= sf::Joystick::ButtonCount) return Action::None;
		const auto index = static_cast<std::size_t>(selected - 2);
		for (auto& assigned : controllerButtons)
			if (assigned == static_cast<int>(button)) assigned = -1;
		controllerButtons[index] = static_cast<int>(button);
		if (index < controllerAxes.size()) controllerAxes[index].reset();
		binding = false;
		return Action::SettingsChanged;
	}

	// Binds a direction axis only after it has returned to neutral and crossed the threshold.
	Action BindAxis(sf::Joystick::Axis axis, float position)
	{
		if (!binding || selected < 2 || selected >= 2 + static_cast<int>(controllerDirectionCount)) return Action::None;
		const auto axisIndex = static_cast<std::size_t>(axis);
		if (axisIndex >= axisReady.size()) return Action::None;
		if (std::abs(position) < 25.0f) { axisReady[axisIndex] = true; return Action::None; }
		if (!axisReady[axisIndex] || std::abs(position) <= 50.0f) return Action::None;
		const ControllerAxisBinding assigned{ axis, position > 0.0f ? 1 : -1 };
		for (auto& other : controllerAxes) if (other == assigned) other.reset();
		const auto index = static_cast<std::size_t>(selected - 2);
		controllerAxes[index] = assigned;
		controllerButtons[index] = -1;
		binding = false;
		return Action::SettingsChanged;
	}

	// Handles navigation, setting changes, controller binding, and menu-back actions.
	Action HandleKey(sf::Keyboard::Key key, sf::RenderWindow& window)
	{
		if (binding)
		{
			if (key == sf::Keyboard::Key::Escape) binding = false;
			return Action::None;
		}
		if (key == sf::Keyboard::Key::Escape && controllerMenu)
		{
			BackFromControllerMenu();
			return Action::None;
		}
		if (key == sf::Keyboard::Key::Up || key == sf::Keyboard::Key::Down)
		{
			const int step = key == sf::Keyboard::Key::Down ? 1 : -1;
			const int count = controllerMenu ? ControllerRowCount : GeneralRowCount;
			do { selected = (selected + step + count) % count; } while (!controllerMenu && selected == 1 && verticalSync);
		}
		else if (key == sf::Keyboard::Key::Left || key == sf::Keyboard::Key::Right ||
			key == sf::Keyboard::Key::Enter || key == sf::Keyboard::Key::Space)
		{
			const bool confirm = key == sf::Keyboard::Key::Enter || key == sf::Keyboard::Key::Space;
			if (controllerMenu)
			{
				if (selected == ControllerRowCount - 1)
				{
					if (confirm) BackFromControllerMenu();
					return Action::None;
				}
				if (selected == 1)
				{
					const auto devices = ControllerInput::ConnectedDevices();
					if (devices.empty() && !controllerDevice) return Action::None;
					std::vector<std::optional<ControllerDeviceId>> choices{ std::nullopt };
					for (const auto& device : devices) choices.emplace_back(device.id);
					const auto current = std::find(choices.begin(), choices.end(), controllerDevice);
					const auto index = current == choices.end() ? 0u : static_cast<std::size_t>(std::distance(choices.begin(), current));
					const auto next = key == sf::Keyboard::Key::Left ? (index + choices.size() - 1) % choices.size() :
						(current == choices.end() ? 0u : (index + 1) % choices.size());
					controllerDevice = choices[next];
					return Action::SettingsChanged;
				}
				if (selected > 1)
				{
					if (confirm)
					{
						binding = true;
						axisReady.fill(false);
						const auto joystick = ControllerInput::ActiveJoystick(GetSettings());
						if (joystick)
							for (unsigned int i = 0; i < sf::Joystick::AxisCount; ++i)
							{
								const auto axis = static_cast<sf::Joystick::Axis>(i);
								axisReady[i] = sf::Joystick::hasAxis(*joystick, axis) &&
									std::abs(sf::Joystick::getAxisPosition(*joystick, axis)) < 25.0f;
							}
					}
					return Action::None;
				}
				controllerEnabled = !controllerEnabled;
				return Action::SettingsChanged;
			}
			if (selected == 4) return confirm ? (openedFromMainMenu || openedFromPauseMenu ? Action::Close : Action::MainMenu) : Action::None;
			if (selected == 3)
			{
				if (confirm) { controllerMenu = true; selected = 0; }
				return Action::None;
			}
			if (selected == 1)
			{
				const std::size_t step = key == sf::Keyboard::Key::Left ? GameSettings::fpsLimits.size() - 1 : 1;
				fpsLimitIndex = (fpsLimitIndex + step) % GameSettings::fpsLimits.size();
				window.setFramerateLimit(GameSettings::fpsLimits[fpsLimitIndex]);
			}
			else if (selected == 0)
			{
				verticalSync = !verticalSync;
				window.setVerticalSyncEnabled(verticalSync);
				window.setFramerateLimit(verticalSync ? 0u : GameSettings::fpsLimits[fpsLimitIndex]);
			}
			else showFps = !showFps;
			return Action::SettingsChanged;
		}
		return Action::None;
	}

	// Routes a click to the active settings row using the same action logic as the keyboard.
	Action HandleClick(sf::Vector2f position, sf::Vector2u resolution, sf::RenderWindow& window)
	{
		if (binding) return Action::None;
		const int count = controllerMenu ? ControllerRowCount : GeneralRowCount;
		for (int index = 0; index < count; ++index)
		{
			if (SettingBounds(index, resolution, controllerMenu).contains(position))
			{
				if (!controllerMenu && index == 1 && verticalSync) return Action::None;
				selected = index;
				return HandleKey(sf::Keyboard::Key::Enter, window);
			}
		}
		return Action::None;
	}

	// Draws general or controller settings, including the active binding prompt.
	void Draw(sf::RenderTarget& target, sf::Vector2u resolution) const
	{
		const float width = static_cast<float>(resolution.x);
		const float height = static_cast<float>(resolution.y);

		sf::RectangleShape overlay({ width, height });
		overlay.setFillColor(sf::Color(0, 0, 0, 170));
		target.draw(overlay);

		const float panelHeight = controllerMenu ? 780.0f : 400.0f;
		sf::RectangleShape panel({ 620.0f, panelHeight });
		panel.setOrigin({ 310.0f, panelHeight * 0.5f });
		panel.setPosition({ width * 0.5f, height * 0.5f });
		panel.setFillColor(sf::Color(35, 40, 35));
		panel.setOutlineThickness(2.0f);
		panel.setOutlineColor(sf::Color(190, 170, 120));
		target.draw(panel);

		sf::Text title(font, controllerMenu ? "Controller-Einstellungen" : "Einstellungen", 30);
		title.setPosition({ width * 0.5f - 280.0f, height * 0.5f - panelHeight * 0.5f + 20.0f });
		target.draw(title);

		const int count = controllerMenu ? ControllerRowCount : GeneralRowCount;
		for (int index = 0; index < count; ++index)
		{
			const sf::FloatRect bounds = SettingBounds(index, resolution, controllerMenu);
			sf::RectangleShape row(bounds.size);
			row.setPosition(bounds.position);
			row.setFillColor(sf::Color(50, 55, 45));
			target.draw(row);
			std::string label;
			if (!controllerMenu)
			{
				if (index == 0) label = verticalSync ? "VSync: An" : "VSync: Aus";
				else if (index == 1) label = GameSettings::fpsLimits[fpsLimitIndex] == 0u ? "FPS-Limit: Unbegrenzt" : "FPS-Limit: " + std::to_string(GameSettings::fpsLimits[fpsLimitIndex]);
				else if (index == 2) label = showFps ? "FPS-Anzeige: An" : "FPS-Anzeige: Aus";
				else if (index == 3) label = "Controller-Einstellungen ...";
				else label = openedFromMainMenu || openedFromPauseMenu ? "Zurück" : "Zum Hauptmenü";
			}
			else if (index == 0) label = controllerEnabled ? "Controller: An" : "Controller: Aus";
			else if (index == 1)
			{
				const auto active = ControllerInput::ActiveJoystick(GetSettings());
				if (!controllerDevice) label = active ? "Gerät: Automatisch (verbunden)" : "Gerät: Automatisch (kein Gerät)";
				else
				{
					sf::String name = sf::String::fromUtf8(controllerDevice->name.begin(), controllerDevice->name.end());
					if (name.getSize() > 25) name = name.substring(0, 25) + "...";
					const auto utf8 = name.toUtf8();
					label = "Gerät: " + std::string(utf8.begin(), utf8.end()) + " #" + std::to_string(controllerDevice->occurrence + 1) +
						(active ? "" : " (nicht verbunden)");
				}
			}
			else if (index == ControllerRowCount - 1) label = "Zurück";
			else
			{
				const auto action = static_cast<std::size_t>(index - 2);
				std::string value;
				if (binding && selected == index) value = action < controllerDirectionCount ? "Taste / Richtung betätigen ..." : "Taste drücken ...";
				else if (action < controllerAxes.size() && controllerAxes[action])
				{
					static constexpr std::array<const char*, sf::Joystick::AxisCount> names{ "X", "Y", "Z", "R", "U", "V", "PovX", "PovY" };
					const auto& assigned = *controllerAxes[action];
					value = std::string("Achse ") + names[static_cast<std::size_t>(assigned.axis)] + (assigned.direction > 0 ? " +" : " -");
				}
				else value = controllerButtons[action] < 0 ? "Nicht belegt" : "Taste " + std::to_string(controllerButtons[action]);
				label = std::string(controllerActionNames[action]) + ": " + value;
			}
			sf::Text text(font, sf::String::fromUtf8(label.begin(), label.end()), 20);
			text.setPosition({ bounds.position.x + 8.0f, bounds.position.y + 2.0f });
			text.setFillColor(!controllerMenu && index == 1 && verticalSync ? sf::Color(135, 135, 135) :
				(index == selected ? sf::Color(255, 220, 140) : sf::Color::White));
			target.draw(text);
		}

		sf::Text instructions(font, controllerMenu ?
			L"Hoch / Runter: Auswahl; Enter / Klick: Ändern\nRichtung: Taste, Stick oder Steuerkreuz; Esc: Zurück" :
			(openedFromMainMenu || openedFromPauseMenu ?
			L"Hoch / Runter: Auswahl; Links / Rechts: Ändern\nEnter / Leertaste / Klick: Auswählen\nEsc: Zurück zum übergeordneten Menü" :
			L"Hoch / Runter: Auswahl; Links / Rechts: Ändern\nEnter / Leertaste / Klick: Auswählen\nEsc: Zurück zum Spiel"), 18);
		instructions.setPosition({ width * 0.5f - 280.0f, height * 0.5f + panelHeight * 0.5f - 75.0f });
		target.draw(instructions);
	}

private:
	static constexpr int GeneralRowCount = 5;
	static constexpr int ControllerRowCount = 3 + static_cast<int>(ControllerAction::Count);
	static sf::FloatRect SettingBounds(int index, sf::Vector2u resolution, bool controllerMenu)
	{
		return { { static_cast<float>(resolution.x) * 0.5f - 280.0f,
			static_cast<float>(resolution.y) * 0.5f + (controllerMenu ? -325.0f : -135.0f) + index * 39.0f }, { 560.0f, 34.0f } };
	}

	sf::Font font;
	std::size_t fpsLimitIndex = GameSettings::fpsLimits.size() - 1;
	int selected = 0;
	bool controllerMenu = false;
	bool binding = false;
	bool controllerEnabled = false;
	std::optional<ControllerDeviceId> controllerDevice;
	std::array<int, static_cast<std::size_t>(ControllerAction::Count)> controllerButtons{};
	std::array<std::optional<ControllerAxisBinding>, controllerDirectionCount> controllerAxes{};
	std::array<bool, sf::Joystick::AxisCount> axisReady{};
	bool fontLoaded = false;
	bool open = false;
	bool openedFromMainMenu = false;
	bool openedFromPauseMenu = false;
	bool verticalSync = false;
	bool showFps = true;
#if defined(MYRPG_MAP_EDITOR) && !defined(_DEBUG)
	bool mapEditorEnabled = false;
#endif
};
