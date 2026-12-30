#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "MagicEffectRegistry.h"

class MagicWheel
{
public:
	static constexpr float RotationSecondsPerSlot = 0.18f;

	bool Open(const std::vector<MagicEffectDefinition>& definitions, std::string& error)
	{
		if (definitions.empty())
		{
			error = "Es sind keine Magieeffekte verfügbar.";
			return false;
		}
		spells.clear();
		for (const auto& definition : definitions) spells.push_back(definition.id);
		selected = 0;
		rotationOffset = 0.0f;
		open = true;
		return true;
	}

	void Close() { open = false; }
	bool IsOpen() const { return open; }
	const std::vector<std::string>& Spells() const { return spells; }
	std::size_t SelectedIndex() const { return selected; }
	float RotationOffset() const { return rotationOffset; }
	bool IsRotating() const { return rotationOffset != 0.0f; }

	void RotateLeft()
	{
		if (!open || spells.size() < 2) return;
		selected = (selected + spells.size() - 1) % spells.size();
		rotationOffset -= 1.0f;
	}

	void RotateRight()
	{
		if (!open || spells.size() < 2) return;
		selected = (selected + 1) % spells.size();
		rotationOffset += 1.0f;
	}

	void Update(float deltaTime)
	{
		if (!open || deltaTime <= 0.0f) return;
		const float remaining = (std::max)(0.0f, std::abs(rotationOffset) - deltaTime / RotationSecondsPerSlot);
		rotationOffset = std::copysign(remaining, rotationOffset);
	}

private:
	std::vector<std::string> spells;
	std::size_t selected = 0;
	float rotationOffset = 0.0f;
	bool open = false;
};
