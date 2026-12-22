#pragma once

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

inline bool IsValidItemId(const std::string& id)
{
	return !id.empty() && id.size() <= 128 && std::all_of(id.begin(), id.end(), [](unsigned char ch) {
		return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-';
	});
}

struct ItemDefinition
{
	std::string id;
	std::string name;
	std::string type;
	std::string description;
	std::string icon;
	nlohmann::json properties;
};

inline bool LoadItemDefinition(const std::string& id, ItemDefinition& item, std::string& error)
{
	if (!IsValidItemId(id)) { error = "Ungültige Item-ID: " + id; return false; }
	const auto path = std::filesystem::path("Assets/Items") / (id + ".json");
	std::ifstream input(path, std::ios::binary);
	if (!input) { error = "Item-Datei kann nicht geöffnet werden: " + path.string(); return false; }
	const auto data = nlohmann::json::parse(input, nullptr, false);
	if (input.bad() || !data.is_object() || !data.contains("version") || data["version"] != 1 ||
		!data.contains("id") || !data["id"].is_string() || data["id"] != id ||
		!data.contains("name") || !data["name"].is_string() || data["name"].get<std::string>().empty() ||
		!data.contains("type") || !data["type"].is_string() ||
		!data.contains("description") || !data["description"].is_string() ||
		!data.contains("icon") || !data["icon"].is_string() || data["icon"] != id + ".png" ||
		!data.contains("properties") || !data["properties"].is_object())
	{
		error = "Ungültige Item-Datei: " + path.string(); return false;
	}
	item = { id, data["name"].get<std::string>(), data["type"].get<std::string>(),
		data["description"].get<std::string>(), (path.parent_path() / data["icon"].get<std::string>()).string(), data["properties"] };
	return true;
}
