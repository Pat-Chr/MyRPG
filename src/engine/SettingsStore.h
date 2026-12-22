#pragma once

#include "../BuildConfig.h"
#include "UserDataFiles.h"

#include <nlohmann/json.hpp>

#include <array>
#include <algorithm>
#include <optional>
#include <SFML/Window/Joystick.hpp>

struct ControllerDeviceId
{
	unsigned int vendorId = 0;
	unsigned int productId = 0;
	std::string name;
	unsigned int occurrence = 0;
	bool operator==(const ControllerDeviceId&) const = default;
};

enum class ControllerAction : std::size_t
{
	Up, Down, Left, Right, Sprint, Attack, Interact, Magic, Pause, DeleteSave, NewSave, LoadSave, Inventory, Count
};

inline constexpr std::array<const char*, static_cast<std::size_t>(ControllerAction::Count)> controllerActionNames{
	"Hoch", "Runter", "Links", "Rechts", "Sprint", "Schlag", "Interaktion / Bestätigen",
	"Magie", "Pause / Zurück", "Spielstand löschen", "Neuer Spielstand", "Spielstand laden", "Inventar"
};

struct ControllerAxisBinding
{
	sf::Joystick::Axis axis;
	int direction;
	bool operator==(const ControllerAxisBinding&) const = default;
};

inline constexpr std::size_t controllerDirectionCount = 4;

struct GameSettings
{
	inline static constexpr std::array<unsigned int, 4> fpsLimits{ 60u, 120u, 200u, 0u };
	bool verticalSync = false;
	unsigned int fpsLimit = 0u;
	bool showFps = false;
	bool controllerEnabled = false;
	std::optional<ControllerDeviceId> controllerDevice;
	std::array<int, static_cast<std::size_t>(ControllerAction::Count)> controllerButtons{
		-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1
	};
	std::array<std::optional<ControllerAxisBinding>, controllerDirectionCount> controllerAxes{};
#if defined(MYRPG_MAP_EDITOR) && !defined(_DEBUG)
	bool mapEditorEnabled = false;
#endif
};

class SettingsStore
{
public:
	// A missing file leaves defaults unchanged; an invalid file does not enable saving.
	bool Load(GameSettings& settings, std::string& error)
	{
		if (!UserDataFiles::Resolve(L"settings.json", path, error))
		{
			return false;
		}

		std::error_code ec;
		const bool exists = std::filesystem::exists(path, ec);
		if (ec)
		{
			error = "Die Einstellungsdatei konnte nicht geprüft werden: " + ec.message();
			return false;
		}
		if (!exists)
		{
			writable = true;
			return true;
		}

		std::ifstream input(path, std::ios::binary);
		if (!input)
		{
			error = "Die Einstellungsdatei konnte nicht geöffnet werden.";
			return false;
		}

		try
		{
			input >> document;
		}
		catch (const nlohmann::json::parse_error& exception)
		{
			error = std::string("Ungültige Einstellungsdatei: ") + exception.what();
			return false;
		}
		if (input.bad())
		{
			error = "Die Einstellungsdatei konnte nicht vollständig gelesen werden.";
			return false;
		}
		if (!document.is_object() || !document.contains("version") ||
			!document["version"].is_number_integer() || document["version"] != 1 ||
			!document.contains("vsync") || !document["vsync"].is_boolean() ||
			!document.contains("fps_limit") || !document["fps_limit"].is_number_integer() ||
			(document.contains("show_fps") && !document["show_fps"].is_boolean())
#if defined(MYRPG_MAP_EDITOR) && !defined(_DEBUG)
			|| (document.contains("map_editor_enabled") && !document["map_editor_enabled"].is_boolean())
#endif
			)
		{
			error = "Die Einstellungsdatei hat ein ungültiges oder nicht unterstütztes Format.";
			return false;
		}
		const auto& fps = document["fps_limit"];
		const auto found = std::find_if(GameSettings::fpsLimits.begin(), GameSettings::fpsLimits.end(),
			[&fps](unsigned int value) { return fps == value; });
		if (found == GameSettings::fpsLimits.end())
		{
			error = "Die Einstellungsdatei enthält ein ungültiges FPS-Limit.";
			return false;
		}
		if (document.contains("controller_enabled") && !document["controller_enabled"].is_boolean())
		{
			error = "Die Einstellungsdatei enthält eine ungültige Controller-Einstellung.";
			return false;
		}
		auto buttons = settings.controllerButtons;
		if (document.contains("controller_buttons"))
		{
			const auto& saved = document["controller_buttons"];
			if (!saved.is_array() || (saved.size() != buttons.size() && saved.size() != buttons.size() - 1))
			{
				error = "Die Einstellungsdatei enthält eine ungültige Controller-Belegung.";
				return false;
			}
			for (std::size_t i = 0; i < saved.size(); ++i)
			{
				if (!saved[i].is_number_integer() || saved[i] < -1 || saved[i] >= sf::Joystick::ButtonCount)
				{
					error = "Die Einstellungsdatei enthält eine ungültige Controller-Taste.";
					return false;
				}
				buttons[i] = saved[i].get<int>();
				if (buttons[i] >= 0 && std::find(buttons.begin(), buttons.begin() + i, buttons[i]) != buttons.begin() + i)
				{
					error = "Die Einstellungsdatei enthält doppelte Controller-Tasten.";
					return false;
				}
			}
		}
		std::array<std::optional<ControllerAxisBinding>, controllerDirectionCount> axes{};
		if (document.contains("controller_axes"))
		{
			const auto& saved = document["controller_axes"];
			if (!saved.is_array() || saved.size() != axes.size())
			{
				error = "Die Einstellungsdatei enthält eine ungültige Controller-Achsenbelegung.";
				return false;
			}
			for (std::size_t i = 0; i < axes.size(); ++i)
			{
				const auto& entry = saved[i];
				if (entry.is_null()) continue;
				if (!entry.is_object() || !entry.contains("axis") || !entry["axis"].is_number_integer() ||
					entry["axis"] < 0 || entry["axis"] >= sf::Joystick::AxisCount ||
					!entry.contains("direction") || !entry["direction"].is_number_integer() ||
					(entry["direction"] != -1 && entry["direction"] != 1) || buttons[i] >= 0)
				{
					error = "Die Einstellungsdatei enthält eine ungültige Controller-Achse.";
					return false;
				}
				axes[i] = ControllerAxisBinding{ static_cast<sf::Joystick::Axis>(entry["axis"].get<int>()), entry["direction"].get<int>() };
				if (std::find(axes.begin(), axes.begin() + i, axes[i]) != axes.begin() + i)
				{
					error = "Die Einstellungsdatei enthält doppelte Controller-Achsen.";
					return false;
				}
			}
		}
		std::optional<ControllerDeviceId> device;
		if (document.contains("controller_device") && !document["controller_device"].is_null())
		{
			const auto& saved = document["controller_device"];
			const auto validNumber = [&saved](const char* key, unsigned int maximum)
			{
				return saved.contains(key) && saved[key].is_number_integer() && saved[key] >= 0 && saved[key] <= maximum;
			};
			if (!saved.is_object() || !saved.contains("name") || !saved["name"].is_string() ||
				!validNumber("vendor_id", 65535u) || !validNumber("product_id", 65535u) ||
				!validNumber("occurrence", sf::Joystick::Count - 1))
			{
				error = "Die Einstellungsdatei enthält ein ungültiges Controller-Gerät.";
				return false;
			}
			device = ControllerDeviceId{ saved["vendor_id"].get<unsigned int>(), saved["product_id"].get<unsigned int>(),
				saved["name"].get<std::string>(), saved["occurrence"].get<unsigned int>() };
		}
		settings.verticalSync = document["vsync"].get<bool>();
		settings.fpsLimit = *found;
		settings.showFps = document.contains("show_fps") ? document["show_fps"].get<bool>() : true;
		settings.controllerEnabled = document.value("controller_enabled", false);
		settings.controllerDevice = device;
		settings.controllerButtons = buttons;
		settings.controllerAxes = axes;
#if defined(MYRPG_MAP_EDITOR) && !defined(_DEBUG)
		settings.mapEditorEnabled = document.contains("map_editor_enabled") ? document["map_editor_enabled"].get<bool>() : false;
#endif
		writable = true;
		return true;
	}

