#pragma once

#include "SettingsStore.h"

#include <SFML/Window/Event.hpp>
#include <array>
#include <optional>
#include <vector>

class ControllerInput
{
public:
	struct Device
	{
		unsigned int slot;
		ControllerDeviceId id;
	};

	// Lists connected joysticks with stable identity data for settings selection.
	static std::vector<Device> ConnectedDevices()
	{
		std::vector<Device> devices;
		for (unsigned int slot = 0; slot < sf::Joystick::Count; ++slot)
		{
			if (!sf::Joystick::isConnected(slot)) continue;
			const auto info = sf::Joystick::getIdentification(slot);
			const auto utf8 = info.name.toUtf8();
			ControllerDeviceId id{ info.vendorId, info.productId, std::string(utf8.begin(), utf8.end()), 0 };
			for (const auto& device : devices)
				if (device.id.vendorId == id.vendorId && device.id.productId == id.productId && device.id.name == id.name)
					++id.occurrence;
			devices.push_back({ slot, std::move(id) });
		}
		return devices;
	}

	// Selects the saved joystick by identity, or the first connected device in automatic mode.
	static std::optional<unsigned int> ActiveJoystick(const GameSettings& settings)
	{
		unsigned int occurrence = 0;
		for (unsigned int slot = 0; slot < sf::Joystick::Count; ++slot)
		{
			if (!sf::Joystick::isConnected(slot)) continue;
			if (!settings.controllerDevice) return slot;
			const auto info = sf::Joystick::getIdentification(slot);
			const auto& selected = *settings.controllerDevice;
			if (info.vendorId != selected.vendorId || info.productId != selected.productId) continue;
			if (info.name != sf::String::fromUtf8(selected.name.begin(), selected.name.end())) continue;
			if (occurrence++ == selected.occurrence) return slot;
		}
		return std::nullopt;
	}

	// Checks whether the configured joystick button for an action is currently pressed.
	static bool ButtonHeld(const GameSettings& settings, unsigned int id, ControllerAction action)
	{
		const int button = settings.controllerButtons[static_cast<std::size_t>(action)];
		return button >= 0 && static_cast<unsigned int>(button) < sf::Joystick::getButtonCount(id) &&
			sf::Joystick::isButtonPressed(id,			static_cast<unsigned int>(button));
	}

	// Maps an axis direction to its configured action, falling back to default movement mappings.
	static std::optional<ControllerAction> AxisAction(const GameSettings& settings, sf::Joystick::Axis axis, int direction)
	{
		if (direction == 0) return std::nullopt;
		for (std::size_t i = 0; i < settings.controllerAxes.size(); ++i)
			if (settings.controllerAxes[i] && settings.controllerAxes[i]->axis == axis && settings.controllerAxes[i]->direction == direction)
				return static_cast<ControllerAction>(i);
		using Axis = sf::Joystick::Axis;
		if (axis == Axis::X || axis == Axis::PovX) return direction < 0 ? ControllerAction::Left : ControllerAction::Right;
		if (axis == Axis::Y) return direction < 0 ? ControllerAction::Up : ControllerAction::Down;
		if (axis == Axis::PovY) return direction > 0 ? ControllerAction::Up : ControllerAction::Down;
		return std::nullopt;
	}

	// Checks buttons and available joystick axes for a held movement action.
	static bool DirectionHeld(const GameSettings& settings, unsigned int id, ControllerAction action)
	{
		if (ButtonHeld(settings, id, action)) return true;
		for (unsigned int index = 0; index < sf::Joystick::AxisCount; ++index)
		{
			const auto axis = static_cast<sf::Joystick::Axis>(index);
			if (!sf::Joystick::hasAxis(id, axis)) continue;
			const float position = sf::Joystick::getAxisPosition(id, axis);
			const int direction = position > 50.0f ? 1 : (position < -50.0f ? -1 : 0);
			if (AxisAction(settings, axis, direction) == action) return true;
		}
		return false;
	}

	// Translates events from the selected controller into keyboard actions used by the game UI.
	std::optional<sf::Keyboard::Key> Translate(const sf::Event& event, const GameSettings& settings, bool menu)
	{
		if (!settings.controllerEnabled ||
			(!event.is<sf::Event::JoystickButtonPressed>() && !event.is<sf::Event::JoystickMoved>())) return std::nullopt;
		const auto id = ActiveJoystick(settings);
		if (id != lastJoystick) { axisDirections.fill(0); lastJoystick = id; }
		if (!id) return std::nullopt;
		using Key = sf::Keyboard::Key;
		if (const auto* press = event.getIf<sf::Event::JoystickButtonPressed>())
		{
			if (press->joystickId != *id) return std::nullopt;
			for (std::size_t i = 0; i < settings.controllerButtons.size(); ++i)
			{
				if (settings.controllerButtons[i] != static_cast<int>(press->button)) continue;
				switch (static_cast<ControllerAction>(i))
				{
				case ControllerAction::Up: return Key::Up;
				case ControllerAction::Down: return Key::Down;
				case ControllerAction::Left: return Key::Left;
				case ControllerAction::Right: return Key::Right;
				case ControllerAction::Attack: return Key::Space;
				case ControllerAction::Interact: return menu ? Key::Enter : Key::E;
				case ControllerAction::Magic: return Key::M;
				case ControllerAction::Pause: return Key::Escape;
				case ControllerAction::DeleteSave: return Key::Delete;
				case ControllerAction::NewSave: return Key::N;
				case ControllerAction::LoadSave: return Key::L;
				case ControllerAction::Inventory: return Key::I;
				default: return std::nullopt;
				}
			}
		}
		if (const auto* move = event.getIf<sf::Event::JoystickMoved>())
		{
			if (move->joystickId != *id) return std::nullopt;
			const auto index = static_cast<std::size_t>(move->axis);
			if (index >= axisDirections.size()) return std::nullopt;
			const int direction = move->position > 50.0f ? 1 : (move->position < -50.0f ? -1 : 0);
			const int previous = axisDirections[index];
			axisDirections[index] = direction;
			if (!menu || direction == 0 || direction == previous) return std::nullopt;
			const auto action = AxisAction(settings, move->axis, direction);
			if (!action) return std::nullopt;
			switch (*action)
			{
			case ControllerAction::Up: return Key::Up;
			case ControllerAction::Down: return Key::Down;
			case ControllerAction::Left: return Key::Left;
			case ControllerAction::Right: return Key::Right;
			default: return std::nullopt;
			}
		}
		return std::nullopt;
	}

	// Clears axis edge-detection state when controller input context changes.
	void Reset() { axisDirections.fill(0); lastJoystick.reset(); }

private:
	std::array<int, sf::Joystick::AxisCount> axisDirections{};
	std::optional<unsigned int> lastJoystick;
};
