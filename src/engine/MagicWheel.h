#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "MagicEffectRegistry.h"

class MagicWheel
{
public:
	static constexpr std::size_t MaxSpells = 8;

	bool Open(const std::vector<MagicEffectDefinition>& definitions, std::string& error)
	{
		if (definitions.empty())
		{
			error = "Es sind keine Magieeffekte verfügbar.";
			return false;
		}
		if (definitions.size() > MaxSpells)
		{
			error = "Das Zauberrad unterstützt höchstens acht Magieeffekte.";
			return false;
		}
		spells.clear();
		for (const auto& definition : definitions) spells.push_back(definition.id);
		selected = 0;
		open = true;
		return true;
	}

	void Close() { open = false; }
	bool IsOpen() const { return open; }
	const std::vector<std::string>& Spells() const { return spells; }
	std::size_t SelectedIndex() const { return selected; }

	void RotateLeft()
	{
		if (open) selected = (selected + spells.size() - 1) % spells.size();
	}

	void RotateRight()
	{
		if (open) selected = (selected + 1) % spells.size();
	}

private:
	std::vector<std::string> spells;
	std::size_t selected = 0;
	bool open = false;
};