	// Persists settings atomically while retaining JSON fields this version does not manage.
	bool Save(const GameSettings& settings, std::string& error)
	{
		if (!writable)
		{
			error = "Einstellungen werden nicht gespeichert, da die Einstellungsdatei nicht geladen werden konnte.";
			return false;
		}

		// Update only known fields so other JSON entries remain intact.
		document["version"] = 1;
		document["vsync"] = settings.verticalSync;
		document["fps_limit"] = settings.fpsLimit;
		document["show_fps"] = settings.showFps;
		document["controller_enabled"] = settings.controllerEnabled;
		document["controller_buttons"] = settings.controllerButtons;
		if (!document.contains("controller_axes") || !document["controller_axes"].is_array())
			document["controller_axes"] = nlohmann::json::array({ nullptr, nullptr, nullptr, nullptr });
		for (std::size_t i = 0; i < settings.controllerAxes.size(); ++i)
		{
			if (!settings.controllerAxes[i]) { document["controller_axes"][i] = nullptr; continue; }
			auto& saved = document["controller_axes"][i];
			if (!saved.is_object()) saved = nlohmann::json::object();
			saved["axis"] = static_cast<int>(settings.controllerAxes[i]->axis);
			saved["direction"] = settings.controllerAxes[i]->direction;
		}
		if (settings.controllerDevice)
		{
			const auto& device = *settings.controllerDevice;
			if (!document["controller_device"].is_object()) document["controller_device"] = nlohmann::json::object();
			auto& saved = document["controller_device"];
			saved["vendor_id"] = device.vendorId;
			saved["product_id"] = device.productId;
			saved["name"] = device.name;
			saved["occurrence"] = device.occurrence;
		}
		else document["controller_device"] = nullptr;
#if defined(MYRPG_MAP_EDITOR) && !defined(_DEBUG)
		document["map_editor_enabled"] = settings.mapEditorEnabled;
#endif

		return UserDataFiles::WriteAtomically(path, document.dump(2) + '\n', true, error);
	}

private:
	std::filesystem::path path;
	nlohmann::json document = nlohmann::json::object();
	bool writable = false;
};
